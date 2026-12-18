#include <catch2/catch_test_macros.hpp>

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <algorithm>
#include <atomic>
#include <vector>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <unistd.h>   // getpid: ctest runs each test case in its own process

// Round-trips the scrivi_history_* C ABI through its JSON envelopes (T-0202).
// The history now persists to <root>/history/ (SP-054), so each test uses a
// UNIQUE temp root and removes it — otherwise one test's log would replay into
// the next test's open().

using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

namespace {

// Parses an ABI envelope, requires ok==true, and returns the "result" sub-doc.
JsonDoc okResult(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    JsonDoc env = std::move(parsed.value());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}

// Parses an ABI envelope and returns the whole doc (for error assertions).
JsonDoc envelope(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    return std::move(parsed.value());
}

// Builds the record-event params JSON.
std::string recordParams(const char* kind, int64_t before, int64_t after) {
    JsonDoc p;
    p.setString("kind", kind);
    p.setInt64("cursorBefore", before);
    p.setInt64("cursorAfter", after);
    return p.dump();
}

// Builds record-event params tagged with a copy-buffer slot (Trade T3 cut-into-buffer).
std::string recordParamsWithBuffer(const char* kind, int64_t before, int64_t after,
                                   const char* bufferID) {
    JsonDoc p;
    p.setString("kind", kind);
    p.setInt64("cursorBefore", before);
    p.setInt64("cursorAfter", after);
    p.setString("bufferID", bufferID);
    return p.dump();
}

// Builds record-event params tagged with an edit group (I-0270).
std::string recordParamsInGroup(const char* kind, int64_t before, int64_t after,
                                const char* groupID) {
    JsonDoc p;
    p.setString("kind", kind);
    p.setInt64("cursorBefore", before);
    p.setInt64("cursorAfter", after);
    p.setString("groupID", groupID);
    return p.dump();
}

// Reads and concatenates every history log segment (log-*.jsonl) under `root`
// (empty if none). The log is the ground truth for what got persisted.
std::string readHistoryLog(const std::string& root) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(root) / "history";
    std::error_code ec;
    if (!fs::exists(dir, ec)) return {};
    std::string out;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("log-", 0) == 0 && entry.path().extension() == ".jsonl") {
            std::ifstream in(entry.path());
            std::stringstream ss; ss << in.rdbuf();
            out += ss.str();
        }
    }
    return out;
}

// A unique temp project root that removes itself (incl. its history/ dir).
struct HistoryRoot {
    std::string path;
    HistoryRoot() {
        static std::atomic<int> counter{0};
        path = (std::filesystem::temp_directory_path() /
                ("scrivi-history-capi-" + std::to_string(::getpid()) + "-" + std::to_string(counter.fetch_add(1)) + "-" +
                 std::to_string(reinterpret_cast<std::uintptr_t>(this)) + ".inkwyn"))
                   .string();
    }
    ~HistoryRoot() { std::error_code ec; std::filesystem::remove_all(path, ec); }
    const char* c() const { return path.c_str(); }
};

// Forces a state.json checkpoint without closing. There is no public checkpoint
// endpoint; set_settings performs one as a side effect, which is exactly the
// mid-session ordering that exposed the I-0104 barrier loop.
void forceCheckpoint(const char* root) {
    JsonDoc p;
    p.setInt("capacityEvents", 100000);
    p.setInt("staleBranchDays", 30);
    p.setInt("idleRolloverHours", 8);
    scrivi_free(scrivi_history_set_settings(root, p.dump().c_str()));
}

} // namespace

TEST_CASE("C ABI: open mints a session and reports no undo/redo", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    auto res = okResult(scrivi_history_open(ROOT));
    REQUIRE(res.getString("sessionID").rfind("ses_", 0) == 0);
    REQUIRE_FALSE(res.getBool("canUndo"));
    REQUIRE_FALSE(res.getBool("canRedo"));
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: record then undo then redo round-trips", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));

    // Record two typing events on one scene.
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "Hello", recordParams("typing", 0, 5).c_str()));
        REQUIRE(r.getString("eventID").rfind("evt_", 0) == 0);
        REQUIRE_FALSE(r.getBool("noOp"));
        REQUIRE(r.getBool("canUndo"));
        REQUIRE_FALSE(r.getBool("canRedo"));
    }
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "Hello world", recordParams("typing", 5, 11).c_str()));

    // Undo → back to "Hello", cursor at 5.
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arraySize("changes") == 1);
        JsonDoc c = r.arrayItem("changes", 0);
        REQUIRE(c.getString("sceneID") == "scene_a");
        REQUIRE(c.getString("newText") == "Hello");
        REQUIRE(c.getInt64("cursorAfter") == 5);
        REQUIRE(r.getBool("canUndo"));
        REQUIRE(r.getBool("canRedo"));
        REQUIRE_FALSE(r.getBool("crossedSessionBoundary"));
    }

    // Redo → forward to "Hello world", cursor at 11.
    {
        auto r = okResult(scrivi_history_redo(ROOT));
        REQUIRE(r.getBool("moved"));
        JsonDoc c = r.arrayItem("changes", 0);
        REQUIRE(c.getString("newText") == "Hello world");
        REQUIRE(c.getInt64("cursorAfter") == 11);
        REQUIRE_FALSE(r.getBool("canRedo"));
    }

    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: recording identical text reports noOp", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    // Scene starts empty; recording empty text is a no-op.
    auto r = okResult(scrivi_history_record_event(
        ROOT, "scene_a", "", recordParams("typing", 0, 0).c_str()));
    REQUIRE(r.getBool("noOp"));
    REQUIRE_FALSE(r.getBool("canUndo"));
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: undo stops at a barrier with a notice", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "before", recordParams("typing", 0, 6).c_str()));

    JsonDoc bp;
    bp.setString("barrierKind", "sceneMerge");
    bp.setString("note", "Can't undo past a scene merge");
    scrivi_free(scrivi_history_record_barrier(ROOT, bp.dump().c_str()));

    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "before after", recordParams("typing", 6, 12).c_str()));

    // First undo removes the text after the barrier.
    scrivi_free(scrivi_history_undo(ROOT));

    // Second undo hits the barrier — no move, notice returned.
    auto r = okResult(scrivi_history_undo(ROOT));
    REQUIRE_FALSE(r.getBool("moved"));
    REQUIRE(r.contains("stoppedAtBarrier"));
    JsonDoc b = r.getSubDoc("stoppedAtBarrier");
    REQUIRE(b.getString("kind") == "sceneMerge");
    REQUIRE(b.getString("note") == "Can't undo past a scene merge");

    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: a structural node is stepped across, returning its inverse payload "
          "and surviving relaunch (T-0356)", "[HistoryCApi][T-0356]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // --- Session 1: record text, then a REVERSIBLE structural node (payload present) ---
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "before", recordParams("typing", 0, 6).c_str()));

    JsonDoc payload;                       // the app's opaque inverse-op descriptor
    payload.setString("op", "paste");
    payload.setString("fragmentJSON", "F");
    payload.setString("caretSceneID", "scene_a");
    JsonDoc bp;
    bp.setString("barrierKind", "structuredCut");
    bp.setString("note", "Can't undo past a cross-boundary cut");
    bp.setSubDoc("structuralPayload", std::move(payload));
    scrivi_free(scrivi_history_record_barrier(ROOT, bp.dump().c_str()));

    // Undo steps ACROSS the structural node: moved, no text change, inverse payload returned.
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arraySize("changes") == 0);           // no SceneChange
        REQUIRE_FALSE(r.contains("stoppedAtBarrier"));
        REQUIRE(r.contains("structuralInverse"));
        JsonDoc si = r.getSubDoc("structuralInverse");
        REQUIRE(si.getString("direction") == "undo");
        JsonDoc p = si.getSubDoc("payload");
        REQUIRE(p.getString("op") == "paste");
        REQUIRE(p.getString("caretSceneID") == "scene_a");
    }
    // Redo re-crosses forward with direction=redo.
    {
        auto r = okResult(scrivi_history_redo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arraySize("changes") == 0);
        REQUIRE(r.contains("structuralInverse"));
        REQUIRE(r.getSubDoc("structuralInverse").getString("direction") == "redo");
    }
    scrivi_free(scrivi_history_close(ROOT));

    // --- Session 2: reopen; the structural node + payload replay from the log ---
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_undo(ROOT));    // across the structural node again
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.contains("structuralInverse"));
        JsonDoc si = r.getSubDoc("structuralInverse");
        REQUIRE(si.getString("direction") == "undo");
        REQUIRE(si.getSubDoc("payload").getString("op") == "paste");   // payload survived reload
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: seeded scene baseline — undo stops at pre-existing text", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));

    // Seed the scene's pre-existing text, then append a sentence.
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_15", "Existing paragraph."));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_15", "Existing paragraph. The quick brown fox.",
        recordParams("typing", 19, 40).c_str()));

    // Undo the appended sentence → back to the pre-existing text (not empty).
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "Existing paragraph.");
    }
    // Undo again → at the history floor; a barrier notice, text untouched.
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE_FALSE(r.getBool("moved"));
        REQUIRE(r.contains("stoppedAtBarrier"));
        REQUIRE(r.getSubDoc("stoppedAtBarrier").getString("kind") == "historyStart");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: calling before open returns an error envelope", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    // Ensure closed first.
    scrivi_free(scrivi_history_close(ROOT));
    auto env = envelope(scrivi_history_undo(ROOT));
    REQUIRE_FALSE(env.getBool("ok"));
    JsonDoc err = env.getSubDoc("error");
    REQUIRE(err.getString("message").find("history not open") != std::string::npos);
}

TEST_CASE("C ABI: close reports whether a history was open", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_close(ROOT));
        REQUIRE(r.getBool("closed"));
    }
    {
        auto r = okResult(scrivi_history_close(ROOT));   // already closed
        REQUIRE_FALSE(r.getBool("closed"));
    }
}

