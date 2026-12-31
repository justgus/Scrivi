import Foundation
import os

// Maps a projectID → a security-scoped bookmark of its on-disk .inkwyn path,
// so a deep link (scrivi://open?project=<projectID>) can reopen a project the
// user previously granted access to — even under the App Sandbox, and even on a
// cold launch (EP-017 T-0184).
//
// Why bookmarks: the sandbox only grants access to a path the user explicitly
// selected (via NSOpenPanel). A security-scoped bookmark persists that grant so
// a later launch can re-acquire access without a fresh panel. A deep link for a
// project that was never opened in this app cannot be resolved — that is an
// inherent sandbox limitation, surfaced to the caller as a nil resolve.
//
// Bookmarks are stored in UserDefaults keyed by projectID. The stored payload is
// the bookmark Data; resolution returns the URL plus whether access was started
// (the caller must balance startAccessingSecurityScopedResource with a stop).
enum ProjectBookmarkStore {

    private static let key = "scrivi.projectBookmarks.v1"

    // [SP-224] `.withSecurityScope` exists on macOS only; iOS records a `.minimalBookmark` and resolves with no options (Apple,
    // "Providing access to directories").
    #if os(macOS)
    static let recordOptions: URL.BookmarkCreationOptions = .withSecurityScope
    static let resolveOptions: URL.BookmarkResolutionOptions = .withSecurityScope
    #else
    static let recordOptions: URL.BookmarkCreationOptions = .minimalBookmark
    static let resolveOptions: URL.BookmarkResolutionOptions = []
    #endif
    private static let log = Logger(subsystem: "com.caposoft.scrivi", category: "Bookmarks")

    // Records (or refreshes) the bookmark for a project the user just opened.
    // `url` is the directory the user picked; `projectID` is the opened project's id.
    static func record(projectID: String, url: URL, opened: Bool = true) {
        guard !projectID.isEmpty else { return }
        if opened {
            UserDefaults.standard.set(Array(([projectID] + recent.filter { $0 != projectID }).prefix(12)), forKey: recentKey)
        }
        do {
            let data = try url.bookmarkData(
                options: recordOptions,
                includingResourceValuesForKeys: nil,
                relativeTo: nil
            )
            var map = bookmarks()
            map[projectID] = data
            persist(map)
            log.notice("recorded bookmark for \(projectID, privacy: .public)")
        } catch {
            log.error("failed to record bookmark for \(projectID, privacy: .public): \(String(describing: error), privacy: .public)")
        }
    }

    // Resolves a projectID to its path, re-acquiring security-scoped access.
    // Returns nil when no bookmark exists (project never opened here) or it can't
    // be resolved. On success the caller owns the access scope and MUST call
    // url.stopAccessingSecurityScopedResource() when done with the project.
    static func resolve(projectID: String) -> (url: URL, didStartAccess: Bool)? {
        guard !projectID.isEmpty, let data = bookmarks()[projectID] else { return nil }
        var isStale = false
        do {
            let url = try URL(
                resolvingBookmarkData: data,
                options: resolveOptions,
                relativeTo: nil,
                bookmarkDataIsStale: &isStale
            )
            let started = url.startAccessingSecurityScopedResource()
            if isStale {
                // Refresh the stored bookmark while we still hold access.
                record(projectID: projectID, url: url, opened: false)
            }
            log.notice("resolved bookmark for \(projectID, privacy: .public) (started=\(started, privacy: .public), stale=\(isStale, privacy: .public))")
            return (url, started)
        } catch {
            log.error("failed to resolve bookmark for \(projectID, privacy: .public): \(String(describing: error), privacy: .public)")
            return nil
        }
    }

    /// EP-061 (SP-246, Epic Q8): every project this device has opened — the Keep's first-launch seed.
    static func knownProjectIDs() -> [String] { bookmarks().keys.filter { !$0.contains("|") }.sorted() }

    // SP-314: a work may have several versions — packages with one projectID. The plain projectID's bookmark is the Keep's version
    // (what a deep link or a restore opens); each package also has its own, so one set aside is still reached.

    static func versionKey(_ projectID: String, at path: String) -> String { projectID + "|" + standard(path) }

    /// One spelling of a path (no slash at its end, no /private).
    static func standard(_ path: String) -> String { (path as NSString).standardizingPath }

    /// Follows the Keep's lists. `entered`: a version now in the Keep — the projectID's bookmark becomes its own. `stayed`: its
    /// own is the projectID's. `resting`: in the Trunk, the only version — kept from the projectID's when it has none (older builds).
    static func follow(entered: [KeepWork], stayed: [KeepWork], resting: [KeepWork]) {
        let before = bookmarks()
        var map = before
        for w in entered { if let own = map[versionKey(w.projectID, at: w.lastPath)] { map[w.projectID] = own } }
        for w in stayed { if let b = map[w.projectID] { map[versionKey(w.projectID, at: w.lastPath)] = b } }
        for w in resting where map[versionKey(w.projectID, at: w.lastPath)] == nil {
            if let b = map[w.projectID] { map[versionKey(w.projectID, at: w.lastPath)] = b }
        }
        if map != before { persist(map) }
    }

    private static let recentKey = "scrivi.recentlyOpened.v1"
    private static var recent: [String] { UserDefaults.standard.stringArray(forKey: recentKey) ?? [] }

    /// [I-0377] Where a picker opens on the iPad and iPhone: the folder of the work opened last that is still there and not in
    /// Recently Deleted. The system's own memory of the last folder survives its deletion.
    static func startingFolder() -> URL? {
        for id in recent {
            guard let (url, access) = resolve(projectID: id) else { continue }
            defer { if access { url.stopAccessingSecurityScopedResource() } }
            if FileManager.default.fileExists(atPath: url.path), !isInTrash(url) { return url.deletingLastPathComponent() }
        }
        return nil
    }

    static func isInTrash(_ url: URL) -> Bool { url.pathComponents.contains(".Trash") }

    static func hasBookmark(projectID: String) -> Bool {
        !projectID.isEmpty && bookmarks()[projectID] != nil
    }

    // MARK: — storage

    private static func bookmarks() -> [String: Data] {
        guard let raw = UserDefaults.standard.dictionary(forKey: key) as? [String: Data] else { return [:] }
        return raw
    }

    private static func persist(_ map: [String: Data]) {
        UserDefaults.standard.set(map, forKey: key)
    }
}
