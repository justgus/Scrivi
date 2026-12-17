import SwiftUI

// EP-047 (SP-167 Q1, ruled 2026-10-07): Project ▸ Purge Stale History Branches… — the stale-branch purge
// (T-0212) as an ACTION with its own sheet. It used to sit in Project Settings, a sheet of SETTINGS (user,
// [I-0278] review: *"Find Stale Branches (we should find another home for this)"*). The "Stale after (days)"
// threshold it detects against stays in Project Settings.
// ✅ [SP-293] Q1/Q2: since [SP-292] a purge ARCHIVES the branch, so the menu item lost "Purge"; each branch offers
// Archive (no confirmation: nothing is lost) and Delete Permanently… (the confirmation, which is now true).
struct StaleBranchesSheet: View {

    @Environment(\.dismiss) private var dismiss
    @Environment(ProjectSession.self) private var session

    @State private var staleBranches: [HistoryStaleBranch] = []
    @State private var didScan = false
    @State private var pendingDelete: HistoryStaleBranch?

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    if !didScan {
                        ProgressView()
                    } else if staleBranches.isEmpty {
                        Text("No stale branches.")
                            .foregroundStyle(.secondary)
                    } else {
                        ForEach(staleBranches, id: \.branchRootEventID) { branch in
                            HStack {
                                VStack(alignment: .leading, spacing: 2) {
                                    Text(branch.preview.isEmpty ? "(no preview)" : branch.preview)
                                        .lineLimit(1)
                                    Text(staleSubtitle(branch))
                                        .font(.caption)
                                        .foregroundStyle(.secondary)
                                }
                                Spacer()
                                // Borderless: in a Form row, two default-styled buttons BOTH fire on any tap (iOS).
                                Button("Archive") { remove(branch, permanently: false) }
                                    .buttonStyle(.borderless)
                                Button("Delete Permanently…", role: .destructive) { pendingDelete = branch }
                                    .buttonStyle(.borderless)
                            }
                        }
                    }
                } footer: {
                    Text("Branches you undid away from and haven't touched for the \"Stale after\" days in Project Settings. Archiving keeps them in the project's history; deleting removes them for good.")
                }
            }
            .formStyle(.grouped)
            .onAppear(perform: scan)
            // An alert, not a confirmationDialog: iOS shows a dialog as a popover and leaves its Cancel out (SP-293 live pass).
            .alert(
                "Delete this branch permanently?",
                isPresented: Binding(get: { pendingDelete != nil },
                                     set: { if !$0 { pendingDelete = nil } }),
                presenting: pendingDelete
            ) { branch in
                Button("Delete \(branch.nodeCount) step\(branch.nodeCount == 1 ? "" : "s")",
                       role: .destructive) { remove(branch, permanently: true) }
                Button("Cancel", role: .cancel) { pendingDelete = nil }
            } message: { _ in
                Text("This permanently discards the branch and its edits. It cannot be undone, and it will not be in the project's history.")
            }
            .navigationTitle("Stale History Branches")
            #if os(macOS)
            .padding()
            #endif
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Rescan", action: scan)
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Done") { dismiss() }
                }
            }
        }
        #if os(macOS)
        .frame(minWidth: 460, idealWidth: 460, minHeight: 260)
        #endif
    }

    private func scan() {
        staleBranches = session.historyCapture?.listStaleBranches() ?? []
        didScan = true
    }

    private func remove(_ branch: HistoryStaleBranch, permanently: Bool) {
        pendingDelete = nil
        guard session.historyCapture?.purgeStaleBranch(branchRootEventID: branch.branchRootEventID,
                                                       permanently: permanently) == true
        else { return }
        staleBranches.removeAll { $0.branchRootEventID == branch.branchRootEventID }
    }

    // "3 steps · last edited on Jul 2 at 4:10 PM"
    private func staleSubtitle(_ branch: HistoryStaleBranch) -> String {
        let steps = "\(branch.nodeCount) step\(branch.nodeCount == 1 ? "" : "s")"
        if let when = HistoryTimestamp.friendly(branch.tipTimestamp) {
            return "\(steps) · last edited \(when)"
        }
        return steps
    }
}