TEST_CASE("C ABI: history persists across close/re-open (relaunch)", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // --- Session 1: seed + two events, then close (writes log + checkpoint) ---
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "Base."));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "Base. One.", recordParams("typing", 5, 10).c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "Base. One. Two.", recordParams("typing", 10, 15).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // --- Session 2: re-open the SAME root — the log is replayed ---
    {
        auto r = okResult(scrivi_history_open(ROOT));
        REQUIRE(r.getBool("loaded"));        // an existing history was read
        REQUIRE(r.getBool("canUndo"));       // the tree came back
        REQUIRE_FALSE(r.getBool("canRedo"));
    }
    // Undo walks back through yesterday's events; crossing the session boundary
    // is flagged (session 1 nodes differ from the session 2 open).
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "Base. One.");
        REQUIRE(r.getBool("crossedSessionBoundary"));
    }
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "Base.");
    }
    // Floor preserved — one more undo stops at the history start, text intact.
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE_FALSE(r.getBool("moved"));
        REQUIRE(r.getSubDoc("stoppedAtBarrier").getString("kind") == "historyStart");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: cut-into-buffer event persists its bufferID tag (Trade T3)", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: seed, then record a cut-into-buffer event tagged with slot "3".
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "Base. Cut me."));
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "Base. ",
            recordParamsWithBuffer("cut", 12, 6, "3").c_str()));
        REQUIRE_FALSE(r.getBool("noOp"));   // a real deletion → a real event
    }
    scrivi_free(scrivi_history_close(ROOT));

    // The tag reached disk: the persisted event line carries bufferID "3".
    {
        const std::string log = readHistoryLog(ROOT);
        REQUIRE(log.find("\"kind\":\"cut\"") != std::string::npos);
        REQUIRE(log.find("\"bufferID\":\"3\"") != std::string::npos);
    }

    // Session 2: reopen — the tagged cut replays and behaves exactly like a plain
    // cut (undo restores the pre-cut text). The tag is provenance, not behavior.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "Base. Cut me.");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: an ordinary event writes no bufferID field", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // A plain typing event must not gain a bufferID key — the on-disk shape is
    // unchanged for the common case (the tag is written only when non-empty).
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    const std::string log = readHistoryLog(ROOT);
    REQUIRE(log.find("\"kind\":\"typing\"") != std::string::npos);
    REQUIRE(log.find("bufferID") == std::string::npos);
}

TEST_CASE("C ABI: external scene edit produces an externalChange barrier", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: seed a scene, record an edit, close (persists head hash of "AB").
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: re-open, then validate the scene against a DIFFERENT on-disk
    // text (as if edited outside Scrivi) → externalChange barrier.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "AB-edited-elsewhere"));
        REQUIRE(r.getBool("externalChange"));
    }
    // Validating the matching text does NOT re-trigger.
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "AB-edited-elsewhere"));
        REQUIRE_FALSE(r.getBool("externalChange"));
    }
    // Undo now hits the externalChange barrier (the manuscript text is untouched).
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE_FALSE(r.getBool("moved"));
        REQUIRE(r.getSubDoc("stoppedAtBarrier").getString("kind") == "externalChange");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// --- I-0104: the head hash must describe the bytes on disk, not the replayed head ---
//
// Before the fix, persistState hashed service_->headTextForScene() while
// validateSceneHead hashed the on-disk text. Those are different artifacts
// whenever a save lands after the last recorded event (the autosave path writes
// the editor's text with its own normalization), so a scene edited only inside
// Scrivi re-flagged as externally changed on EVERY open.

TEST_CASE("C ABI: a scene saved normally raises no externalChange on reopen (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: type, then save. The save path writes "AB." — one character more
    // than the last recorded event ("AB") — which is exactly the head-vs-disk
    // divergence that used to fire a spurious barrier.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "AB."));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: validating against the very bytes we wrote must be silent.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "AB."));
        REQUIRE_FALSE(r.getBool("externalChange"));
    }
    // Repeated opens must stay silent — the original symptom was that the noise
    // recurred indefinitely rather than settling after one warning.
    scrivi_free(scrivi_history_close(ROOT));
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "AB."));
        REQUIRE_FALSE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: a genuine external edit still raises the barrier after a save (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // The other direction — the fix must not quiet real third-party edits.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "AB."));
    scrivi_free(scrivi_history_close(ROOT));

    // Something else rewrote the file between sessions.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "AB. edited by vim"));
        REQUIRE(r.getBool("externalChange"));
    }
    // And undo stops at that barrier, as §6.b requires.
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE_FALSE(r.getBool("moved"));
        REQUIRE(r.getSubDoc("stoppedAtBarrier").getString("kind") == "externalChange");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// ⚠️ THE case the first I-0104 fix missed — reported in live verify 2026-08-10 after
// three quit→reopen cycles produced three externalChange barriers on a scene the
// writer only ever edited inside Scrivi.
//
// Shape: the save path records a disk hash, but then MORE text is committed to
// history without a following save (T-0396 defers the save-time commit, and the
// closing flush advances the head after the last autosave already cleared isDirty).
// persistState then fell back to hashing the replayed head, so the next open compared
// head-to-disk — the original bug, via a new route. Recording the final text at close
// is what keeps the persisted hash disk-accurate.
TEST_CASE("C ABI: a commit after the last save does not poison the head hash (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "First sentence.", recordParams("typing", 0, 15).c_str()));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "First sentence."));

    // More typing committed at close — disk already holds it (autosave wrote the file),
    // and close() must record that same text so the hash still describes disk.
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "First sentence. Second.", recordParams("typing", 15, 23).c_str()));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "First sentence. Second."));
    scrivi_free(scrivi_history_close(ROOT));

    // Three quit→reopen cycles, exactly as reported: none may raise a barrier.
    for (int i = 0; i < 3; ++i) {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "First sentence. Second."));
        REQUIRE_FALSE(r.getBool("externalChange"));
        scrivi_free(scrivi_history_close(ROOT));
    }
}

TEST_CASE("C ABI: a scene never saved this session keeps its prior baseline (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // noteScenePersisted is not called for scene_a in session 2, so its session-1
    // disk hash must carry forward rather than being replaced by a head-derived
    // one — otherwise the fallback would reintroduce the original bug.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "A-on-disk"));
    scrivi_free(scrivi_history_close(ROOT));

    scrivi_free(scrivi_history_open(ROOT));       // opened, read, never saved
    scrivi_free(scrivi_history_close(ROOT));

    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "A-on-disk"));
        REQUIRE_FALSE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: torn final log line is truncated, tree survives", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "kept.", recordParams("typing", 0, 5).c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "kept. torn", recordParams("typing", 5, 10).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // Simulate a crash mid-append: corrupt the final line of the log.
    namespace fs = std::filesystem;
    fs::path logFile = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";
    REQUIRE(fs::exists(logFile));
    {
        std::string content;
        { std::ifstream in(logFile, std::ios::binary); std::ostringstream ss; ss << in.rdbuf(); content = ss.str(); }
        content += "{\"rec\":\"event\",\"seq\":99,\"eventID\":\"evt_tor";  // truncated JSON, no newline
        std::ofstream out(logFile, std::ios::binary | std::ios::trunc);
        out << content;
    }

    // Re-open: the torn line is dropped; the last intact event ("kept. torn") remains.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "kept.");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: select_branch re-primaries a fork and survives relaunch (SP-055 D4)",
          "[HistoryCApi][branch]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // --- Session 1: build a fork, select the abandoned branch, close ---
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    std::string evtB;
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
        evtB = r.getString("eventID");            // the "AB" branch
    }
    // Undo back to the seed floor "A" (evtB's parent — the fork-to-be).
    scrivi_free(scrivi_history_undo(ROOT));
    // Type a competing branch "AD" → forks; AD becomes primary.
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "AD", recordParams("typing", 1, 2).c_str()));
        REQUIRE(r.getBool("createdBranch"));
    }
    // Undo lands back on the fork node; forkAhead lists both branches.
    std::string forkNodeID;
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getSubDoc("forkAhead").getString("nodeID").size() > 0);
        forkNodeID = r.getSubDoc("forkAhead").getString("nodeID");
        REQUIRE(r.getSubDoc("forkAhead").arraySize("children") == 2);
    }
    // Re-select the abandoned "AB" branch — it becomes primary.
    {
        auto r = okResult(scrivi_history_select_branch(ROOT, forkNodeID.c_str(), evtB.c_str()));
        REQUIRE(r.getBool("ok"));
        REQUIRE(r.getBool("canRedo"));
    }
    scrivi_free(scrivi_history_close(ROOT));

    // --- Session 2: reopen; the SAVED primary (AB) must survive, not snap to AD ---
    scrivi_free(scrivi_history_open(ROOT));
    {
        // We are at the fork; redo must follow the re-selected AB branch.
        auto r = okResult(scrivi_history_redo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "AB");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: branch-aware eviction persists — purged branch does not resurrect (SP-055 §4.1)",
          "[HistoryCApi][branch]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // --- Session 1: fork off the floor, then force capacity eviction ---
    scrivi_free(scrivi_history_open(ROOT));
    // Cap at 1 event node so extending the surviving branch evicts at the root.
    {
        JsonDoc s;
        s.setInt("capacityEvents", 1);
        auto r = okResult(scrivi_history_set_settings(ROOT, s.dump().c_str()));
        REQUIRE(r.getBool("updated"));
    }
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    // Branch 1 "AB" off the floor, then undo back to the floor.
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_undo(ROOT));
    // Branch 2 "AC" forks (becomes primary); the root now has two children, so
    // eventCount is 2 > capacity 1 → eviction runs on THIS record: it purges the
    // non-primary "AB" branch and promotes the "AC" child to the new root floor.
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "AC", recordParams("typing", 1, 2).c_str()));
        REQUIRE(r.getBool("createdBranch"));
        REQUIRE(r.getInt("evictedCount") > 0);
    }
    scrivi_free(scrivi_history_close(ROOT));

    // --- Session 2: reopen; the purged "AB" branch must NOT come back ---
    scrivi_free(scrivi_history_open(ROOT));
    {
        // Current head is the surviving branch tip "AC"; one undo hits the floor.
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE_FALSE(r.getBool("moved"));
        REQUIRE(r.getSubDoc("stoppedAtBarrier").getString("kind") == "historyStart");
        // No forkAhead: the abandoned "AB" branch was evicted, so the promoted
        // root ("AC") is the floor with no children. If AB had resurrected, the
        // floor would be the original "A" root with a two-child fork.
        REQUIRE(r.getSubDoc("forkAhead").getString("nodeID").empty());
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: user-confirmed purge removes a branch and it does not resurrect (SP-055 T-0212)",
          "[HistoryCApi][branch][stale]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // --- Session 1: build a fork (AB abandoned, AD primary), purge AB ---
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    std::string evtB, forkNodeID;
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
        evtB = r.getString("eventID");
    }
    scrivi_free(scrivi_history_undo(ROOT));                 // back at the floor (fork-to-be)
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AD", recordParams("typing", 1, 2).c_str()));   // AD forks, primary
    {
        auto r = okResult(scrivi_history_undo(ROOT));       // land on the fork
        forkNodeID = r.getSubDoc("forkAhead").getString("nodeID");
        REQUIRE(r.getSubDoc("forkAhead").arraySize("children") == 2);
    }

    // list_stale_branches returns a well-formed envelope. With fresh timestamps
    // nothing is stale yet, but the shape (staleBranchDays + branches array) must
    // be present. (Age-threshold logic is covered by the unit tests, which control
    // timestamps; the ABI stamps events with the real clock.)
    {
        auto r = okResult(scrivi_history_list_stale_branches(ROOT));
        REQUIRE(r.getInt("staleBranchDays") >= 0);
        REQUIRE(r.arraySize("branches") == 0);
    }

    // Purge the abandoned AB branch by its eventID (the user-confirmed action).
    {
        auto r = okResult(scrivi_history_purge_branch(ROOT, evtB.c_str()));
        REQUIRE(r.getBool("ok"));
        REQUIRE(r.getInt("purgedCount") == 1);
    }
    // AD (on the root→current path) is rejected; nothing removed.
    {
        // The fork collapsed to a single child after the purge; redo follows AD.
        auto r = okResult(scrivi_history_redo(ROOT));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "AD");
    }
    scrivi_free(scrivi_history_close(ROOT));

    // --- Session 2: reopen; the purged AB branch must NOT come back ---
    scrivi_free(scrivi_history_open(ROOT));
    {
        // At AD; one undo reaches the floor. If AB had resurrected the floor would
        // still be a two-child fork (forkAhead present); it must not be.
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.getSubDoc("forkAhead").getString("nodeID").empty());
        // And re-selecting the purged branch fails (it is gone).
        auto sel = okResult(scrivi_history_select_branch(ROOT, forkNodeID.c_str(), evtB.c_str()));
        REQUIRE_FALSE(sel.getBool("ok"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0104 (3rd investigation, 2026-08-10): does a scene whose baseline is ALREADY
// wrong self-heal? validateSceneHead records a barrier and re-seeds, so the SECOND
// open must be silent. The user's project shows the same 14 scenes re-flagging on
// every open, ~14 barriers per launch, which means the repair is not sticking.
TEST_CASE("C ABI: a mismatching scene stops re-flagging after one repair (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: establish a baseline of "A", then close.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: disk now says something else (a genuine external edit).
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "EDITED OUTSIDE"));
        REQUIRE(r.getBool("externalChange"));   // correct: warn once
    }
    scrivi_free(scrivi_history_close(ROOT));

    // Session 3: the SAME unchanged text must now be accepted — the repair persisted.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "EDITED OUTSIDE"));
        REQUIRE_FALSE(r.getBool("externalChange"));   // must NOT re-flag forever
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0104: the user's exact remaining symptom (2026-08-10) — a scene the writer NEVER
// touches re-flags on every quit/relaunch, forever. An untouched scene never saves, so
// noteScenePersisted never runs for it; the ONLY thing that can update its baseline is
// validateSceneHead's repair. If that repair does not survive to the next open, the
// scene re-flags indefinitely. Three opens, one genuine external edit, no saves at all.
TEST_CASE("C ABI: an UNTOUCHED mismatching scene heals without any save (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: baseline "A" recorded via the save path, then closed.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: disk differs. Warn once, repair, close. NO save this session.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "CHANGED"));
        REQUIRE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));

    // Sessions 3 and 4: same unchanged text, still no saves. Must be silent BOTH times —
    // one repeat would be the reported "new notice every relaunch".
    for (int i = 0; i < 2; ++i) {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "CHANGED"));
        REQUIRE_FALSE(r.getBool("externalChange"));
        scrivi_free(scrivi_history_close(ROOT));
    }
}

// I-0104 — the barrier LOOP (user-reported 2026-08-10, forensics on the real project).
//
// The earlier "heals without any save" test passed while the writer's project still
// re-flagged 14 scenes on every launch, because it never forced a checkpoint between
// the repair and the close. checkpoint() preferred `loadedHeadHashes_` — the value read
// from state.json at OPEN — over the floor the repair had just adopted from disk, so it
// wrote the stale hash straight back. Every open then repeated: warn, repair, persist
// stale, forever. On the real project 13 of 14 stuck scenes had a *superseded* floor's
// hash in state.json while the newest floor matched the file exactly.
TEST_CASE("C ABI: a repaired baseline survives a mid-session checkpoint (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: repair, then CHECKPOINT explicitly before closing — the ordering the
    // real app hits (checkpoint also fires every 200 records, not just at close).
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "CHANGED OUTSIDE"));
        REQUIRE(r.getBool("externalChange"));
    }
    forceCheckpoint(ROOT);
    scrivi_free(scrivi_history_close(ROOT));

    // Sessions 3-5: the repair must hold. Three cycles because the user reported the
    // count climbing by one on EVERY relaunch.
    for (int i = 0; i < 3; ++i) {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "CHANGED OUTSIDE"));
        REQUIRE_FALSE(r.getBool("externalChange"));
        forceCheckpoint(ROOT);
        scrivi_free(scrivi_history_close(ROOT));
    }
}

// I-0104 — the stale-hash source, isolated. A scene can be checkpointed WITHOUT being
// validated in that session (the app validates only the scenes it loaded into the
// editor; checkpoint persists every scene in floorTexts()). For those scenes the old
// code wrote `loadedHeadHashes_` — the value read at open — even though the floor had
// since been re-seeded from disk by an earlier repair. state.json therefore kept a
// superseded hash, which is exactly what forensics found on the writer's project:
// 13 of 14 stuck scenes had the hash of an OLD floor while the newest floor matched
// the file byte-for-byte.
TEST_CASE("C ABI: checkpoint persists the CURRENT floor, not the hash read at open (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Session 1: baseline "ORIGINAL".
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "ORIGINAL"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "ORIGINAL"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: repair to "REPAIRED", then close (state.json should now say REPAIRED).
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_validate_scene(ROOT, "scene_a", "REPAIRED"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 3: open and checkpoint WITHOUT validating this scene — the case that
    // regressed. If checkpoint writes the open-time hash instead of the current floor,
    // it rewrites the stale value and the next session warns all over again.
    scrivi_free(scrivi_history_open(ROOT));
    forceCheckpoint(ROOT);
    scrivi_free(scrivi_history_close(ROOT));

    // Session 4: the repaired baseline must still hold.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "REPAIRED"));
        REQUIRE_FALSE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0104 — THE LOOP, finally reproduced (forensics on the writer's project, 2026-08-10).
//
// Two conditions must hold together, which is why earlier attempts kept passing:
//   1. state.json holds a STALE hash (loadedHeadHashes_ is seeded from it at open), and
//   2. the replayed FLOOR already equals the file on disk.
//
// Then every open: validateSceneHead compares disk against the stale loadedHeadHashes_
// -> mismatch -> barrier + reseedSceneFloor (a NO-OP, the floor already equals disk) ->
// checkpoint() writes loadedHeadHashes_ back -> unchanged. Warn, "repair", persist stale,
// forever. On the real project all 14 stuck scenes had exactly this shape: newest floor
// == file byte-for-byte, state.json holding a superseded hash.
//
// This test writes state.json directly to construct the condition, because it is a
// PERSISTED inconsistency — no sequence of clean API calls produces it.
TEST_CASE("C ABI: a stale state.json hash does not re-warn forever (I-0104 loop)",
          "[HistoryCApi][I-0104]") {
    namespace fs = std::filesystem;
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    const std::string TEXT = "the text that is genuinely on disk";

    // Session 1: establish floor == TEXT, closed normally.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", TEXT.c_str()));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", TEXT.c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // Corrupt ONLY state.json's head hash, leaving the log's floor correct.
    {
        const fs::path sp = fs::path(ROOT_.path) / "history" / "state.json";
        std::ifstream in(sp); std::stringstream ss; ss << in.rdbuf(); in.close();
        auto parsed = parseJson(ss.str());
        REQUIRE(parsed.ok());
        std::string doc = ss.str();
        const std::string bad = "0000000000000000000000000000000000000000000000000000000000000000";
        // Replace the scene's sha256 with a hash that matches nothing.
        auto pos = doc.find("\"sha256\"");
        REQUIRE(pos != std::string::npos);
        auto q1 = doc.find('"', doc.find(':', pos)); auto q2 = doc.find('"', q1 + 1);
        doc = doc.substr(0, q1 + 1) + bad + doc.substr(q2);
        std::ofstream out(sp); out << doc; out.close();
    }
    // [I-0299]: a log written since then also RECORDS each save's bytes, and that record outranks state.json — so a stale
    // state.json alone no longer warns at all. This test is about the loop on a log from BEFORE that (no such records):
    // strip them, so the log is exactly what an older build wrote.
    {
        const fs::path lp = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";
        std::ifstream in(lp); std::string line, kept;
        while (std::getline(in, line)) {
            if (line.find("\"rec\":\"persisted\"") == std::string::npos) kept += line + "\n";
        }
        in.close();
        std::ofstream out(lp); out << kept; out.close();
    }

    // First open after corruption: warning here is CORRECT — as far as history knows,
    // the file no longer matches its recorded baseline.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", TEXT.c_str()));
        REQUIRE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));

    // Every subsequent open must be SILENT. This is the actual defect: the repair must
    // persist, so the writer is told once and never again.
    for (int cycle = 2; cycle <= 4; ++cycle) {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", TEXT.c_str()));
        REQUIRE_FALSE(r.getBool("externalChange"));
        scrivi_free(scrivi_history_close(ROOT));
    }
}

// I-0104 — THE actual barrier loop, root-caused by an instrumented probe on a copy of
// the writer's project (2026-08-11).
//
// The repair was never broken. `validateSceneHead` recorded a barrier and re-seeded the
// floor from disk correctly EVERY time — forensics showed the floor had been right for
// 77 consecutive repairs while `state.json` stayed frozen on floor #2 of 79. What was
// missing is that the app never CLOSED the history on quit, so `checkpoint()` never ran
// and the repaired baseline died with the process. Next launch: same stale hash, same
// barrier, forever, whether or not the writer touched the scene.
//
// This test asserts the persistence contract the app depends on: a repair that is
// followed by a close must survive, and the scene must never warn twice.
TEST_CASE("C ABI: an externalChange repair is lost unless the history is CLOSED (I-0104)",
          "[HistoryCApi][I-0104]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    const std::string DISK = "the text that is really on disk";

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "original"));
    scrivi_free(scrivi_history_note_scene_persisted(ROOT, "scene_a", "original"));
    scrivi_free(scrivi_history_close(ROOT));

    // Session 2: the file differs → warn once, repair, and CLOSE (the fix). Closing is
    // what writes state.json; the app previously skipped it entirely on quit.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", DISK.c_str()));
        REQUIRE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));

    // Sessions 3-5: silent. The writer is told once, not on every launch.
    for (int cycle = 3; cycle <= 5; ++cycle) {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", DISK.c_str()));
        REQUIRE_FALSE(r.getBool("externalChange"));
        scrivi_free(scrivi_history_close(ROOT));
    }

    // And a genuine external edit is still caught afterwards — the repair must not have
    // desensitised the check.
    scrivi_free(scrivi_history_open(ROOT));
    {
        auto r = okResult(scrivi_history_validate_scene(ROOT, "scene_a", "edited again elsewhere"));
        REQUIRE(r.getBool("externalChange"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0110 — replaying a purge that contains the current node must not break open().
//
// Reported 2026-08-11 from the writer's real project:
//   [Scrivi] historyOpen failed: ScriviError(code: 13,
//     "unhandled exception: HistoryService: unknown node evt_019ff122-...")
// The project opened with NO undo/redo at all.
//
// Forensics: the log's LAST ctl record was a purge whose branchRootEventID was an
// ANCESTOR of the newest event. On replay, applyLoadedEviction erased that subtree —
// including the node currentNodeID_ pointed at — and nothing walked the pointer back,
// so the next nodeRef() threw and the exception escaped scrivi_history_open.
//
// pruneInconsistentNodes already had this guard; the eviction path did not.
TEST_CASE("C ABI: open survives a purge that contains the current node (I-0110)",
          "[HistoryCApi][I-0110]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    // Build a fork so there is a non-primary branch to purge, then leave the current
    // pointer ON that branch — the shape that made the purge swallow it.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "base", recordParams("typing", 0, 4).c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "base one", recordParams("typing", 4, 8).c_str()));
    scrivi_free(scrivi_history_undo(ROOT));
    // Fork: this branch becomes primary and the current pointer sits on it.
    std::string branchRoot;
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "base two", recordParams("typing", 4, 8).c_str()));
        branchRoot = r.getString("eventID");
    }
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "base two three", recordParams("typing", 8, 14).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // Purge the branch the current pointer is inside. The endpoint refuses to purge a
    // live branch, so append the ctl:purge directly — which is exactly the on-disk
    // state the writer's log was in.
    {
        namespace fs = std::filesystem;
        const fs::path log = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";
        std::ofstream out(log, std::ios::app);
        out << "{\"rec\":\"ctl\",\"seq\":1,\"op\":\"purge\",\"branchRootEventID\":\""
            << branchRoot << "\"}\n";
    }

    // Must open cleanly (pointer walked back), not throw.
    {
        auto env = envelope(scrivi_history_open(ROOT));
        REQUIRE(env.getBool("ok"));
    }
    // And the surviving history is usable rather than merely non-crashing.
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "recovered text", recordParams("typing", 0, 14).c_str()));
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0111 — prune-driven purge records must carry a sane sequence number.
//
// Found while investigating I-0110 (2026-08-11): the writer's log held 13 ctl:purge
// records all stamped **seq 1**, producing 11 sequence regressions in a 3,607-record
// log. Cause: `openOrCreate` ran `pruneInconsistentNodes()` + `persistPurge()` while
// `lastSeq_` was still 0 — the replayed high-water mark was not adopted until ~34
// lines later. persistPurge stamps `++lastSeq_`, so each wrote seq 1.
//
// Replay itself is ordered by file position, not seq, so nothing malfunctioned — but
// the numbers were meaningless and actively misled log forensics. This asserts the
// monotonic-sequence invariant the format implies.
TEST_CASE("C ABI: a prune-driven purge does not reset the sequence counter (I-0111)",
          "[HistoryCApi][I-0111]") {
    namespace fs = std::filesystem;
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    std::string lastEventID;
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    for (int i = 1; i <= 5; ++i) {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", std::string(static_cast<std::size_t>(i), 'x').c_str(),
            recordParams("typing", i - 1, i).c_str()));
        lastEventID = r.getString("eventID");
    }
    scrivi_free(scrivi_history_close(ROOT));

    // Append an event whose diff cannot have come from its scene's text, so the next
    // open's pruneInconsistentNodes() drops it AND calls persistPurge() — the path
    // that used to stamp seq 1 because lastSeq_ had not been adopted yet.
    {
        const fs::path log = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";
        std::ofstream out(log, std::ios::app);
        out << R"({"rec":"event","seq":9000,"eventID":"evt_bogus",)"
            << R"("parentID":")" << lastEventID << R"(","kind":"typing","sceneID":"scene_a",)"
            << R"("diff":{"offsetUtf8":0,"removed":"NOT-THE-TEXT","inserted":"zz"},)"
            << R"("cursorBefore":0,"cursorAfter":2,"timestamp":"2026-08-11T00:00:00Z",)"
            << R"("sessionID":"ses_x"})" << "\n";
    }

    // This open prunes the bogus node and persists a ctl:purge for it.
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_close(ROOT));

    // That purge must carry a seq above the replayed high-water mark (9000), not 1.
    const std::string log = readHistoryLog(ROOT);
    std::istringstream in(log);
    std::string line;
    bool sawPurge = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto parsed = parseJson(line);
        if (!parsed.ok()) continue;
        const JsonDoc d = std::move(parsed.value());
        if (d.getString("rec") == "ctl" && d.getString("op") == "purge") {
            sawPurge = true;
            INFO("purge record: " << line);
            REQUIRE(d.getInt64("seq") > 9000);
        }
    }
    REQUIRE(sawPurge);   // the test is meaningless if no purge was written
}

// ── I-0270: an edit across scene breaks is ONE undo step ───────────────────────────
// A delete/cut over a cross-scene selection removes text from EACH scene and keeps the
// scenes (user ruling 2026-10-02). The app records one event per scene, all sharing a
// groupID; one undo must restore EVERY scene, one redo re-apply them all.

TEST_CASE("C ABI: one undo restores every scene of an edit group; one redo re-applies it (I-0270)",
          "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "AAA bbb"));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_b", "ccc DDD"));

    // An ordinary event first — the group must not swallow it.
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AAA bbb!", recordParams("typing", 7, 8).c_str()));
    // The grouped delete: tail of scene_a, head of scene_b.
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AAA", recordParamsInGroup("delete", 8, 3, "grp_1").c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_b", "DDD", recordParamsInGroup("delete", 0, 0, "grp_1").c_str()));

    {   // ONE undo → both scenes back, newest step first.
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arraySize("changes") == 2);
        REQUIRE(r.arrayItem("changes", 0).getString("sceneID") == "scene_b");
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "ccc DDD");
        REQUIRE(r.arrayItem("changes", 1).getString("sceneID") == "scene_a");
        REQUIRE(r.arrayItem("changes", 1).getString("newText") == "AAA bbb!");
        REQUIRE(r.arrayItem("changes", 1).getInt64("cursorAfter") == 8);
        REQUIRE(r.getBool("canUndo"));
    }
    {   // The NEXT undo is the ordinary event alone.
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.arraySize("changes") == 1);
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "AAA bbb");
    }
    scrivi_free(scrivi_history_redo(ROOT));   // the ordinary event
    {   // ONE redo → both scenes re-applied, in recorded order.
        auto r = okResult(scrivi_history_redo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arraySize("changes") == 2);
        REQUIRE(r.arrayItem("changes", 0).getString("sceneID") == "scene_a");
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "AAA");
        REQUIRE(r.arrayItem("changes", 1).getString("sceneID") == "scene_b");
        REQUIRE(r.arrayItem("changes", 1).getString("newText") == "DDD");
        REQUIRE_FALSE(r.getBool("canRedo"));
    }
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: an edit group survives close/re-open and is persisted only when set (I-0270)",
          "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "AAA bbb"));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_b", "ccc DDD"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AAA bbb!", recordParams("typing", 7, 8).c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "AAA", recordParamsInGroup("delete", 8, 3, "grp_1").c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_b", "DDD", recordParamsInGroup("delete", 0, 0, "grp_1").c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    const std::string log = readHistoryLog(ROOT);
    std::size_t tagged = 0, pos = 0;
    while ((pos = log.find("\"groupID\":\"grp_1\"", pos)) != std::string::npos) { ++tagged; ++pos; }
    REQUIRE(tagged == 2);                                   // both grouped events, nothing else

    scrivi_free(scrivi_history_open(ROOT));
    auto r = okResult(scrivi_history_undo(ROOT));
    REQUIRE(r.arraySize("changes") == 2);
    REQUIRE(r.arrayItem("changes", 0).getString("newText") == "ccc DDD");
    REQUIRE(r.arrayItem("changes", 1).getString("newText") == "AAA bbb!");
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("C ABI: two adjacent edit groups undo separately (I-0270)", "[HistoryCApi]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "123456"));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_b", "abcdef"));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "12345", recordParamsInGroup("delete", 6, 5, "grp_1").c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_b", "bcdef", recordParamsInGroup("delete", 0, 0, "grp_1").c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "1234", recordParamsInGroup("delete", 5, 4, "grp_2").c_str()));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_b", "cdef", recordParamsInGroup("delete", 0, 0, "grp_2").c_str()));

    auto r2 = okResult(scrivi_history_undo(ROOT));
    REQUIRE(r2.arraySize("changes") == 2);
    REQUIRE(r2.arrayItem("changes", 0).getString("newText") == "bcdef");
    REQUIRE(r2.arrayItem("changes", 1).getString("newText") == "12345");
    auto r1 = okResult(scrivi_history_undo(ROOT));
    REQUIRE(r1.arraySize("changes") == 2);
    REQUIRE(r1.arrayItem("changes", 0).getString("newText") == "abcdef");
    REQUIRE(r1.arrayItem("changes", 1).getString("newText") == "123456");
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0268 — an event whose PARENT never reached the log must not break open().
//
// Reported 2026-10-01 from the writer's real project:
//   [Scrivi] historyOpen failed: ScriviError(code: 13,
//     "unhandled exception: HistoryService: unknown node evt_01a0f3d6-...")
// Same message as I-0110, different path. Forensics on a COPY of the log: seq 3862 →
// 3869, and the last record (seq 3869) named a parent that appears nowhere. The system
// log showed the USB drive holding the project dropping off the bus 15:41:40–15:42:48;
// the parent was minted at 15:42:04 and its append failed silently; the child, at
// 15:42:50, landed. Replay then walked current→root into the missing parent.
//
// This reproduces that log shape directly: drop a mid-chain event line, so the next
// event (the current node) is an orphan.
TEST_CASE("C ABI: open survives an event whose parent is missing from the log (I-0268)",
          "[HistoryCApi][I-0268]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "one", recordParams("typing", 0, 3).c_str()));
    std::string lostID;
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "one two", recordParams("typing", 3, 7).c_str()));
        lostID = r.getString("eventID");
    }
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "one two three", recordParams("typing", 7, 13).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    // Remove the middle event's line — the append that never reached the disk.
    {
        namespace fs = std::filesystem;
        const fs::path log = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";
        std::ifstream in(log);
        std::string kept, line;
        while (std::getline(in, line)) {
            if (line.find("\"eventID\":\"" + lostID + "\"") == std::string::npos) {
                kept += line + "\n";
            }
        }
        in.close();
        std::ofstream(log, std::ios::trunc) << kept;
        REQUIRE(readHistoryLog(ROOT_.path).find("\"eventID\":\"" + lostID + "\"") == std::string::npos);
    }

    // Must open cleanly, not throw.
    {
        auto env = envelope(scrivi_history_open(ROOT));
        REQUIRE(env.getBool("ok"));
        REQUIRE(env.getSubDoc("result").getBool("canUndo"));
    }
    // The pointer fell back to the last node the log pointed at that survived ("one"),
    // not to the root: the first undo restores the text BEFORE "one".
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "");
    }
    // And the history is usable: a new edit records and undoes.
    scrivi_free(scrivi_history_redo(ROOT));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "one more", recordParams("typing", 3, 8).c_str()));
    {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == "one");
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// I-0268 — the CAUSE: a failed append was discarded while the node stayed in memory.
//
// An unwritable log stands in for the unmounted volume. The event recorded during the
// outage must reach the log once appends succeed again, ahead of the next record.
TEST_CASE("C ABI: an event recorded while the log is unwritable is written once it recovers "
          "(I-0268)", "[HistoryCApi][I-0268]") {
    namespace fs = std::filesystem;
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    const fs::path log = fs::path(ROOT_.path) / "history" / "log-000001.jsonl";

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "one", recordParams("typing", 0, 3).c_str()));
    scrivi_free(scrivi_wait_for_writes(ROOT, 0, -1));   // EP-052: appends are queued — land this one before the outage

    // "Unmount": the log cannot be opened for append.
    fs::permissions(log, fs::perms::owner_read, fs::perm_options::replace);
    if (std::ofstream(log, std::ios::app)) {
        fs::permissions(log, fs::perms::owner_read | fs::perms::owner_write,
                        fs::perm_options::replace);
        scrivi_free(scrivi_history_close(ROOT));
        SKIP("running as a user that ignores file permissions (root)");
    }
    std::string outageID;
    {
        auto r = okResult(scrivi_history_record_event(
            ROOT, "scene_a", "one two", recordParams("typing", 3, 7).c_str()));
        outageID = r.getString("eventID");
    }
    {   // EP-052: the queued append was TRIED, failed, and says so
        auto w = okResult(scrivi_wait_for_writes(ROOT, 0, -1));
        REQUIRE(w.arraySize("outcomes") == 1);
        CHECK(w.arrayItem("outcomes", 0).getString("kind") == "history");
        CHECK_FALSE(w.arrayItem("outcomes", 0).getBool("ok"));
    }
    REQUIRE(readHistoryLog(ROOT_.path).find(outageID) == std::string::npos);   // not on disk

    // "Remount", then the next record.
    fs::permissions(log, fs::perms::owner_read | fs::perms::owner_write,
                    fs::perm_options::replace);
    scrivi_free(scrivi_history_record_event(
        ROOT, "scene_a", "one two three", recordParams("typing", 7, 13).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    const std::string text = readHistoryLog(ROOT_.path);
    REQUIRE(text.find("\"eventID\":\"" + outageID + "\"") != std::string::npos);

    // The full chain replays: three undos walk back to the empty seed.
    {
        auto env = envelope(scrivi_history_open(ROOT));
        REQUIRE(env.getBool("ok"));
    }
    for (const char* expected : {"one two", "one", ""}) {
        auto r = okResult(scrivi_history_undo(ROOT));
        REQUIRE(r.getBool("moved"));
        REQUIRE(r.arrayItem("changes", 0).getString("newText") == expected);
    }
    scrivi_free(scrivi_history_close(ROOT));
}

// ---------------------------------------------------------------------------
// T-0400 (SP-200) — compaction: the live tree written to log-(N+1).jsonl, state.json moved to it, the old segment removed
// at the next open (design `Scrivi_History_Load_Design_v0_1.md` §2). Through scrivi_*.
// ---------------------------------------------------------------------------

namespace {

namespace stdfs = std::filesystem;

std::vector<std::string> segmentsOf(const std::string& root) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& e : stdfs::directory_iterator(stdfs::path(root) / "history", ec)) {
        const auto name = e.path().filename().string();
        if (name.rfind("log-", 0) == 0 && e.path().extension() == ".jsonl") out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string activeSegmentOf(const std::string& root) {
    std::ifstream in(stdfs::path(root) / "history" / "state.json");
    std::stringstream ss; ss << in.rdbuf();
    return parseJson(ss.str()).value().getString("activeLogSegment");
}

void setActiveSegment(const std::string& root, const std::string& name) {
    const auto path = stdfs::path(root) / "history" / "state.json";
    std::ifstream in(path);
    std::stringstream ss; ss << in.rdbuf();
    in.close();
    auto parsed = parseJson(ss.str());
    JsonDoc st = std::move(parsed.value());
    st.setString("activeLogSegment", name);
    std::ofstream(path) << st.dump(2);
}

// Everything the tree card and undo see: the whole tree, as JSON — with each node's children sorted. ⚠️ ANY reload orders
// a fork's children by eventID (`finalizeLoad`), and two IDs minted in the same millisecond are not in creation order; this
// test forks within one millisecond (a writer cannot). Which child is primary is recorded and compared.
std::string treeOf(const char* root) {
    const auto t = okResult(scrivi_history_get_tree(root, R"({"maxNodes":100000})"));
    std::string out = t.getString("rootID") + "|" + t.getString("currentNodeID") + "|" + std::to_string(t.getInt("totalNodeCount"));
    for (std::size_t i = 0; i < t.arraySize("nodes"); ++i) {
        auto n = t.arrayItem("nodes", i);
        auto kids = n.getStringArray("childIDs");
        std::sort(kids.begin(), kids.end());
        std::string k;
        for (const auto& c : kids) k += c + ",";
        n.setString("childIDs", k);
        out += "\n" + n.dump(-1);
    }
    return out;
}

// A history past capacity — more than 2,000 dead records — with forks, a branch re-selected, a barrier carrying a text,
// and an edit group across two scenes. Returns the texts ten undos produce from the end, then redoes them.
std::vector<std::string> buildLongHistory(const char* root) {
    scrivi_free(scrivi_history_open(root));
    { JsonDoc s; s.setInt("capacityEvents", 50); scrivi_free(scrivi_history_set_settings(root, s.dump().c_str())); }
    std::string a = "Alpha.", b = "Beta.";
    scrivi_free(scrivi_history_seed_scene(root, "scene_a", a.c_str()));
    scrivi_free(scrivi_history_seed_scene(root, "scene_b", b.c_str()));
    for (int i = 0; i < 2500; ++i) {
        std::string& t = (i % 3) ? a : b;
        const char* scene = (i % 3) ? "scene_a" : "scene_b";
        const auto before = static_cast<int64_t>(t.size());
        t += " s" + std::to_string(i) + ".";
        scrivi_free(scrivi_history_record_event(root, scene, t.c_str(),
                                                recordParams("typing", before, static_cast<int64_t>(t.size())).c_str()));
    }
    // A fork near the end, the OTHER branch re-selected, then back on it.
    auto u = okResult(scrivi_history_undo(root));
    REQUIRE(u.getBool("moved"));
    const std::string undone = u.arrayItem("changes", 0).getString("newText");
    a = undone;   // the last event was in scene_a (2499 % 3 != 0)
    a += " fork.";
    okResult(scrivi_history_record_event(root, "scene_a", a.c_str(),
                                         recordParams("typing", static_cast<int64_t>(undone.size()),
                                                      static_cast<int64_t>(a.size())).c_str()));
    auto back = okResult(scrivi_history_undo(root));
    const std::string fork = back.getSubDoc("forkAhead").getString("nodeID");
    REQUIRE_FALSE(fork.empty());
    const auto kids = back.getSubDoc("forkAhead");
    // The child with the LOWER eventID: a reload's default primary is the highest, so only the recorded choice keeps it.
    std::string other;
    for (std::size_t i = 0; i < kids.arraySize("children"); ++i) {
        const auto id = kids.arrayItem("children", i).getString("eventID");
        if (other.empty() || id < other) other = id;
    }
    scrivi_free(scrivi_history_select_branch(root, fork.c_str(), other.c_str()));
    okResult(scrivi_history_redo(root));
    // A barrier that rewrote scene_b, and an edit group across both scenes.
    {
        JsonDoc p; p.setString("barrierKind", "structural"); p.setString("note", "test");
        JsonDoc texts; b = "Rewritten."; texts.setString("scene_b", b); p.setSubDoc("sceneTexts", std::move(texts));
        okResult(scrivi_history_record_barrier(root, p.dump().c_str()));
    }
    const std::string a2 = a + " g.", b2 = b + " g.";
    okResult(scrivi_history_record_event(root, "scene_a", a2.c_str(), recordParamsInGroup("replace", 0, 0, "grp").c_str()));
    okResult(scrivi_history_record_event(root, "scene_b", b2.c_str(), recordParamsInGroup("replace", 0, 0, "grp").c_str()));
    for (int i = 0; i < 3; ++i) {
        const auto before = static_cast<int64_t>(a.size());
        okResult(scrivi_history_record_event(root, "scene_a", (a2 + " t" + std::to_string(i)).c_str(),
                                             recordParams("typing", before, before).c_str()));
    }
    std::vector<std::string> texts;
    for (int i = 0; i < 10; ++i) {
        auto r = okResult(scrivi_history_undo(root));
        if (!r.getBool("moved")) break;
        for (std::size_t c = 0; c < r.arraySize("changes"); ++c) texts.push_back(r.arrayItem("changes", c).getString("newText"));
    }
    for (int i = 0; i < 10; ++i) scrivi_free(scrivi_history_redo(root));
    return texts;
}

std::vector<std::string> undoTexts(const char* root) {
    std::vector<std::string> texts;
    for (int i = 0; i < 10; ++i) {
        auto r = okResult(scrivi_history_undo(root));
        if (!r.getBool("moved")) break;
        for (std::size_t c = 0; c < r.arraySize("changes"); ++c) texts.push_back(r.arrayItem("changes", c).getString("newText"));
    }
    return texts;
}

}  // namespace

TEST_CASE("[T-0400] a long history is compacted at close and reopens as the same tree", "[HistoryCApi][T-0400]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    const auto expectedUndo = buildLongHistory(ROOT);
    const std::string treeBefore = treeOf(ROOT);
    const auto bytesBefore = readHistoryLog(ROOT).size();
    scrivi_free(scrivi_history_close(ROOT));

    // Compacted at close: the new segment is whole and named; the old one waits for the next open.
    CHECK(activeSegmentOf(ROOT_.path) == "log-000002.jsonl");
    CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000001.jsonl", "log-000002.jsonl"});

    scrivi_free(scrivi_history_open(ROOT));
    CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000002.jsonl"});
    const auto bytesAfter = readHistoryLog(ROOT).size();
    INFO("log " << bytesBefore << " -> " << bytesAfter << " bytes");
    CHECK(bytesAfter * 5 < bytesBefore);
    CHECK(treeOf(ROOT) == treeBefore);
    CHECK(undoTexts(ROOT) == expectedUndo);
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[T-0400] a crash at any step of a compaction reopens as the same tree", "[HistoryCApi][T-0400]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    const auto expectedUndo = buildLongHistory(ROOT);
    const std::string treeBefore = treeOf(ROOT);
    scrivi_free(scrivi_history_close(ROOT));
    REQUIRE(segmentsOf(ROOT_.path).size() == 2);

    SECTION("the new segment written, state.json not yet moved: the old segment is read, the new one removed") {
        setActiveSegment(ROOT_.path, "log-000001.jsonl");
        scrivi_free(scrivi_history_open(ROOT));
        // The open removes the stale log-000002, then compacts the long log-000001 again through the write queue: wait
        // for it, or the check races the queued write (passed idle, failed under ctest -j6 on the Linux VM).
        scrivi_free(scrivi_wait_for_writes(ROOT, 0, -1));
        CHECK(activeSegmentOf(ROOT_.path) == "log-000002.jsonl");
        CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000001.jsonl", "log-000002.jsonl"});
    }
    SECTION("state.json moved, the old segment not yet removed: the new one is read, the old one removed") {
        scrivi_free(scrivi_history_open(ROOT));
        CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000002.jsonl"});
    }
    SECTION("state.json unreadable: the newest segment is read") {
        stdfs::remove(stdfs::path(ROOT_.path) / "history" / "state.json");
        scrivi_free(scrivi_history_open(ROOT));
        CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000002.jsonl"});
    }
    CHECK(treeOf(ROOT) == treeBefore);
    CHECK(undoTexts(ROOT) == expectedUndo);
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[T-0400] a short history is not compacted", "[HistoryCApi][T-0400]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    scrivi_free(scrivi_history_record_event(ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    scrivi_free(scrivi_history_close(ROOT));
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_close(ROOT));
    CHECK(segmentsOf(ROOT_.path) == std::vector<std::string>{"log-000001.jsonl"});
}

TEST_CASE("[T-0645] a structural payload is logged as JSON, and a log that stored it as a string still opens",
          "[HistoryCApi][T-0645]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_record_event(ROOT, "scene_a", "before", recordParams("typing", 0, 6).c_str()));
    JsonDoc payload;
    payload.setString("op", "rangeCut");
    payload.setString("rangeJSON", R"({"scenes":[{"sceneID":"scene_a","text":"a \"quoted\" line"}]})");
    JsonDoc bp;
    bp.setString("barrierKind", "rangeCut");
    bp.setSubDoc("structuralPayload", std::move(payload));
    scrivi_free(scrivi_history_record_barrier(ROOT, bp.dump().c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    const auto logPath = stdfs::path(ROOT_.path) / "history" / "log-000001.jsonl";
    std::string log = readHistoryLog(ROOT);
    CHECK(log.find(R"("structuralPayload":{)") != std::string::npos);

    auto payloadAfterReopen = [&] {
        scrivi_free(scrivi_history_open(ROOT));
        auto r = okResult(scrivi_history_undo(ROOT));
        scrivi_free(scrivi_history_redo(ROOT));   // back across it, so the next reopen starts at the same place
        scrivi_free(scrivi_history_close(ROOT));
        return r.getSubDoc("structuralInverse").getSubDoc("payload").getString("rangeJSON");
    };
    CHECK(payloadAfterReopen() == R"({"scenes":[{"sceneID":"scene_a","text":"a \"quoted\" line"}]})");

    // The shape a log written before T-0645 has: the payload as a STRING.
    std::string old;
    {
        std::ifstream in(logPath);
        for (std::string line; std::getline(in, line);) {
            auto parsed = parseJson(line);
            JsonDoc d = std::move(parsed.value());
            if (d.getString("kind") == "structural") {
                const std::string p = d.getSubDoc("structuralPayload").dump(0);
                d.setString("structuralPayload", p);
            }
            old += d.dump(-1) + "\n";
        }
    }
    std::ofstream(logPath) << old;
    REQUIRE(readHistoryLog(ROOT).find(R"("structuralPayload":"{)") != std::string::npos);
    CHECK(payloadAfterReopen() == R"({"scenes":[{"sceneID":"scene_a","text":"a \"quoted\" line"}]})");
}

TEST_CASE("[T-0643] a Replace All is logged as its changes and undoes exactly after a reopen", "[HistoryCApi][T-0643]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    std::string before;
    for (int i = 0; i < 80; ++i) before += "The count rode out of the gate before dawn, and the road was empty. ";
    std::string after = before;
    for (std::size_t p = after.find("the"); p != std::string::npos; p = after.find("the", p + 4)) after.replace(p, 3, "that");
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", before.c_str()));
    okResult(scrivi_history_record_event(ROOT, "scene_a", after.c_str(), recordParams("replace", 0, 0).c_str()));
    scrivi_free(scrivi_history_close(ROOT));

    const std::string log = readHistoryLog(ROOT);
    CHECK(log.find(R"("hunks":[)") != std::string::npos);

    scrivi_free(scrivi_history_open(ROOT));
    auto u = okResult(scrivi_history_undo(ROOT));
    CHECK(u.arrayItem("changes", 0).getString("newText") == before);
    auto r = okResult(scrivi_history_redo(ROOT));
    CHECK(r.arrayItem("changes", 0).getString("newText") == after);
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[T-0644] a structural edit's texts are logged as changes and read back exactly after a reopen",
          "[HistoryCApi][T-0644]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    std::string seed = "UNIQUE-MARKER opens the scene. ";
    for (int i = 0; i < 100; ++i) seed += "The count rode out of the gate before dawn. ";
    const std::string edited = seed + "He did not look back.";
    const std::string after = "A new first line. " + edited;   // what the op left in the scene

    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "S", seed.c_str()));
    okResult(scrivi_history_record_event(ROOT, "S", edited.c_str(), recordParams("typing", 0, 0).c_str()));
    {
        JsonDoc p, texts, before, payload;
        p.setString("barrierKind", "structuredPaste");
        texts.setString("S", after);
        before.setString("S", edited);   // = the history's head: stored as a name only
        payload.setString("op", "structuredPaste");
        p.setSubDoc("sceneTexts", std::move(texts));
        p.setSubDoc("sceneTextsBefore", std::move(before));
        p.setSubDoc("structuralPayload", std::move(payload));
        okResult(scrivi_history_record_barrier(ROOT, p.dump().c_str()));
    }
    scrivi_free(scrivi_history_close(ROOT));

    const std::string log = readHistoryLog(ROOT);
    CHECK(log.find(R"("sceneTextDiffs")") != std::string::npos);
    CHECK(log.find(R"("sceneTextsBeforeSame":["S"])") != std::string::npos);
    std::size_t copies = 0;
    for (auto p = log.find("UNIQUE-MARKER"); p != std::string::npos; p = log.find("UNIQUE-MARKER", p + 1)) ++copies;
    CHECK(copies == 1);   // the seed's floor only — not again in the barrier's after and before texts

    scrivi_free(scrivi_history_open(ROOT));
    // The next edit diffs against what the op left: undoing it gives exactly that.
    okResult(scrivi_history_record_event(ROOT, "S", (after + "!").c_str(), recordParams("typing", 0, 0).c_str()));
    CHECK(okResult(scrivi_history_undo(ROOT)).arrayItem("changes", 0).getString("newText") == after);
    CHECK(okResult(scrivi_history_undo(ROOT)).contains("structuralInverse"));   // across the op
    CHECK(okResult(scrivi_history_undo(ROOT)).arrayItem("changes", 0).getString("newText") == seed);
    scrivi_free(scrivi_history_close(ROOT));
}

// ── [SP-292] (EP-062): what housekeeping drops is archived, and the whole history walks from first to last ──────────
namespace {

struct Walked { std::string id, parent, sceneID, reason; bool archived = false; };

std::vector<Walked> walkAll(const char* root) {
    std::vector<Walked> out;
    std::string after;
    for (;;) {
        JsonDoc o;
        if (!after.empty()) o.setString("afterEventID", after);
        o.setInt("limit", 700);   // several pages
        const auto page = okResult(scrivi_history_walk(root, o.dump().c_str()));
        for (std::size_t i = 0; i < page.arraySize("events"); ++i) {
            const auto e = page.arrayItem("events", i);
            out.push_back({e.getString("eventID"), e.getString("parentID"), e.getString("sceneID"), e.getString("reason"),
                           e.getBool("archived")});
        }
        after = page.getString("next");
        if (after.empty()) return out;
    }
}

std::vector<std::string> archiveFilesOf(const std::string& root) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& e : stdfs::directory_iterator(stdfs::path(root) / "history" / "archive", ec)) {
        out.push_back(e.path().filename().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string fileText(const stdfs::path& p) { std::ifstream in(p); std::stringstream ss; ss << in.rdbuf(); return ss.str(); }

// buildLongHistory's text of each scene after its first `n` typing events (i < n).
std::pair<std::string, std::string> longHistoryTexts(int n) {
    std::string a = "Alpha.", b = "Beta.";
    for (int i = 0; i < n; ++i) ((i % 3) ? a : b) += " s" + std::to_string(i) + ".";
    return {a, b};
}

// Every event once; every parent before its child; the first has none.
void requireParentsFirst(const std::vector<Walked>& w) {
    std::set<std::string> seen;
    REQUIRE_FALSE(w.empty());
    CHECK(w.front().parent.empty());
    for (const auto& e : w) {
        INFO(e.id);
        REQUIRE(seen.insert(e.id).second);
        if (&e != &w.front()) REQUIRE(seen.contains(e.parent));
    }
}

}  // namespace

TEST_CASE("[SP-292] eviction archives what it drops; the walk reaches the first word", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);   // capacity 50: all but the last ~50 of 2,500+ events evicted
    const std::string treeBefore = treeOf(ROOT);
    const auto expectedUndo = undoTexts(ROOT);
    for (int i = 0; i < 10; ++i) scrivi_free(scrivi_history_redo(ROOT));
    const auto walkedBefore = walkAll(ROOT);   // from the log: nothing archived on disk yet
    scrivi_free(scrivi_history_close(ROOT));

    CHECK(archiveFilesOf(ROOT_.path) == std::vector<std::string>{"arch-000001.jsonl"});
    const auto walked = walkAll(ROOT);
    requireParentsFirst(walked);
    CHECK(walked.size() == walkedBefore.size());
    CHECK(walked.size() > 2500);
    const auto archived = std::count_if(walked.begin(), walked.end(), [](const Walked& e) { return e.archived; });
    CHECK(archived > 2400);
    CHECK(walked[0].reason == "evicted");

    // The chain is single until buildLongHistory forks off typing event 2,499; past it, siblings minted together can sort
    // either way, so 2,499 is the last event whose place in the walk is fixed. The first ones are the first words.
    for (int i : {1, 2, 2499}) {
        const auto [a, b] = longHistoryTexts(i);
        const auto t = okResult(scrivi_history_text_at(ROOT, walked[static_cast<std::size_t>(i - 1)].id.c_str(), ""))
                           .getSubDoc("texts");
        INFO("after typing event " << i);
        CHECK(t.getString("scene_a") == a);
        CHECK(t.getString("scene_b") == b);
    }
    // One scene only.
    const auto one = okResult(scrivi_history_text_at(ROOT, walked[0].id.c_str(), "scene_b")).getSubDoc("texts");
    CHECK(one.objectKeys() == std::vector<std::string>{"scene_b"});

    // The live tree is what it was: undo and the tree card see no archive.
    scrivi_free(scrivi_history_open(ROOT));
    CHECK(treeOf(ROOT) == treeBefore);
    CHECK(undoTexts(ROOT) == expectedUndo);
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[SP-292] a purged branch is archived; a deleted one is gone", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    { JsonDoc s; s.setInt("capacityEvents", 50); scrivi_free(scrivi_history_set_settings(ROOT, s.dump().c_str())); }
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", "A"));
    okResult(scrivi_history_record_event(ROOT, "scene_a", "AB", recordParams("typing", 1, 2).c_str()));
    // Three children of "AB": purged, deleted, kept.
    const auto purged = okResult(scrivi_history_record_event(ROOT, "scene_a", "ABp", recordParams("typing", 2, 3).c_str()))
                            .getString("eventID");
    okResult(scrivi_history_undo(ROOT));
    const auto deleted = okResult(scrivi_history_record_event(ROOT, "scene_a", "ABd", recordParams("typing", 2, 3).c_str()))
                             .getString("eventID");
    okResult(scrivi_history_undo(ROOT));
    okResult(scrivi_history_record_event(ROOT, "scene_a", "ABk", recordParams("typing", 2, 3).c_str()));
    REQUIRE(okResult(scrivi_history_purge_branch(ROOT, purged.c_str())).getBool("ok"));
    REQUIRE(okResult(scrivi_history_delete_branch(ROOT, deleted.c_str())).getBool("ok"));

    auto find = [](const std::vector<Walked>& w, const std::string& id) {
        return std::find_if(w.begin(), w.end(), [&](const Walked& e) { return e.id == id; });
    };
    {   // Before any compaction: read from the log.
        const auto w = walkAll(ROOT);
        REQUIRE(find(w, purged) != w.end());
        CHECK(find(w, purged)->archived);
        CHECK(find(w, purged)->reason == "purged");
        CHECK(find(w, deleted) == w.end());
    }
    // Enough events past capacity that the close compacts, and the archive is written.
    std::string t = "ABk";
    for (int i = 0; i < 2500; ++i) {
        const auto before = static_cast<int64_t>(t.size());
        t += "x";
        scrivi_free(scrivi_history_record_event(ROOT, "scene_a", t.c_str(), recordParams("typing", before, before + 1).c_str()));
    }
    scrivi_free(scrivi_history_close(ROOT));
    const std::string arch = fileText(stdfs::path(ROOT_.path) / "history" / "archive" / "arch-000001.jsonl");
    CHECK(arch.find(purged) != std::string::npos);
    CHECK(arch.find(deleted) == std::string::npos);

    const auto w = walkAll(ROOT);
    requireParentsFirst(w);
    REQUIRE(find(w, purged) != w.end());
    CHECK(find(w, purged)->reason == "purged");
    CHECK(find(w, deleted) == w.end());
    const auto t2 = okResult(scrivi_history_text_at(ROOT, purged.c_str(), "scene_a")).getSubDoc("texts");
    CHECK(t2.getString("scene_a") == "ABp");
}

TEST_CASE("[SP-292] a compaction repeated after a crash archives nothing twice", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);
    scrivi_free(scrivi_history_close(ROOT));
    const auto walked = walkAll(ROOT);
    const auto history = stdfs::path(ROOT_.path) / "history";
    const std::string firstArchive = fileText(history / "archive" / "arch-000001.jsonl");

    // The archive written, the new segment never moved to: state.json names the old one.
    stdfs::remove(history / "log-000002.jsonl");
    setActiveSegment(ROOT_.path, "log-000001.jsonl");
    scrivi_free(scrivi_history_open(ROOT));   // compacts log-000001 again
    scrivi_free(scrivi_history_close(ROOT));
    CHECK(archiveFilesOf(ROOT_.path) == std::vector<std::string>{"arch-000001.jsonl"});
    const auto again = walkAll(ROOT);
    CHECK(again.size() == walked.size());
    requireParentsFirst(again);
    const std::string secondArchive = fileText(history / "archive" / "arch-000001.jsonl");
    CHECK(std::count(firstArchive.begin(), firstArchive.end(), '\n') ==
          std::count(secondArchive.begin(), secondArchive.end(), '\n'));
}

TEST_CASE("[SP-292] a log from before EP-062 archives what it still holds at its first compaction", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);
    scrivi_free(scrivi_wait_for_writes(ROOT, 0, -1));
    const auto walked = walkAll(ROOT);
    // The session ends without a close (no compaction), and its purge records lose their reasons, as an old log's had.
    const auto log = stdfs::path(ROOT_.path) / "history" / "log-000001.jsonl";
    std::string text = fileText(log);
    for (std::size_t at; (at = text.find(R"(,"reason":"evicted")")) != std::string::npos;) text.erase(at, 19);
    std::ofstream(log, std::ios::trunc) << text;
    CHECK(archiveFilesOf(ROOT_.path).empty());

    scrivi_free(scrivi_history_open(ROOT));   // replays, drops, compacts: the drops go to the archive
    scrivi_free(scrivi_history_close(ROOT));
    CHECK(archiveFilesOf(ROOT_.path) == std::vector<std::string>{"arch-000001.jsonl"});
    const auto w = walkAll(ROOT);
    CHECK(w.size() == walked.size());
    requireParentsFirst(w);
    const auto [a, b] = longHistoryTexts(1);
    CHECK(okResult(scrivi_history_text_at(ROOT, w[0].id.c_str(), "scene_b")).getSubDoc("texts").getString("scene_b") == b);
}

TEST_CASE("[SP-292] an edit dropped as inconsistent is archived, marked", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    std::string last;
    scrivi_free(scrivi_history_open(ROOT));
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_a", ""));
    for (int i = 1; i <= 3; ++i) {
        last = okResult(scrivi_history_record_event(ROOT, "scene_a", std::string(static_cast<std::size_t>(i), 'x').c_str(),
                                                    recordParams("typing", i - 1, i).c_str())).getString("eventID");
    }
    scrivi_free(scrivi_history_close(ROOT));
    std::ofstream(stdfs::path(ROOT_.path) / "history" / "log-000001.jsonl", std::ios::app)
        << R"({"rec":"event","seq":9000,"eventID":"evt_bogus","parentID":")" << last
        << R"(","kind":"typing","sceneID":"scene_a","diff":{"offsetUtf8":0,"removed":"NOT-THE-TEXT","inserted":"zz"},)"
        << R"("cursorBefore":0,"cursorAfter":2,"timestamp":"2026-12-16T00:00:00Z","sessionID":"ses_x"})" << "\n";
    scrivi_free(scrivi_history_open(ROOT));   // prunes it, writing a purge marked inconsistent
    const auto w = walkAll(ROOT);
    const auto bogus = std::find_if(w.begin(), w.end(), [](const Walked& e) { return e.id == "evt_bogus"; });
    REQUIRE(bogus != w.end());
    CHECK(bogus->archived);
    CHECK(bogus->reason == "inconsistent");
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[SP-292] an open never reads the archive", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);
    scrivi_free(scrivi_history_close(ROOT));
    scrivi_free(scrivi_history_open(ROOT));
    const std::string tree = treeOf(ROOT);
    scrivi_free(scrivi_history_close(ROOT));
    // An archive the open would choke on, or be changed by, if it read it.
    std::ofstream(stdfs::path(ROOT_.path) / "history" / "archive" / "arch-000001.jsonl", std::ios::trunc)
        << R"({"rec":"floor","seq":1,"sceneID":"scene_a","text":"WRONG"})" << "\n" << "not json\n";
    scrivi_free(scrivi_history_open(ROOT));
    CHECK(treeOf(ROOT) == tree);
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[SP-292] the walk refuses an event it does not hold", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    CHECK(okResult(scrivi_history_walk(ROOT, "{}")).arraySize("events") == 0);
    CHECK_FALSE(envelope(scrivi_history_walk(ROOT, R"({"afterEventID":"evt_nope"})")).getBool("ok"));
    CHECK_FALSE(envelope(scrivi_history_text_at(ROOT, "evt_nope", "")).getBool("ok"));
    scrivi_free(scrivi_history_close(ROOT));
}

TEST_CASE("[SP-292] a scene's first floor is archived once, not in every archive file", "[HistoryCApi][SP-292]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);   // capacity 50: the first archive folds scene_a and scene_b
    scrivi_free(scrivi_history_close(ROOT));
    // A second segment's worth of evictions: past the cap, scene_c's events and the rest of scene_a/scene_b fold.
    scrivi_free(scrivi_history_open(ROOT));
    const auto walkedBefore = walkAll(ROOT).size();
    std::string t = "Fresh.";
    scrivi_free(scrivi_history_seed_scene(ROOT, "scene_c", t.c_str()));
    for (int i = 0; i < 2500; ++i) {
        const auto before = static_cast<int64_t>(t.size());
        t += "y";
        scrivi_free(scrivi_history_record_event(ROOT, "scene_c", t.c_str(), recordParams("typing", before, before + 1).c_str()));
    }
    scrivi_free(scrivi_history_close(ROOT));
    REQUIRE(archiveFilesOf(ROOT_.path) == std::vector<std::string>{"arch-000001.jsonl", "arch-000002.jsonl"});
    const auto dir = stdfs::path(ROOT_.path) / "history" / "archive";
    const std::string first = fileText(dir / "arch-000001.jsonl"), second = fileText(dir / "arch-000002.jsonl");
    auto floorsOf = [](const std::string& text, const std::string& scene) {
        int n = 0;
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            const auto d = parseJson(line);
            if (d.ok() && d.value().getString("rec") == "floor" && d.value().getString("sceneID") == scene) ++n;
        }
        return n;
    };
    CHECK(floorsOf(first, "scene_a") == 1);
    CHECK(floorsOf(first, "scene_b") == 1);
    CHECK(floorsOf(second, "scene_a") == 0);   // the second file folds them again, and does not repeat them
    CHECK(floorsOf(second, "scene_b") == 0);
    CHECK(floorsOf(second, "scene_c") == 1);   // its first, folded only in the second
    const auto w = walkAll(ROOT);
    requireParentsFirst(w);
    CHECK(w.size() == walkedBefore + 2500);
    // scene_c's events are one chain; the walk's last event may be a branch elsewhere.
    const auto lastC = std::find_if(w.rbegin(), w.rend(), [](const Walked& e) { return e.sceneID == "scene_c"; });
    REQUIRE(lastC != w.rend());
    CHECK(okResult(scrivi_history_text_at(ROOT, lastC->id.c_str(), "scene_c")).getSubDoc("texts").getString("scene_c") == t);
    // The first words are still the first words, across both files.
    const auto [a, b] = longHistoryTexts(1);
    CHECK(okResult(scrivi_history_text_at(ROOT, w[0].id.c_str(), "")).getSubDoc("texts").getString("scene_b") == b);
}

TEST_CASE("[SP-293] get_settings reports the archive's size: 0 without one, grown by an archive, recounted at open", "[HistoryCApi][SP-293]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    scrivi_free(scrivi_history_open(ROOT));
    CHECK(okResult(scrivi_history_get_settings(ROOT)).getInt64("archiveBytes") == 0);
    scrivi_free(scrivi_history_close(ROOT));
    buildLongHistory(ROOT);
    scrivi_free(scrivi_history_close(ROOT));   // compacts: the archive is written
    std::int64_t onDisk = 0;
    for (const auto& f : archiveFilesOf(ROOT_.path))
        onDisk += static_cast<std::int64_t>(stdfs::file_size(stdfs::path(ROOT_.path) / "history" / "archive" / f));
    REQUIRE(onDisk > 0);
    scrivi_free(scrivi_history_open(ROOT));
    CHECK(okResult(scrivi_history_get_settings(ROOT)).getInt64("archiveBytes") == onDisk);
    scrivi_free(scrivi_history_close(ROOT));
}

// ── [I-0424] (SP-295): a barrier that is a compacted segment's ROOT keeps the text it set ────────────────────────────────
// A barrier is stored as a change against the text before it (T-0644). Reopened as a compacted segment's root, the load's
// walk never expanded it (it starts below the root), so the node held no text: the next compaction and the archive wrote
// it without one, and the whole history replayed the scene as if the barrier had never set it.
TEST_CASE("[I-0424] a barrier that was a compacted root is archived with the text it set", "[HistoryCApi][I-0424][SP-295]") {
    HistoryRoot ROOT_; const char* ROOT = ROOT_.c();
    buildLongHistory(ROOT);   // capacity 50; a barrier near the end set scene_b to "Rewritten."
    scrivi_free(scrivi_history_close(ROOT));
    scrivi_free(scrivi_history_open(ROOT));

    auto rootNode = [&] {
        const auto t = okResult(scrivi_history_get_tree(ROOT, R"({"maxNodes":100000})"));
        const std::string id = t.getString("rootID");
        for (std::size_t i = 0; i < t.arraySize("nodes"); ++i) {
            auto n = t.arrayItem("nodes", i);
            if (n.getString("eventID") == id) return std::pair{id, n.getString("barrierKind")};
        }
        return std::pair{id, std::string{}};
    };
    int n = 0;
    auto type = [&] {
        const std::string t = "Z" + std::to_string(n++);
        okResult(scrivi_history_record_event(ROOT, "scene_a", t.c_str(), recordParams("typing", 0, 1).c_str()));
    };
    // Typing evicts the old end until the barrier is the root.
    while (rootNode().second != "structural") { type(); REQUIRE(n < 200); }
    const std::string barrierID = rootNode().first;

    // Undo / redo pairs write records that add no event: past 2,000 of them the close compacts, with the barrier as the
    // segment's root.
    for (int i = 0; i < 1100; ++i) {
        scrivi_free(scrivi_history_undo(ROOT));
        scrivi_free(scrivi_history_redo(ROOT));
    }
    REQUIRE(rootNode().first == barrierID);
    scrivi_free(scrivi_history_close(ROOT));
    REQUIRE(segmentsOf(ROOT_.path).size() == 2);

    // Reopened as the root, then evicted: the archive gets it.
    scrivi_free(scrivi_history_open(ROOT));
    REQUIRE(rootNode().first == barrierID);
    for (int i = 0; i < 60; ++i) type();
    REQUIRE(rootNode().first != barrierID);
    for (int i = 0; i < 1100; ++i) {   // and the close compacts again, which writes the archive
        scrivi_free(scrivi_history_undo(ROOT));
        scrivi_free(scrivi_history_redo(ROOT));
    }
    scrivi_free(scrivi_history_close(ROOT));

    const auto at = okResult(scrivi_history_text_at(ROOT, barrierID.c_str(), "scene_b"));
    CHECK(at.getSubDoc("texts").getString("scene_b") == "Rewritten.");
}
