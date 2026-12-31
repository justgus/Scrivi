#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * scrivi.h — plain C public API for ScriviCore.
 *
 * All functions return a heap-allocated UTF-8 JSON string containing either:
 *   {"ok":true,  "result":{...}}
 *   {"ok":false, "error":{"code":N,"message":"..."}}
 *
 * The caller owns the returned pointer and MUST pass it to scrivi_free()
 * when done. Passing NULL to scrivi_free() is safe (no-op).
 *
 * All input const char* parameters must be valid UTF-8 C strings.
 * Passing NULL for any input is safe — it is treated as an empty string.
 *
 * THREADS (SP-173, Scrivi_Core_Concurrency_Design_v0_1.md). Any function may be called from any thread. Every function that
 * takes a project root runs under that project's EXCLUSIVE lock, so no call sees another part-way through, and its envelope
 * (ok or not) also carries:
 *   "revision"   -- the project's change counter in this process: a call that may change the project bumps it, a read
 *                   does not. A result read in the background is current only if the revision has not moved since.
 *   "lockWaitMs" -- present only when the call waited 1 ms or more for the project's lock.
 */

void        scrivi_free(const char* json);

const char* scrivi_ensure_local_identity(
    const char* displayName,
    const char* appSupportRoot);

const char* scrivi_create_project(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* title,
    const char* slug,
    const char* identityID,
    const char* personaID,
    const char* displayName);

const char* scrivi_open_project(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* identityID);

/* Releases the in-memory state a project accumulated while open -- today the
 * ProjectIndex (EP-039 AC1-AC3), which is built lazily on first use.
 *
 * WARNING: an app that opens projects and never calls this LEAKS ONE INDEX PER
 * PROJECT OPENED, for the life of the process. Call it when a project window
 * closes, alongside scrivi_history_close.
 *
 * Closing a project that was never opened -- or was already closed -- is a
 * NO-OP, not an error: `{"ok":true,"result":{"closed":false}}`. This mirrors
 * scrivi_history_close, so a caller can close unconditionally on a teardown
 * path without first asking whether there is anything to close.
 *
 * This does NOT write to the project. Everything it drops is derived and
 * rebuildable from disk (EP-027: the filesystem is authoritative). */
const char* scrivi_close_project(const char* projectRootPath);

/* ---- Project archive (EP-054 S1 — SP-205) ---------------------------------
 *
 * A `.inkwynarchive` is a zip of ONE project and, optionally, the worlds it binds. It is never a project: export
 * writes it, import unpacks it, and the host then opens the unpacked project the ordinary way.
 *
 * scrivi_export_archive: waits for the project's queued writes, then writes `archivePath` (the host chooses it,
 * normally "<project name>.inkwynarchive", and has already asked about overwriting). Left out: `.lock` files,
 * `.cache/`, `indexes/`, OS noise, editor temporaries (package spec §17). Kept: everything else, including
 * `history/` and `.git/`. includeWorlds != 0 carries each bound world that is available; one that is not is listed
 * in skippedWorlds with its status, and the export goes on. A failed export leaves no file at `archivePath`.
 * result: {archivePath, files, worlds?:[{worldID, folder}], skippedWorlds?:[{worldID, reason}]}
 *
 * scrivi_import_archive: unpacks into `destFolderPath`, the folder the writer chose. The project KEEPS ITS ID.
 * optionsJSON (may be empty): {projectFolderName?, replaceProject?, worldFolderNames?: {worldID: name}}
 *   A folder name already in destFolderPath extracts NOTHING and returns {imported:false, conflict:{kind:"project"|
 *   "world", folderName, worldID?}}. The host asks the writer and calls again: Rename → projectFolderName (or
 *   worldFolderNames[worldID]; ".inkwyn" / ".inkwynworld" is added if missing); Replace → replaceProject:true, which
 *   deletes the old project only after the archive has unpacked and checked, and is refused (error.detail
 *   "projectOpen") while that project is open in this process. A world has no Replace.
 *   A world already here — the same world ID where the binding last saw it, or in destFolderPath — is bound to,
 *   not unpacked (unpacked:false).
 *   Rejected with nothing written (error.detail): "notAnArchive", "unsafeEntry" (a path that would leave the
 *   folder), "badFolderName", "notAProject" (Replace aimed at a folder that is not a project).
 * result: {imported:true, projectRoot, projectID, worlds?:[{worldID, packagePath, unpacked}]}
 * WARNING: "worlds" / "skippedWorlds" are OMITTED when empty. */
const char* scrivi_export_archive(const char* projectRootPath, const char* archivePath, int includeWorlds);
const char* scrivi_import_archive(const char* archivePath, const char* destFolderPath, const char* optionsJSON);

/* EP-054 S3 (SP-207) — the manuscript as Markdown or HTML. Waits for the project's queued writes, then reads the scenes.
 * optionsJSON: {format: "markdown"|"html"|"docx"|"epub", destPath? (docx, epub), defaultTypeface? (docx, epub, print), language? (epub), scope?: "manuscript"|"chapter", chapterID? (scope "chapter"),
 *               document?: "page"|"body"|"print" (html only: a whole page, the body alone for pasting, or the print page)}
 * HTML is what the writer SEES: every paragraph its own <p>, a single newline <br />, italic/bold <em>/<strong>, headings
 * <h1>-<h3>, lists <ul>/<ol>; every other character escaped. Chapter titles (<h2> / "#") follow showChapterTitles in
 * project-settings.json; scene breaks are <hr /> / "* * *"; the title page only for the whole manuscript as a file.
 * S4 (SP-208): format "docx" WRITES a Word document to destPath (required; through a temporary file beside it, renamed into
 *   place) in the project's typeface, size and indent rule (project-settings.json; defaultTypeface? when it names none):
 *   named styles, each chapter on a new page, "* * *" scene breaks, real lists, the same bytes for the same manuscript.
 * AC9 (SP-212): the project's named, active authors — "by A, B and C" under the title and subtitle (.docx: an Author style),
 *   and "A; B" in HTML <meta name="author"> and .docx dc:creator (one-chapter files too); unnamed authors never; none, none.
 * S5 (SP-213): format "epub" WRITES an EPUB 3 of the whole manuscript (scope "manuscript" only) to destPath (required), as
 *   docx: a title page with the byline, a contents nav, a file per chapter, the writer's size and indent rule; language?
 *   (BCP 47, the host's preferred language; "und" when absent); dc:identifier urn:uuid:<projectID>; dcterms:modified the
 *   export time, so two exports differ only there.
 * S5b (SP-214): document "print" is the page a platform paginates into a PDF: the writer's typography as CSS both WebKit
 *   and QTextDocument read (font sizes pt, lengths and line heights px, classes, no combinators; the book indent as class "indent"), the title page (whole
 *   manuscript), then each chapter starting a new page (class "chapter": page-break-before), scene breaks <hr />.
 * result: {text, chapterCount, sceneCount}; print adds typeface (the face to embed); docx, epub: {path, chapterCount, sceneCount} */
const char* scrivi_export_manuscript(const char* projectRootPath, const char* optionsJSON);

/* EP-054 S6a (SP-218) — a manuscript written elsewhere, from Markdown, plain text or (S6b, SP-219) a Word .docx. The format:
 * optionsJSON {format: "markdown"|"text"|"docx"}, else a zip is .docx whatever its name, else .txt / .text are text, anything
 * else Markdown. A .docx is read as Markdown: Title / Heading 1 open a chapter (exactly S4's title page — Title, an optional
 * Subtitle, then Author or `by …` — is the title), Heading 2–6 stay as `##`–`######` (styles by NAME through basedOn, else
 * the outline level), a Scene Break paragraph, a `* * *` / `***` line or a page break with no heading after it opens a scene,
 * italic / bold → `*` / `**`, lists kept, a line break → `\n`, tracked changes accepted; its text stays literal. Markdown: `#` opens a chapter, `##`–`######`
 * stay in the text, a thematic break paragraph (`* * *`, `***`, `---`, `___`) opens a scene, text before the first `#` is an
 * untitled first chapter; exactly the export's title page (`# Title`, an optional subtitle, `by …`, then a `#`) is the title.
 * Text: literal (every mark escaped, as typing stores it), paragraphs at blank lines, scenes at a line of only `* * *`, `***`
 * or `#`, one chapter. UTF-8 (BOM stripped), UTF-16 with a BOM, else Windows-1252; a single newline stays a line break.
 * Empty scenes are left out, except a chapter's only one. Refused (error.detail): "notText", "tooLarge" (over 64 MB, or a .docx part
 * past 256 MB), "legacyDoc" (a Word 97–2003 .doc: the message says to save it as .docx).
 * Without optionsJSON.newProject it READS ONLY: result {range?, title?, subtitle?, encoding, report?, chapterCount, sceneCount}
 *   — `range` (scrivi.range.v1, placeholder IDs) is for the host's structured paste at the caret (scrivi_range_paste), so it
 *   is one undo step; when the file opens with a chapter heading its first entry is empty, so the paste opens that chapter.
 * With newProject {projectRootPath, appSupportRoot, identityID, personaID, displayName} it CREATES that project — titled
 *   from the title page or the file's name, the subtitle in project-settings.json, the first chapter the project's own —
 *   and returns {projectRoot, projectID, title, …} instead of the range; the host then opens it. Refused ("exists") when
 *   projectRootPath is already there: nothing is written over.
 * report: [{kind, count, example}] — what is kept only as text or was consumed: encodingGuessed, hardWrapped, byline, link,
 *   image, code, blockQuote, html, table; from a .docx also picture, docxTable (its text kept), footnote, endnote, comment, textBox,
 *   equation, headerFooter, formatting (underline, strikethrough, colour, a font or size not the document's own, alignment).
 * S7 (SP-220): a Scrivener project — sourcePath a `.scriv` FOLDER, or a `.zip` backup holding one (format "scrivener" is
 *   then implied). Scrivener 3 (`Files/Data/<UUID>/`) and Mac 2 / Windows 1 (`Files/Docs/<ID>`); anything else refused
 *   "notScrivener". The Draft only. Only a FOLDER is a chapter (its title the chapter's); every text document is a scene, its
 *   title the scene's, in binder order in its nearest folder's chapter; documents straight in the Draft make an untitled
 *   chapter per run; an empty folder an empty chapter; a paragraph of only `* * *`, `***` or `#` opens a scene. Each RTF
 *   is read as the .docx's text is (italic / bold kept, literal). Empty scenes are KEPT (each is a titled document). A range
 *   entry may carry `sceneMeta`, a seed: the scene's outline (Scrivener's synopsis), tags (keywords) and status (First Draft
 *   → draft, Revised Draft → revised, Final Draft / Done → final), which scrivi_range_paste gives the new scene (and the new
 *   project's scenes). A file past 64 MB is "tooLarge". The report adds: outsideDraft (Research, Trash, …), notCompiled
 *   (imported), parts (folders above a chapter), label, status (one Scrivi has no place for), documentNotes, snapshots,
 *   customMetadata, documentLink, media, notRtf; and picture, docxTable, footnote, comment, link, formatting as a .docx.
 *   WARNING: "range" / "report" are OMITTED when empty.
 * T-0784 (SP-315): an ePub (found by its bytes; up to 512 MB; format "epub"). A chapter is an entry of the book's table of
 *   contents (EPUB 3 nav, else NCX; a nested entry inside its parent's file is a section), else one spine file. The cover, title,
 *   contents and copyright pages the book marks as such are left out. result adds authors?:[names]; a new project gets them and
 *   the cover as its artwork (mode "cover"). Refused: "protected" (copy protection), "notEpub", "notText". The report adds
 *   bookPages (example names them) and unreadablePart; and picture, docxTable, footnote, link, formatting, equation as a .docx.
 * SP-273 Q10: optionsJSON.links (the Arcade's readable text only) keeps a .docx's hyperlinks as `[words](target)` and its
 *   bookmarks as `<a id="name"></a>`; a link to a bookmark in a heading points at that heading's GitHub-style slug. */
const char* scrivi_import_manuscript(const char* sourcePath, const char* optionsJSON);

/* Every scene whose story time is EXPLICITLY SET, in manuscript order.
 *
 * SPARSE: scenes sitting on the derived default chain are OMITTED -- their
 * offsets follow from FR-022m and cost nothing to leave out. "Set" means
 * offsetSource != "default", or durationSource != "default", or a non-empty
 * bandID.
 *
 * WARNING: AN EMPTY RESULT IS THE COMMON CASE, NOT AN ERROR. On a project where
 * nobody has pinned a scene in time, this returns zero records -- and the
 * envelope OMITS the "storyTimes" key entirely, because an empty array is not
 * serialised. Callers MUST decide success from the envelope's "ok" field and
 * NEVER from emptiness; "count" is always present for the same reason.
 * Treating empty as failure makes a real timeline draw as blank. */
const char* scrivi_list_story_times(const char* projectRootPath);

const char* scrivi_open_scene(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* sceneID);

/* SP-144 — `scrivi_open_scene` for a BULK VIEWPORT LOAD.
 *
 * Identical to scrivi_open_scene in every respect EXCEPT that it does NOT record
 * the scene as the project's "last writing surface".
 *
 * ⚠️ WHY IT EXISTS. Both platforms call open_scene ONCE PER SCENE to assemble the
 * continuous editor. Each such call read-modify-WROTE `workspace-state.json`, so
 * opening a 61-scene project performed 61 atomic writes to record a value only
 * the last of which survives. MEASURED through this ABI (61 scenes, Linux,
 * strace): the workspace file accounted for 62 opens + 61 `.tmp` opens + 61
 * renames of a 1,662-syscall load, while every manuscript sidecar was opened
 * just 3 times. On a network volume each write is a temp+write+rename
 * round-trip, which is why a SMALL project still loaded slowly.
 *
 * ⚠️ A SEPARATE ENDPOINT RATHER THAN A NEW PARAMETER: changing open_scene's
 * signature would break every existing caller on both platforms at once.
 *
 * ⛔ IT SUPPRESSES ONLY THE WRITE. The restore is unaffected — the result still
 * carries `restored` (selection + scroll) exactly as open_scene does, so a bulk
 * load can still place the writer's cursor. Use scrivi_open_scene for a scene the
 * writer NAVIGATED TO; that call is what records where they are. */
const char* scrivi_open_scene_for_bulk_load(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* sceneID);

/* SP-226 (T-0657) -- the Navigator chapters the writer has opened, on THIS device (app support's workspace-state.json,
 * beside the last writing surface). chapterIDsJSON: a JSON array, e.g. ["chapter_a","chapter_b"]; it REPLACES the stored
 * set ([] clears it). scrivi_open_project returns the set as "expandedChapterIDs" -- OMITTED when empty. The chapter the
 * writer is in is the platform's to keep open; it is stored only if she opened it herself.
 * Result: {"count"}. */
const char* scrivi_set_expanded_chapters(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* chapterIDsJSON);

/* SP-173 / I-0285 (fix 3) -- the TEXT of many scenes in one call, read in PARALLEL inside the core (the cost of reading a
 * manuscript over a network share is per-file latency; the project lock serialises the platforms' own calls).
 * sceneIDsJson: a JSON array of scene IDs, e.g. ["scene_a","scene_b"]. Read-only.
 * Result: {"scenes":[{"sceneID","markdown"}...], "failed":[{"sceneID","code","message"}...], "count", "failedCount"}, in the
 * order asked. WARNING: "scenes" / "failed" are OMITTED when empty; "count" and "failedCount" are always present.
 * A platform loading a manuscript asks in CHUNKS (e.g. 64) so its progress bar moves between calls. */
const char* scrivi_read_scene_texts(const char* projectRootPath, const char* sceneIDsJson);

const char* scrivi_save_scene(
    const char* projectID,
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* sceneID,
    const char* sceneMetadataPath,
    const char* sceneContentPath,
    const char* markdown,
    long long   selectionAnchor,
    long long   selectionFocus,
    double      scroll,
    const char* identityID,
    const char* personaID,
    const char* displayName);

const char* scrivi_scan_for_external_changes(
    const char* projectRootPath,
    const char* appSupportRoot,
    int         includeGitStatus);

const char* scrivi_apply_repair(
    const char* issueID,
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* actionKind,
    const char* targetPath,
    const char* identityID,
    const char* personaID,
    const char* displayName);

const char* scrivi_enable_git_snapshots(
    const char* projectRootPath,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* initialSnapshotLabel);

const char* scrivi_create_snapshot(
    const char* projectRootPath,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* label,
    const char* note);

/* ---------------------------------------------------------------------------
 * Object CRUD (EP-031)
 *
 * `worldID` (SP-098 T-0405, I-0113) names the world a WORLD-SCOPED object lives
 * in. Pass "" (or NULL) for a project-scoped kind.
 *
 * ⚠️ WHICH KINDS ARE WHICH IS NOT WRITTEN HERE, DELIBERATELY (SP-116 T-0430,
 * I-0141). Ask scrivi_list_object_kinds — it derives the answer from
 * kAllStorableKinds + objectKindIsWorldScoped() and cannot go stale.
 *
 * This comment previously enumerated four kinds as world-scoped. SP-103 moved
 * six more to world scope on 2026-08-14 and the sentence rotted where it stood:
 * nobody edited it, the model changed underneath it, and a reader who trusted it
 * would pass "" for a character and get `worldRequired`. That is the failure
 * mode CLAUDE.md names — "a list rots without being edited" — so the list is
 * gone rather than corrected. A corrected list would rot again.
 *
 * ⚠️ Widened in SP-098: SP-097 added `worldID` to the requests and routed
 * storage through the world package, but these entry points were never widened,
 * so world-scoped objects were unreachable through the ABI entirely. The
 * facade-level tests passed throughout — they bypass this layer. Any test for a
 * boundary change belongs HERE, against scrivi_*, not against the C++ facade.
 *
 * `scrivi_save_object` takes no `worldID`: the object JSON it carries already
 * holds one.
 * ------------------------------------------------------------------------- */

const char* scrivi_create_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* displayName,
    const char* slug,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName,
    const char* worldID);

const char* scrivi_open_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectID,
    const char* worldID);

const char* scrivi_save_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectJson,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName);

const char* scrivi_delete_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectID,
    const char* worldID);

/* ---------------------------------------------------------------------------
 * Relationship graph (EP-031 SP-096) — scrivi.relationships.v1
 *
 * ONE canonical edge per relationship; the inverse direction is a read-time
 * label projection, never a second record. Creating the same relationship from
 * either endpoint is rejected as a duplicate (error.detail == "duplicateEdge").
 *
 * Endpoints are BARE IDs — no kind parameter. Kind is resolved through
 * objects/index.json, which is what makes item→artifact promotion cost zero
 * edge rewrites. Endpoints may be objects OR scenes.
 * ------------------------------------------------------------------------- */

const char* scrivi_create_edge(
    const char* projectRootPath,
    const char* fromID,
    const char* toID,
    const char* relationTypeCode,
    const char* note);

const char* scrivi_delete_edge(
    const char* projectRootPath,
    const char* edgeID);

/* SP-273 (T-0459): the edge's note — a citation's locator ("p. 12", "ch. 3") — changed; its ID kept → {edgeID, from, to,
 * relationType, note}. Refused toward an unavailable world, as delete. On open, a source's `attributes["page"]` is copied into
 * the note of each of its `cites` edges that has none, then removed from the source (once). */
const char* scrivi_update_edge(
    const char* projectRootPath,
    const char* edgeID,
    const char* note);

/* Every edge touching endpointID in either direction, each carrying the label
 * that reads correctly from that endpoint. An edge whose far endpoint lives in
 * an unavailable world still lists, flagged `otherPending` with its cached
 * `otherDisplayName` and `otherWorldStatus`. */
const char* scrivi_list_edges_for(
    const char* projectRootPath,
    const char* endpointID);

/* ---------------------------------------------------------------------------
 * Pending edges (EP-031 SP-098 T-0380) — World Data Separation v0.1 §4.6
 *
 * ⚠️ PENDING IS NOT DANGLING. An endpoint that fails to resolve because its
 * WORLD is unavailable is *pending*: held, never pruned, never modified. An
 * endpoint that fails to resolve while its world IS present is genuinely
 * dangling and is repaired away. Conflating the two destroys a writer's
 * relationships silently — the one failure in this Epic that is unrecoverable.
 *
 * Consequently the graph is FROZEN toward an unavailable world in both
 * directions: scrivi_create_edge and scrivi_delete_edge refuse explicitly with
 * error.detail == "worldPending:<status>", never a silent drop.
 *
 * This endpoint REPORTS; it repairs nothing. Each row carries the cached
 * displayName from the binding (§6.3) rather than a bare ID, so a writer being
 * asked whether to clear references is never deciding blind.
 * ------------------------------------------------------------------------- */

const char* scrivi_list_pending_edges(const char* projectRootPath);

/* T-0647 (SP-200) — how large and how connected a project is, for the Inspector's Properties tab. Read-only; every
 * number comes from what the core already holds or one index file per world — no scene, object or history file is
 * opened for it.
 * result: { sceneCount, chapterCount,                       (chapters that hold scenes)
 *           links: { total, world },                       (relationships; `world`: with an end in a bound world)
 *           history: { open, steps, bytes },               (steps and bytes only when the history is open; bytes =
 *                                                            the active log segment, what the next open reads)
 *           worlds: [ { worldID, displayName, status, path?, fromCache, total,
 *                       kinds: [ { kind, count } ] } ] }   (kinds in the core's kind order, non-zero only; `fromCache`:
 *                                                            the world is away, the counts are the binding's cache;
 *                                                            `path`: the world package, only while it is available) */
const char* scrivi_get_project_metrics(const char* projectRootPath);

/* [SP-293] T-0663 — the package's file facts, for the Properties tab: call ONCE per open, off the main thread, and keep it.
 * result: { path, folderName, createdAt?   (project.json's, not the folder's date),
 *           complete,                     (false: the walk passed 10 s and gave up — show size and modified as Unknown)
 *           sizeBytes?, lastModified? }   (only when complete: the whole package, hidden files and .git included; the
 *                                          newest file's mtime, ISO 8601 UTC — "before this session" when read at open)
 * Holds NO project lock while it walks. */
const char* scrivi_get_project_file_info(const char* projectRootPath);

/* ---------------------------------------------------------------------------
 * Object discovery (EP-031 SP-098 T-0378) — Worldbuilding Object Model v0.2 §5.5
 *
 * Both are pure reads over structures already resident — the object index and
 * the in-memory edge map — so they are O(n) with no extra I/O.
 *
 * `kindOrNull` filters scrivi_list_objects by kind ("" / NULL = every kind).
 * World objects appear when their world is available; when it is not, they are
 * simply absent from the listing rather than reported as deleted.
 *
 * ORPHAN = present in the index, absent from every endpoint in the edge map.
 * Orphans are DELIBERATELY RETAINED, never cleaned up: an object with no
 * relationships is a legitimate creative state — a character sketched before
 * they have a scene. Pruning the EDGE while keeping the now-unrelated OBJECT is
 * the correct behaviour; this endpoint exists to make that state findable, not
 * to offer a way to sweep it away.
 * ------------------------------------------------------------------------- */

const char* scrivi_list_objects(const char* projectRootPath, const char* kindOrNull);
const char* scrivi_list_orphaned_objects(const char* projectRootPath);

/* ---------------------------------------------------------------------------
 * Promotion / demotion (EP-031 SP-098 T-0379) — Object Model v0.2 §3.1
 *
 *   item → artifact  moves objects/items/<slug>.json into the world's artifacts/
 *                    and sets worldID (pass it in `worldIDOrNull`)
 *   artifact → item  the exact inverse through this same endpoint; worldID is
 *                    cleared and `worldIDOrNull` is ignored
 *
 * ⚠️ `objectID` IS PRESERVED AND ZERO EDGES ARE REWRITTEN. This is the safety
 * proof for storing bare `{id}` edge endpoints (§5.2): an endpoint that recorded
 * `{kind:"item", id:…}` would be stale on every edge the instant the object was
 * promoted. Here relationships.jsonl is not even opened.
 * ------------------------------------------------------------------------- */

const char* scrivi_promote_object(const char* projectRootPath,
                                  const char* objectID,
                                  const char* targetKind,
                                  const char* worldIDOrNull);

/* ---------------------------------------------------------------------------
 * Worlds (EP-031 SP-097) — scrivi.world.v1 / scrivi.world-binding.v1
 *
 * A world is a SEPARATE `.inkwynworld` package referenced by the project; only
 * binding.json is project-local. `worldID` is the identity — every stored path
 * is a hint, verified against world.json before it is trusted.
 *
 * An unreachable world is a STATUS, never an error: `status` is one of
 * "available" | "missing" | "offline" | "unmounted" | "unavailable".
 * "missing" is reported only when positively established; otherwise the honest
 * fallback is "unavailable" (a wrong "missing" invites destructive remedies).
 * ------------------------------------------------------------------------- */

const char* scrivi_create_world(const char* projectRootPath,
                                const char* packagePath,
                                const char* displayName,
                                const char* epochLabel);

/* Binds an existing package. Read-only toward the world — takes no lock. */
const char* scrivi_add_world(const char* projectRootPath,
                             const char* packagePath);

/* Both emit `packagePath` AND `lastKnownPackagePath`, and ⚠️ THEY MEAN
 * DIFFERENT THINGS (T-0419, I-0137):
 *
 *   packagePath           — a VERIFIED path. Non-empty ONLY when status ==
 *                           "available". Callers may trust it exists and holds
 *                           this world.
 *   lastKnownPackagePath  — where resolution LOOKED, whatever the outcome. It
 *                           may not exist, may be unreadable, or may hold a
 *                           DIFFERENT world (the identity-mismatch case).
 *                           ⚠️ NEVER treat it as proof of anything.
 *
 * Why the second exists: a host distinguishing "the volume is unmounted" from
 * "the world is merely offline" needs a path in exactly the case `packagePath`
 * is empty by design. Reusing one field for both would have widened a trusted
 * guarantee — the mistake I-0115 was written about. */
const char* scrivi_list_worlds(const char* projectRootPath);
const char* scrivi_get_world_status(const char* projectRootPath, const char* worldID);
const char* scrivi_get_world_binding(const char* projectRootPath, const char* worldID);

/* Re-points a moved world. VERIFIES worldID before accepting the new path. */
const char* scrivi_relink_world(const char* projectRootPath,
                                const char* worldID,
                                const char* newPackagePath);

/* Removes only THIS project's reference; the world package is never touched. */
const char* scrivi_remove_world_reference(const char* projectRootPath,
                                          const char* worldID);

/* Epoch chain (Doc 1 §7.0). Layer 2→3: world epoch → project timeline. */
const char* scrivi_set_world_epoch_offset(const char* projectRootPath,
                                          const char* worldID,
                                          long long epochOffsetMs);

/* Layer 1→2: a historical timeline's offset against its WORLD's epoch. */
const char* scrivi_set_timeline_epoch_offset(const char* projectRootPath,
                                             const char* worldID,
                                             const char* timelineID,
                                             long long epochOffsetMs);

/* Resolves timeline→world→project; add an event's own offsetMs to the result. */
const char* scrivi_resolve_timeline_project_times(const char* projectRootPath,
                                                  const char* worldID,
                                                  const char* timelineID);

/* Object kinds and their scope (SP-116 T-0429, D5).
 *
 * Returns { kinds: [ { kind, subdir, isWorldScoped, bibliographyOnly, home } ], count }.
 * `home` (SP-267 Q1): "any" | "bibliography" | "arcade" — a kind whose home is not "any" lives only in that World, is
 * written only by its own endpoints, and is never offered by an app's ordinary kind lists. `bibliographyOnly` (SP-260) is
 * `home == "bibliography"`, kept for its callers.
 *
 * ⚠️ THIS EXISTS SO NO CALLER EVER RESTATES THE KIND PARTITION AGAIN. Before it,
 * nothing in the ABI exposed a kind's scope, so Swift restated it as
 * `kind != "source"` — correct only by accident, and the eighth occurrence of a
 * defect class that once blocked object creation in the app entirely.
 *
 * Derived core-side from kAllStorableKinds + objectKindIsWorldScoped(). Takes no
 * project: a kind's scope is a property of the MODEL, not of any one project.
 *
 * `world` is absent — it is a container created by scrivi_create_world, not a
 * storable object kind.
 */
const char* scrivi_list_object_kinds(void);

/* RelationType vocabulary — scrivi.relation-types.v1 */
const char* scrivi_list_relation_types(const char* projectRootPath);

const char* scrivi_upsert_relation_type(
    const char* projectRootPath,
    const char* relationTypeJson);

/* Assets (EP-005; world scope added SP-116 T-0426, D6)
 *
 * `worldID` names the world whose package the asset lives in, so a world-scoped
 * object's image TRAVELS WITH THE WORLD between projects. Pass "" (or NULL) for
 * the project's own assets — that is the pre-D6 behaviour and remains the
 * default, so existing callers and existing on-disk assets are unaffected.
 *
 * ⚠️ Which kinds are world-scoped is NOT restated here. Ask
 * scrivi_list_object_kinds (T-0429) — a comment enumerating kinds is exactly
 * what rotted in I-0141.
 *
 * A world write takes the package lock and fails with detail "worldLocked" when
 * another writer holds it; an unavailable world fails with
 * "worldUnavailable:<status>", byte-identical to the object endpoints.
 *
 * `projectID` identifies the lock holder; pass "" if unknown.
 *
 * scrivi_list_assets emits `assets` as a real JSON ARRAY of objects, each with
 * assetID / filename / category / title / assetPath (T-0427, T-0428).
 * ⚠️ It was a JSON-encoded STRING built without escaping until SP-116.
 */
const char* scrivi_import_asset(
    const char* projectRootPath,
    const char* sourcePath,
    const char* category,
    const char* title,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName,
    const char* worldID,
    const char* projectID);

const char* scrivi_list_assets(
    const char* projectRootPath,
    const char* category,
    const char* worldID);

const char* scrivi_remove_asset(
    const char* projectRootPath,
    const char* assetID,
    const char* worldID,
    const char* projectID);

const char* scrivi_add_comment(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID,
    const char* body,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName);

const char* scrivi_list_comments(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID);

const char* scrivi_resolve_comment(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID,
    const char* commentID,
    const char* identityID,
    const char* personaID,
    const char* resolverDisplayName);

const char* scrivi_list_inbox(
    const char* projectRootPath);

const char* scrivi_import_from_inbox(
    const char* projectRootPath,
    const char* filename,
    const char* action,
    const char* category,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName);

/* Creates a scene. `afterSceneID` inserts immediately AFTER the given scene ("" / NULL =
 * append to the end of the chapter). `beforeSceneID` inserts immediately BEFORE the given
 * scene and takes precedence when set ("" / NULL = not a before-insert) — this is the
 * Cmd-Enter-at-scene-start case, including a chapter's first scene. */
const char* scrivi_create_scene(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* chapterID,
    const char* afterSceneID,
    const char* beforeSceneID,
    const char* identityID,
    const char* personaID,
    const char* displayName);

/* Creates a chapter. `afterChapterID` positions the new chapter immediately AFTER the
 * given chapter (its folder is born in place with a between-neighbours order key, so no
 * reorder/rename is needed — EP-027 P6). Pass "" or NULL to append at the manuscript end. */
const char* scrivi_create_chapter(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* afterChapterID);

const char* scrivi_delete_scene(
    const char* projectRootPath,
    const char* sceneID);

const char* scrivi_delete_chapter(
    const char* projectRootPath,
    const char* chapterID);

const char* scrivi_reorder_scene(
    const char* projectRootPath,
    const char* sceneID,
    const char* sourceChapterID,
    const char* targetChapterID,
    const char* afterSceneID);

const char* scrivi_reorder_chapter(
    const char* projectRootPath,
    const char* chapterID,
    const char* afterChapterID);

const char* scrivi_rename_scene(
    const char* projectRootPath,
    const char* metadataPath,
    const char* newTitle);

const char* scrivi_rename_chapter(
    const char* projectRootPath,
    const char* metadataPath,
    const char* newTitle);

/* ---- Merge — ⛔ RETIRED [SP-191] (Q3e) ----------------------------------- */
/* scrivi_merge_scene and scrivi_merge_chapter are gone: a scene merge is scrivi_range_cut of the zero-length range across
 * the break, a chapter merge scrivi_range_relabel (below, with the range operations). */

/* ---- Timeline (EP-016 SP-039) ------------------------------------------ */

const char* scrivi_get_timeline(const char* projectRootPath);
const char* scrivi_set_timeline_epoch_label(const char* projectRootPath, const char* label);

const char* scrivi_set_scene_story_time(const char* projectRootPath, const char* sceneID,
                                         int64_t offsetMs, const char* source,
                                         int64_t gapMs,
                                         int64_t durationMs, const char* durationSource);
const char* scrivi_get_scene_story_time(const char* projectRootPath, const char* sceneID);
const char* scrivi_clear_scene_story_time(const char* projectRootPath, const char* sceneID);

/* Scene writing-tool card content (EP-030 SP-091) — tags / outline / todo.
   Setters replace their field wholesale; the card UI always sends the complete list.
   `tagsJson` is a JSON string array: ["battle","ada-pov"]
   `todoJson` is a JSON array of objects: [{"text":"…","done":false}] */
const char* scrivi_set_scene_tags(const char* projectRootPath, const char* sceneID,
                                   const char* tagsJson);
const char* scrivi_set_scene_outline(const char* projectRootPath, const char* sceneID,
                                      const char* outline);
const char* scrivi_set_scene_todo(const char* projectRootPath, const char* sceneID,
                                   const char* todoJson);
/* Returns all three in one envelope so a card stack costs one call, not three. */
const char* scrivi_get_scene_notes(const char* projectRootPath, const char* sceneID);

/* Inspector layout — `inspector-layout.json` at the project root (EP-041 SP-141,
   T-0507). Closes the [I-0197] Class B bypass: before these, BOTH the Swift and Qt
   apps read and wrote this file themselves, and they had already drifted apart
   ([I-0215] — Linux preserved unknown keys, Apple dropped them).

   ⚠️ THE DOCUMENT IS OPAQUE TO THE CORE (ruled 2026-09-18). The core owns
   atomicity, durability and repair; the APP owns meaning. The core does not
   validate the document's interior and does not know what a card kind or a tab is.
   Unknown keys therefore survive BY CONSTRUCTION — the core never interprets them.
   ⚠️ ACCEPTED COST, recorded so it is not later rediscovered as a defect: the core
   CANNOT validate what it stores here. A malformed layout is the app's to detect.

   ⚠️ ABSENCE SEMANTICS (ruled 2026-09-21) — "core reports, app decides".
   The GET always SUCCEEDS and reports what it found:
     {"ok":true,"result":{"status":"ok","document":{...}}}
     {"ok":true,"result":{"status":"absent"}}
     {"ok":true,"result":{"status":"unreadable","message":"..."}}
   A missing layout is NORMAL, not an error — every project created before this
   file existed has none — so it must not be reported as one. `absent` and
   `unreadable` stay DISTINCT so the app can warn about a recoverable corrupt file
   while silently defaulting for an absent one.
   ⛔ The core NEVER invents defaults (it cannot: it does not know what a tab is)
   and NEVER overwrites a corrupt file on read — the writer's layout may be
   recoverable by hand, and clobbering it on open would destroy that chance. */
const char* scrivi_get_inspector_layout(const char* projectRootPath);

/* Replaces the whole document. `documentJson` must be a JSON OBJECT; anything else
   is rejected as invalidArgument rather than written, since a non-object would make
   the file unreadable to every future GET.
   ⚠️ Writing over an `unreadable` file SUCCEEDS — that is the writer's explicit act,
   as distinct from the read path, which leaves damage alone. */
const char* scrivi_put_inspector_layout(const char* projectRootPath,
                                         const char* documentJson);

/* EP-047 AC1 (SP-167) — settings that TRAVEL with the project ([I-0278]), in
   `project-settings.json` at the package root. The SAME contract as the inspector layout:
   an opaque JSON object whose keys the apps define; GET result {status: "absent"|"unreadable"|"ok"
   [, message][, document]}; PUT replaces the whole document (read, merge your keys, write — so
   another platform's keys survive) and rejects a non-object. */
const char* scrivi_get_project_settings(const char* projectRootPath);
const char* scrivi_put_project_settings(const char* projectRootPath, const char* documentJson);

/* EP-058 S1 (SP-209) — AUTHORSHIP. Design: docs/Scrivi_Authorship_Design_v0_2.md.
   An author is a persona in the package (`identities/{project|world}-personas.json`), in byline order; "writing as" is the
   member's `defaultPersonaID` (`identities/{project|world}-members.json`). Each call takes a project OR a world root.

   get_authors:    {authors:[{personaID, displayName, unnamed}], writingAs?:{…}, authorPrompt} — WARNING: `authors` is
                   OMITTED when empty. `unnamed`: credited only to "Scrivi" or this identity's recorded name (the name
                   scrivi_ensure_local_identity returned) — never show it or export it as a name.
                   authorPrompt: "none" | "nameAuthor" (every author unnamed, or none: ask who wrote it and RENAME that
                   author, keeping its personaID) | "chooseAuthor" (this identity writes as no active author: ask "Which of
                   these authors are you?"). scrivi_open_project returns the same three fields.
                   `projectRootPath` (may be empty) is for a WORLD: a world with no author files is given the project's
                   writing-as author for `identityID` (a write).
   set_authors:    {"authors":[{"personaID"?, "displayName"}, …]} replaces the ordered list. With a personaID: that author,
                   renamed (the ID is kept); without: a new author. An author left out is RETIRED, never deleted. Refused:
                   no authors, an empty name, an unknown or repeated personaID.
   set_writing_as: this identity writes as `personaID` (an active author) — joins it as a member if new.
   get_pen_names / put_pen_names: the writer's menu, `<appSupportRoot>/pen-names.json`, {penNames:[…], default} —
                   `penNames` OMITTED when empty; PUT replaces it; refused: an empty or repeated name, or a default not
                   in the list. SP-260 (Q5): GET also returns `entries:[{id, name}]` (same order; OMITTED when empty) — a
                   stable ID per pen name; a file without IDs gains them on first read; PUT keeps the ID of every name it
                   keeps unchanged (a changed name is a new pen name — use rename).
   rename_pen_name: renames one pen name, keeping its ID (and the default, if it was the default) → {saved}. Refused:
                   an unknown ID, an empty name, or another pen name's name. */
const char* scrivi_get_authors(const char* projectRootOrWorldPath, const char* identityID, const char* projectRootPath);
const char* scrivi_set_authors(const char* projectRootOrWorldPath, const char* authorsJson);
const char* scrivi_set_writing_as(const char* projectRootOrWorldPath, const char* identityID, const char* personaID);
const char* scrivi_get_pen_names(const char* appSupportRoot);
const char* scrivi_put_pen_names(const char* appSupportRoot, const char* penNamesJson);
const char* scrivi_rename_pen_name(const char* appSupportRoot, const char* penNameID, const char* newName);

/* EP-047 AC2 (SP-167) — renames the project: writes `project.json`'s `title` in place (every
   other field kept). An empty or whitespace-only title is rejected. result: {title} */
const char* scrivi_set_project_title(const char* projectRootPath, const char* title);

/* EP-061 S1 (SP-245) — THE KEEP's core. Design: docs/Inkwyn_Revision_0.4/ (§3), docs/Sprints/Sprint-SP-245.md (Q1–Q9).

   keep_get / keep_apply: this device's Keep, `<appSupportRoot>/keep.json` (scrivi.keep.v1) — {keep:{shelfSide,
                   works:[{id, projectID, lastPath, x, y, scale, z, shelvedAt?}], shelf:[projectID…] (front first), trunk:[…]}} — shelvedAt (ISO 8601 UTC)
                   only while shelved (SP-249). WARNING: `works` and
                   `shelf` are OMITTED when empty. Positions are logical Keep units (a 1600 × 1000 reference surface).
                   apply takes ONE op and returns {keep, inverse}: applying `inverse` undoes it exactly (the app's undo
                   stack holds inverses; one gesture = one op). Ops: admit {projectID, lastPath, x, y, scale?, z?,
                   shelfIndex?} · remove {projectID} · setPath {projectID, lastPath} · move {projectID, x, y} · scale
                   {projectID, scale (0.25–4)} · restack {projectID, z} · shelve {projectID, index? (default 0, the front), shelvedAt? (default now)}
                   · unshelve {projectID} · reorderShelf {projectID, index} · setShelfSide {side: left|right} · batch
                   {ops:[…]} (all or nothing). A refused op changes nothing.
                   SP-314: TWO LISTS. `works` is the Keep's (surface and Shelf), ONE version of a work at most; `trunk` is the works
                   set aside, any number of versions of the same work: [{id, projectID, lastPath, x, y, scale, z, setAsideAt}] (OMITTED
                   when empty, as the others). `id` names the version for as long as it is held, in either list: "<projectID>~…".
                   A file from before, with set-aside works marked in `works`, is read so.
                   setAside {projectID, setAsideAt? (default now)} moves it from the first to the second, off the Shelf; nothing in the
                   project changes · resume {id (or projectID: the one set aside last), x?, y?} moves it back; REFUSED while another version
                   is in the Keep — a batch of setAside then resume changes their places. remove and setPath take `id` for a version in
                   the Trunk. Inverses also carry shelfIndex?, shelvedAt?, at? (the place in its list), and admit takes setAsideAt?, id?.
   get_project_summary: a project WITHOUT opening it — {projectID, title, authors:[{personaID, displayName, unnamed}],
                   wordCount, wordCountSource ("cache" | "scan"), sceneCount, chapterCount, createdAt, modifiedAt, form,
                   bar, barIsDefault, suggestion ("novella" | "novel" | "")}. WARNING: `authors` is OMITTED when empty;
                   never show an `unnamed` author as a name. Reads a fixed number of files when the project's summary cache
                   (`.scrivi-cache/summary.json`, kept by the open project) is current; otherwise reads every scene
                   sidecar once ("scan") and writes nothing.
   set_project_literary: {form? (shortStory | novella | novel), bar? (whole words; null or 0: the form's default),
                   dismissSuggestion?: true} → {form, bar, barIsDefault, dismissedFor}. In project.json `literary`; a
                   project without it is a novel. Changing the form brings back a dismissed suggestion.
   folio_construction: {projectID, form, words, bar} → the Folio's cells — {grid:{width, height, nascentHeight},
                   volumeCount, retiredCount, primary, growing?} — retiredCount complete volumes and the growing one stand
                   BEHIND the primary, in the work's own form, at most 6 in all (SP-247 Q13); `growing` is always the LAST
                   volume, and `elided` is true when more than 6 would stand behind (Q15: show the middle as an ellipsis); a volume {index, complete, envelopeHeight, filledCells,
                   usableCells, notches:[{centre, depth}], rows (omitted when complete: every usable cell filled)}; a row is
                   '#' filled, '.' empty, ' ' cut by a notch. Deterministic: the same input, the same cells, everywhere.
   keep_organize: {surface?:{width, height}, order (none | title | lastModified | created | extent), descending?, group
                   (none | form | penName), spacing (compact | balanced | spacious), works:[{projectID, width, height,
                   title?, lastModified?, created?, extent?, form?, penName?}]} → {positions:[{projectID, x, y}] (top-left),
                   overlapped}: the works STREWN across the surface (SP-246), apart whenever they fit, overlapping least when they
                   cannot. Apply the result as ONE batch of moves (one undo).
   keep_make_room (SP-246 Q11): {surface?, works:[{projectID, x, y, width, height}], incoming:{projectID, width, height}}
                   → {position:{x, y}, moves:[{projectID, x, y}]}: the newcomer goes at the centre; each work it overlaps is
                   jostled away from it, never more than a quarter of its size (overlap may remain). WARNING: `moves` is
                   OMITTED when nothing moves. Apply admit + the moves as ONE batch.
   keep_rummage (EP-066 SP-255 Q1): {surface?, dragged:{projectID, x, y, width, height}, works:[{projectID, x, y, width,
                   height}]} → {moves:[{projectID, x, y}]}: each work the dragged one overlaps is pushed straight away from its
                   centre by a quarter of its own shorter side (dead centre: right), X and Y, NEVER Z (SP-248 Q5), keeping a
                   quarter of that side on the surface. The app detects the shake; the drag's writes carry the moves (one
                   undo). WARNING: `moves` is OMITTED when nothing is overlapped. Pure. */
const char* scrivi_keep_get(const char* appSupportRoot);
const char* scrivi_keep_apply(const char* appSupportRoot, const char* opJson);
const char* scrivi_get_project_summary(const char* projectRootPath);
/* SP-273 (Q4 amended): a project's scenes in manuscript order WITHOUT opening it → {scenes:[{sceneID, title, chapterTitle}]} —
   what the Arcade's Link to… offers from a project that is not open. Read-only. */
const char* scrivi_list_scenes(const char* projectRootPath);
/* EP-063 S1 (SP-260): the Bibliography World — one `<appSupportRoot>/Bibliography.inkwynworld`, found or created by these
   calls alone (no project, no binding). An edition is a told story, preserved: `editions/<editionID>.json` (kind `edition`,
   scrivi.object.edition.v1 — the generic object fields, so world object views read it, plus its own) and `editions/<editionID>/`
   (text.md, artwork.png). Never changed after; written only here (the object endpoints refuse kind `edition`).
   bibliography_tell: preserves the project (open or closed; each read waits for its queued writes) as a NEW edition → {edition}.
                     Its text is the Markdown export (title page and byline included); its authors the project's named, active
                     authors [{displayName, penNameID?}] — penNameID when the name is a pen name (exact, trimmed); unnamed authors
                     never. No gate. A failure at any step leaves no edition.
                     SP-261: a named author the pen-name menu lacks is added to it (I-0392). T-0777: when the work's latest
                     edition is the same telling (text, artwork, title, subtitle, authors' names, typography) no edition is
                     made → {unchanged:true, edition: that latest}.
   bibliography_list_editions → {worldPath, worldID, editions:[edition…]} oldest first. WARNING: `editions` OMITTED when empty.
   bibliography_get_edition → {edition, text}.
   bibliography_find_duplicate_editions → {duplicates:[{editionID, sameAs}]}: each edition the same telling as the one told
                     before it of its work; `sameAs` the earliest it repeats. WARNING: `duplicates` OMITTED when none.
   bibliography_collapse_duplicate_editions({"editionIDs":[…]}) → {collapsed:true, removed?:[editionID…]}: DELETES each
                     asked edition that is a duplicate NOW (anything else asked is kept); the earliest telling always stays.
   edition: {editionID, workID (the source projectID), displayName (the title), subtitle, authors?, toldAt, source:{projectID,
             projectTitleAtTell}, editionNumber (T-0776: its place among its work's editions, 1 = the first — counted
             when listed or told, never stored; absent from get_edition), visible, textFormat ("markdown"), wordCount, textPath, artwork? ("artwork.png"), artworkPath?
             (absolute), worldID, typography? (SP-261: the project's CHOSEN typeface, textSize, paragraphIndent, indentEm —
             only the keys project-settings.json held; absent = the reader's defaults), literary? (SP-262 Q7: {form, bar} — the work's
             at the Tell; absent on editions told before; not part of a telling's sameness), …the generic object fields}. */
const char* scrivi_bibliography_tell(const char* appSupportRoot, const char* projectRootPath);
const char* scrivi_bibliography_list_editions(const char* appSupportRoot);
const char* scrivi_bibliography_get_edition(const char* appSupportRoot, const char* editionID);
const char* scrivi_bibliography_find_duplicate_editions(const char* appSupportRoot);
const char* scrivi_bibliography_collapse_duplicate_editions(const char* appSupportRoot, const char* editionIDsJson);

/* EP-063 S3b (SP-263): works finished elsewhere, working copies, and the exports. ADDITIVE (Revision 0.4 R1).
   bibliography_admit(sourcePath, {title?, subtitle?, authors?:[names], form?, preview?, force?}) — Add a Completed Work….
       The original is copied unaltered (a `.scriv` folder whole) into the edition folder as `original.<ext>`. Markdown, text,
       .docx and Scrivener (a `.scriv` folder or its .zip) are read by scrivi_import_manuscript into a SCRATCH project (removed
       in every outcome) given the title, subtitle and authors asked; its Markdown export is `text.md` — the text a Tell stores.
       An EPUB is read too (T-0784), unless protected or without text. A PDF, and such an EPUB, is kept, not read (textFormat "none", no wordCount, no text.md; past 512 MB refused "tooLarge"). The
       import's refusals pass through ("tooLarge", "legacyDoc", "notText", "notScrivener"). Named authors join the pen-name
       menu, as a Tell's. form: given, else guessed from the words (under 17,500 a short story, under 50,000 a novella, else —
       and for a PDF / EPUB — a novel); literary {form, bar = the form's default}. workID "admission_…"; source {admittedFrom
       (the file's name), format (markdown|text|docx|scrivener|pdf|epub|image — I-0395: PNG, JPEG, GIF, kept, never read), original, originalSHA256, report?}.
       → {edition} (editionNumber 1). preview: nothing written → {title, subtitle, format, form, wordCount? (readable),
       report?, alreadyAdmitted?}. An original whose bytes an admitted edition already holds (a folder: every file's) → the
       same preview shape with alreadyAdmitted: editionID, nothing written — unless force.
   bibliography_make_working_copy(editionID, {projectRootPath, identityID, personaID}) — Make a Working Copy: the ORIGINAL
       imported as a new project there (refused "exists" when the folder is), titled, subtitled and credited as the edition
       (the first author the writer's persona, renamed); the work is linked to it in `works.json` → {projectRoot, projectID,
       report?}. Refused "notReadable" for a PDF / EPUB or a told edition.
   works.json {schema:"scrivi.works.v1", links:{workID: projectID}}: a Tell of a linked project joins that work (numbered on,
       "unchanged" as T-0777). list_editions adds workProjectID: the work's link, else the project it was told from.
       edition adds originalPath (absolute) when it has an original; get_edition's text is "" for an edition kept, not read.
   bibliography_export_edition(editionID, options) — Export Work…: options as scrivi_export_manuscript's, made from the
       edition's frozen text.md in a scratch project with its title, subtitle, credited names and typography → that result.
       {original:true, destPath}: the admitted original copied there → {path}. Refused "notReadable": a kept PDF / EPUB.
   bibliography_export(options) — Export Bibliography…: options as scrivi_export_manuscript's, plus penNameID? (absent: every
       pen name). A document titled "Bibliography", by the pen name: a chapter per work, oldest first (by its first edition) —
       the latest edition's title, subtitle, form and words, "With" its other authors, then each "2nd Edition — told 3
       December 2026". Every pen name: a chapter per pen name (the default first, then Uncredited when any is) over `##` works,
       "By" every author. → scrivi_export_manuscript's result. */
const char* scrivi_bibliography_admit(const char* appSupportRoot, const char* sourcePath, const char* optionsJSON);
const char* scrivi_bibliography_make_working_copy(const char* appSupportRoot, const char* editionID, const char* optionsJSON);
const char* scrivi_bibliography_export_edition(const char* appSupportRoot, const char* editionID, const char* optionsJSON);
const char* scrivi_bibliography_export(const char* appSupportRoot, const char* optionsJSON);
/* EP-064 S1 (SP-267, T-0797–T-0799): the Arcade — the works a writer collects, in `<appSupport>/Arcade.inkwynworld` (made on
   first use; no project). A collected work (Q5): {collectedID, title, subtitle?, contributors?:[{name, role: author | editor |
   translator | illustrator | other}], publisher?, published?, editionStatement?, identifiers?:[{scheme: isbn | doi | uri |
   other, value}], language?, subjects?:[…], sourceURL?, acquiredAt?, notes?, addedAt, format (markdown | text | docx |
   scrivener | pdf | epub | image), bytes, wordCount? (readable only), pixelWidth? / pixelHeight? (an image), protected, textFormat (markdown | none), cover:{kind: image, path,
   width, height} | {kind: generated, seed}, source:{admittedFrom, original, originalSHA256, report?}, originalPath, textPath?,
   coverPath?}. A field not known is absent, never guessed.
   arcade_admit(sourcePath, options {preview?, force?, title?, sourceURL?, acquiredAt?, pdf?:{title?, author?, subject?,
       keywords?, pages?, encrypted?} (a PDF's, read by the platform), coverPath? (a PDF's first page, rendered by the platform)})
       → {work}; the original kept unaltered, a readable one's text made. Metadata: an EPUB's OPF, a .docx's core.xml, a PDF's
       `pdf`; the title else the file's name. I-0395: a PNG, JPEG or GIF is an `image` work, kept as it is and its own cover (one
       that cannot be read: "notImage"). Cover: an EPUB's own, else coverPath, else generated (a random seed). Protected: an
       EPUB with rights.xml or non-font encryption, a PDF `encrypted`. preview, or an original already collected (by SHA-256)
       without force → {title…, format, bytes, wordCount?, protected, hasCover, report?, alreadyCollected?}, nothing written.
   arcade_list → {works:[…]} oldest first. arcade_get(id) → {work}.
   arcade_update(id, patch {any metadata field}) → {work}; "", [] or null clears a field (not title). History: "update".
   arcade_set_cover(id, {imagePath} | {generated:true} | {seed}) → {work}; a replaced image is kept. History: "setCover".
   arcade_remove(id) → {inverse:{op: restore, collectedID}}: out of every Collection, its files to `removed/<id>/`.
   arcade_restore(id) → {work}: its files back, and each membership in its place (a Collection since deleted, skipped).
   arcade_collections → {collections:[{collectionID, name, description, members:[collectedID…], createdBy, createdAt}]}.
   arcade_collection_apply(op) → arcade_collections' result plus `inverse` (and `collectionID` for a create). Ops: create {name,
       description?, members?, createdBy?}; rename {collection, name}; describe {collection, description}; add {collection, work,
       index?}; removeMember {collection, work}; reorder {collection, work, index}; move {from, to, work, index?}; copy {to, work,
       index?}; delete {collection} (its works stay collected); restore {state}; batch {ops:[…]} (all or nothing). A refused op
       writes nothing. Each Collection changed gets a History line.
   arcade_history(objectID) → {entries:[{at, op, changes:{field:{before?, after?}}}]} oldest first. See arcade/. */
const char* scrivi_arcade_admit(const char* appSupportRoot, const char* sourcePath, const char* optionsJSON);
const char* scrivi_arcade_list(const char* appSupportRoot);
const char* scrivi_arcade_get(const char* appSupportRoot, const char* collectedID);
const char* scrivi_arcade_update(const char* appSupportRoot, const char* collectedID, const char* patchJSON);
const char* scrivi_arcade_set_cover(const char* appSupportRoot, const char* collectedID, const char* coverJSON);
const char* scrivi_arcade_remove(const char* appSupportRoot, const char* collectedID);
const char* scrivi_arcade_restore(const char* appSupportRoot, const char* collectedID);
const char* scrivi_arcade_collections(const char* appSupportRoot);
const char* scrivi_arcade_collection_apply(const char* appSupportRoot, const char* opJSON);
const char* scrivi_arcade_history(const char* appSupportRoot, const char* objectID);
/* EP-064 S2 (SP-268, T-0801): the Arcade's arrangement — `<appSupport>/arcade.json` (scrivi.arcade.v1), on this device only: the
   order of the arches and the spacing. An arch is a Collection (each has one) or a work standing alone (`collected_…`; a work in
   no Collection always has one). A new or unplaced one goes to the front; a gone one is forgotten.
   arcade_arrangement → {spacing, featured:{collectionID: workID} (SP-269: each carousel's front; absent = the first member),
       arches:[{collectionID, name, description, members, createdBy, createdAt} | {collectedID}]}.
   arcade_arrange(op) → arcade_arrangement's result plus `inverse` (and `collectionID` when a Collection was made). Ops: place
       {arch, index}; standAlone {work, index?} (moves it if it already stands alone); unstand {work} (refused if it would be in
       no arch); organize {key: manual | title | author | added | size, ascending} (a Collection: its name for title, else its
       first member's); setSpacing {spacing: compact | balanced | spacious}; restore {arches, spacing?, featured?}; setFeatured
       {collection, work (a member)}; collection
       {collectionOp (any arcade_collection_apply op), index? (where a Collection it makes goes)}; batch {ops} (all or nothing).
       A work a Collection op leaves in no arch gets its own where that Collection's stood; a featured work it takes out gives the
       front to the member that took its place (the next, else the previous). The inverse undoes the Collection
       changes and the arches together. A damaged or later arcade.json is an error, never overwritten.
   arcade_find(query) → {matches:[{arch, work}]} in arch order: every word in a work's title, subtitle, contributors or its
       Collection's name, case and accents folded; an empty Collection matched by name has work "". */
const char* scrivi_arcade_arrangement(const char* appSupportRoot);
const char* scrivi_arcade_arrange(const char* appSupportRoot, const char* opJSON);
const char* scrivi_arcade_find(const char* appSupportRoot, const char* query);
/* EP-064 S4 (SP-270, T-0813/T-0814): Export Collection… and Import Collection… — a `.inkwyncollection`, a zip (ZIP64) whose first
   entry is collection.json {schema: "scrivi.collection-package.v1", exportedAt, history, documents, collection:{collectionID, name,
   description, members, createdAt}, works:[{collectedID, hasDocument, notIncluded?: protected | missing}]}, then
   collected/<id>.json, collected/<id>/<cover>, and as chosen collected/<id>/<original> + text.md and history/<id>.jsonl.
   Never in it (Q6): reading state, marks, the arrangement, createdBy.
   arcade_export_collection(collectionID, destPath, {history?, documents?}) → {path, works, documents (included), bytes,
       notIncluded:[{collectedID, title, reason: protected | missing}]}. Q5: a protected work's document is never included.
       Refused "notFound". A failure leaves no file at destPath. The zip is written outside the Arcade's lock.
   arcade_import_collection(packagePath, {preview?, copies?, createdBy?}) — Q7–Q11, Q13. preview → {name, description, exportedAt,
       history, documents, works:[{title, format, hasDocument, notIncluded?, alreadyCollected?}]}, nothing written. Else every
       object gets a new ID and `provenance` {package, exportedAt, importedAt, originalID}; a work whose originalSHA256 is already
       here is joined, not copied (unless copies), its metadata untouched, and filled in when it is missing its document and the
       package has it; a work without its document is `document: "missing"` (no originalPath / textPath, textFormat none).
       History: the package's lines, their IDs rewritten, then "import". → arcade_arrangement's result plus {collectionID,
       added:[id], joined:[id], missing:[id], inverse (an arcade_arrange op deleting the Collection: its works stay)}.
       Refused, nothing written: "notACollection", "laterSchema", "unsafeEntry".
   arcade_associate(collectedID, sourcePath, {force?, pdf?}) — Associate a File… (Q12), only for a missing work (else "notMissing").
       A file whose SHA-256 is not the work's originalSHA256 → {mismatch: true}, nothing written, unless force. Else the file is
       kept as the original (text and wordCount made when readable), format, bytes, protected and the digest set → {work}.
       History: "associate". */
const char* scrivi_arcade_export_collection(const char* appSupportRoot, const char* collectionID, const char* destPath,
                                            const char* optionsJSON);
const char* scrivi_arcade_import_collection(const char* appSupportRoot, const char* packagePath, const char* optionsJSON);
const char* scrivi_arcade_associate(const char* appSupportRoot, const char* collectedID, const char* sourcePath,
                                    const char* optionsJSON);
/* EP-064 S5 (SP-271, T-0816): the Reader. Every work from list / get / … gains `reading: {status (unread | reading | read),
   position? (a locator: {page} PDF, {offset} readable, {href, progression} EPUB), fraction? (0…1, the whole work),
   lastOpenedAt?}` once it has been opened or marked; absent = never. Kept in the World's `reading/<id>.json`, never in a
   Collection package, no History; it leaves and returns with its work (remove / restore). Organize… gains key "accessed".
   arcade_open(collectedID) → {kind: pdf | readable | epub | external, path (the original; for readable, text.md), reading,
       epub?: {root (the book unpacked in the World's .scrivi-cache), layout: reflowable | fixed, spine:[{href, bytes}]}};
       stamps lastOpenedAt. Refused (detail): protected, missing, notFound; an EPUB that cannot be read or unpacked
       `unreadable` (`unsafeEntry` for a path that would leave the cache), with nothing left in the cache.
   arcade_set_reading(collectedID, {position?, fraction?, status?}) → {reading}. A position on an unread work makes it
       `reading`; status unread clears position and fraction. Refused: notFound. */
const char* scrivi_arcade_open(const char* appSupportRoot, const char* collectedID);
const char* scrivi_arcade_set_reading(const char* appSupportRoot, const char* collectedID, const char* optionsJSON);
/* SP-291 (I-0423): a note's text, for the Reader's popup. epubRoot is arcade_open's epub.root; href a document's path inside it
   (as in the spine); id the element the link names. → {text}: that element, or the paragraph (aside, list item…) holding it,
   as plain text, blocks separated by a blank line, at most about 4000 bytes. Refused (detail): unsafePath (href leaves the
   root), notFound (no such file or element, or not well-formed XHTML), backLink (text comes before the element in its
   paragraph: a note's number leading back into the text). The Reader follows the link when refused. */
const char* scrivi_arcade_epub_note(const char* epubRoot, const char* href, const char* id);
/* EP-064 S6 (SP-272, T-0820): marks — a bookmark, highlight, annotation, quotation or citation at an exact place in one collected
   work, kept in the Arcade World (`marks/<id>.json`) with its History; never in a Collection package; moved with its work by
   remove / restore. A mark: {markID, collectedID, kind: bookmark | highlight | annotation | quotation | citation, locator (EPUB
   {href, cfi} · PDF {page, quads} · readable {offset, length}), fraction 0…1 of the whole work, excerpt? (≤ 1,000 characters),
   note?, label?, createdAt, modifiedAt}.
   arcade_marks(collectedID) → {marks:[…]} by fraction, then createdAt. Refused detail "notFound".
   arcade_mark_apply(op) → {mark?, inverse}:
     create {collectedID, kind, locator, fraction, excerpt?, note?, label?} · update {markID, kind?, note?, label?} ("" clears)
     · delete {markID} · restore {state} (undoes a delete). Each writes the mark's History (arcade_history(markID)); a refused
     op writes nothing — detail "notFound", "invalidKind" or "missingLocator".
   cluster_positions({items:[{id, at (integer)}], min, max, slices}) → {clusters:[{slice, anchor, members:[id]}]}: the timeline's
     ruled clustering (Scrivi_Timeline_Clustering_Design_v0_1.md §3.1a) — `slices` equal integer slices of [min, max], the last
     catching the end; an empty slice yields no cluster; `anchor` is the slice's centre; members in the order given. No state. */
const char* scrivi_arcade_marks(const char* appSupportRoot, const char* collectedID);
const char* scrivi_arcade_mark_apply(const char* appSupportRoot, const char* opJSON);
const char* scrivi_cluster_positions(const char* itemsJSON);
/* EP-064 S6b (SP-273, T-0824): a mark linked into a project's relationship graph.
   arcade_link(projectRoot, op): create {markID, fromID (a scene or object of the project), relationTypeCode, note?} binds the
     Arcade World to the project when it is not bound (never re-binds), then creates the edge fromID → markID (`cites`: markID → fromID, as a source cites) → {edge, bound};
     a `cites` edge from a scene is refused, detail "citesScene". delete {edgeID} → {edgeID, deleted}. Each writes the mark's
     History ("link" / "unlink"). Refused "notFound", and the graph's own ("duplicateEdge", "worldPending:*").
   arcade_mark_links(markID, {projects:[projectRoot…]}) → {links:[list_edges_for's edge + projectPath, projectID, projectTitle],
     unreadable?:[projectRoot…]}: read-only; a project the Arcade World was never bound to is skipped.
   arcade_mark(markID) → {mark, work:{collectedID, title}}: one mark, as a project shows the far end of its link. "notFound".
   arcade_quotation(markID) → {text, markdown}: “excerpt” — Author, Title, label. Refused "notFound", "noExcerpt" (a bookmark). */
const char* scrivi_arcade_link(const char* projectRootPath, const char* appSupportRoot, const char* opJSON);
const char* scrivi_arcade_mark_links(const char* appSupportRoot, const char* markID, const char* projectPathsJSON);
const char* scrivi_arcade_mark(const char* appSupportRoot, const char* markID);
const char* scrivi_arcade_quotation(const char* appSupportRoot, const char* markID);
/* EP-063 S4 (SP-264, T-0785): the Hall's arrangement — `<appSupport>/hall.json` (scrivi.hall.v1), on this device only: each
   pen-name tab's order of editions and Groups, its Groups, the spacing, the tab last shown. It never changes an edition.
   hall_get → {shownTab, spacing (compact | balanced | spacious), tabs:[{id (a pen name's ID, or "uncredited"), name,
       items?:[{editionID} | {groupID, name, members:[editionID…], featured? (SP-269: the carousel's front)}]}]} — the tabs in the menu's order (the default first;
       Uncredited last, only while it holds an edition); an edition never arranged at the front, newest Tell first; one gone,
       forgotten; a Group left with one member is that member.
   hall_apply(op) → hall_get's result plus `inverse` (the op that undoes it). Ops: every tab op has "tab"; reorder {item, index};
       group {name, members:[editionID…] ≥2 in the grid, groupID?} (in the first member's place); addToGroup {group, edition,
       index?}; removeFromGroup {edition, index}; renameGroup {group, name}; ungroup {group}; organize {key: told | title | form
       | length, ascending} (a Group by its first member; no form / not counted last); restoreTab {state:{items, groups:[…]}};
       setFeatured {group, edition (a member)}; showTab {tab}; setSpacing {spacing}; batch {ops:[…]} (all or nothing). A refused op writes nothing.
       EP-065 S1 (SP-294 Q2): withdraw {edition} / unwithdraw {edition} — no tab: the edition leaves every tab and Find, and
       hall_get lists it in `withdrawn` (omitted when empty); device-local, the edition never changes. withdraw's inverse
       restores every tab's arrangement exactly; a bare unwithdraw returns it to the front.
   hall_find(tabID, query) → {editionIDs?:[…]}: the tab's editions matching every word (title, subtitle, credited names, form,
       year), case and accents ignored, in grid order. */
const char* scrivi_hall_get(const char* appSupportRoot);
const char* scrivi_hall_apply(const char* appSupportRoot, const char* opJson);
const char* scrivi_hall_find(const char* appSupportRoot, const char* tabID, const char* query);
/* EP-065 S1 (SP-294, T-0900): the Trunk World — `<appSupport>/Trunk.inkwynworld`, found or created on first use, reached by these
   endpoints alone. Its kind `trunkEntry` (home "trunk" in scrivi_list_object_kinds) is never written by the generic object
   endpoints. An entry is a passage SET ASIDE, a COPY sent to the Trunk, or a discovery RETAINED, with where it came from.
   trunk_admit(entryJSON {mode: setAside | copy | retained, projectID, workTitle?, eventID, sceneID, offsetUtf8, length (the span
       at that event, UTF-8 bytes), text (setAside and copy: required; retained: refused — read it from the history), note?})
       → {entry, inverse:{op:"remove", entryID}}. Set Aside of a passage: admit FIRST, then make the edit; remove the entry if
       the edit fails (Q5).
       [SP-298] Q2: a passage across scenes adds scenes:[{sceneID, offsetUtf8, length}…] (two or more, reading order, each scene
       once, the first equal to the entry's own sceneID/offsetUtf8/length) — kept as provenance.scenes; absent for one scene.
       [SP-298] finding 1: chapterTitle?, sceneTitle? (its first scene's, as titled then) — kept in provenance when not empty.
   trunk_list → {entries:[entry…]} oldest first · trunk_get(entryID) → {entry}
   entry = {entryID, mode, provenance:{projectID, workTitle, eventID, sceneID, offsetUtf8, length}, text?, note?, displayName,
       createdAt, modifiedAt, worldID, …} (`text` and `note` OMITTED when absent).
   trunk_remove(entryID) → {inverse:{op:"restore", entryID}} — the entry waits in `removed/` · trunk_restore(entryID) → {entry,
       inverse:{op:"remove", entryID}} · trunk_history(entryID) → {entries:[{at, op: create | remove | restore, changes}]}
   [SP-306] An entry set aside follows its cut's undo and redo, in later sessions too:
   trunk_note_cut(entryID, cutJSON {beforeEventID, cutEventID, projectRoot}) → {} once the cut has landed (setAside only; the
       entry may be out of the Trunk already). Never part of an entry as returned.
   trunk_cuts(projectID, packagePath — compared, never read) → {cuts:[{entryID, beforeEventID, cutEventID, inTrunk}…]}, removed entries included: the
       cuts of the work while its package is where it was when each was made — none for a copy, or once it has moved.
       Move an entry only when a step went cutEventID → beforeEventID (remove) or back (restore): history_undo's `fromNodeID`. */
const char* scrivi_trunk_admit(const char* appSupportRoot, const char* entryJSON);
const char* scrivi_trunk_list(const char* appSupportRoot);
const char* scrivi_trunk_get(const char* appSupportRoot, const char* entryID);
const char* scrivi_trunk_remove(const char* appSupportRoot, const char* entryID);
const char* scrivi_trunk_restore(const char* appSupportRoot, const char* entryID);
const char* scrivi_trunk_note_cut(const char* appSupportRoot, const char* entryID, const char* cutJSON);
const char* scrivi_trunk_cuts(const char* appSupportRoot, const char* projectID, const char* packagePath);
const char* scrivi_trunk_history(const char* appSupportRoot, const char* entryID);
/* EP-065 S2 (SP-295, T-0904): the Trunk's search. queryJSON = {query, matchCase? (false), offset? (0), limit? (50, 1–500)}.
   The grammar (Epic Q6): words, "quoted phrases" (punctuation counts; “curly” quotes delimit too), AND / OR / NOT in capitals
   (NOT > AND > OR; two terms side by side mean AND), parentheses; in a word ? is one character and * any run (\? \* \\
   literal). Case ignored unless matchCase; NFC; any run of white space in a phrase matches any. No morphology, no regex.
   A malformed query is NOT an error envelope: the result carries error {message, offsetUtf8, column (characters)}.
   trunk_parse_query(queryJSON) → {valid, tree?:{kind: word | phrase | and | or | not, text?, wildcard?, offsetUtf8, terms?:[…]},
       error?} — for the field as the writer types.
   trunk_search_work(projectRoot, queryJSON) → {index:{rebuilt, caughtUp}, total, results:[…]} or {index, error}: the work's
       WHOLE history (archive included, every branch), through its index in `.scrivi-cache/trunk-index.bin` (built or caught up
       first; derived, rebuilt when missing). One result per passage — where the matched text was written — newest first:
       {sceneID, inManuscript, sceneTitle?, chapterTitle? (as the manuscript is now), passage:{eventID, change, offsetUtf8,
       writtenAt}, match:{eventID, at, startUtf8, endUtf8, before, text, after} (shown where it first appeared),
       occurrences:{events, firstEventID, firstAt, lastEventID, lastAt, inCurrentText, branches?:[root eventID…]}}. AND and NOT
       hold within one scene at one event. The app searches each work it can open and lists the others as unavailable.
       [SP-296] goneOnly? (false): only passages no longer in the work's current text — before total and paging.
       A closed work searched before, unchanged since, whose words cannot satisfy the query answers at once with
       skipped: true and no results — its history and index are not read.
   trunk_search_entries(appSupportRoot, queryJSON) → {total, results:[{entry, startUtf8, endUtf8}]} or {error}: the Trunk World's
       entries with text (a retained discovery is found in its work).
   trunk_index_status(projectRoot) → {state: built | behind | missing, bytes?, events?, words?, unicode?}. */
const char* scrivi_trunk_parse_query(const char* queryJSON);
const char* scrivi_trunk_search_work(const char* projectRootPath, const char* queryJSON);
const char* scrivi_trunk_search_entries(const char* appSupportRoot, const char* queryJSON);
const char* scrivi_trunk_index_status(const char* projectRootPath);
/* EP-065 S4 (SP-297): Discovery.
   trunk_search_work and trunk_search_entries take scenes?:[sceneID…] — only passages in those scenes (an entry: any of its source
       scenes, [SP-298]), before total and paging (Sprint Q6: World criteria with a query).
   trunk_work_profile(projectRoot) → {objects:[{objectID, kind, displayName, worldID, pending?, scenes:[sceneID…]}], words:
       {word (folded): count}, index:{rebuilt, caughtUp}} — the World objects (world-scoped kinds) tied to the work's scenes by
       an edge, in either direction (object-to-object edges are not followed), and its 1,000 most used words through its whole
       history (from its index, built or caught up first, as a search does).
   trunk_discover(inputJSON) — pure: {objects:[{id, objects?:[World object ID…], words?:{word: count}, text?}], weights?:
       {relational, lexical, chance} (default 50 / 30 / 20), seed, criteria?:[objectID…], related?: id} → {order:[id…]}.
       criteria: only objects tied to every one. related: it first, then those sharing a World object with it, most related
       first. Otherwise a chain from a seeded start, each step to the most related object left: World objects shared by ID
       and words shared, each weighted by rarity and scaled to [0, 1] across the pairs, and a seeded chance. All weights 0:
       the order given. Nothing is read or written. */
const char* scrivi_trunk_work_profile(const char* projectRootPath);
const char* scrivi_trunk_discover(const char* inputJson);
/* EP-065 S5 (SP-299, T-0917): the Palimpsest's reads. Neither opens, changes or selects anything in the work's history.
   trunk_work_at(projectRoot, eventID) → {text, scenes:[{sceneID, chapterID?, startUtf8, lengthUtf8, current}], at}: the whole
       work as it stood at eventID (Q1) — the scenes still in the manuscript in today's order under today's chapter headings
       ("# Title", untitled "# Chapter N"; "* * *" between scenes), each with its text at the event (a scene not yet written
       then is left out); then the scenes the event had that the manuscript no longer has, under "# No longer in the
       manuscript", in the order the history first wrote them (current false, no chapterID). Offsets are UTF-8 bytes of text.
       A work that cannot be read, or an eventID not in its history, is an error (Q2).
   trunk_revisions(projectRoot, optionsJSON {through?: eventID}) → {sessions:[{sessionID, firstEventID, lastEventID, firstAt,
       lastAt}], tip, current, branches:[{tipEventID, lastAt, current?}]}: the writing sessions in order along ONE branch, from
       the first event to its tip — the branch through `through` (else the work's current event), down its primary children
       (else the newest) (Q4); every branch's tip, newest first, the one the current event is on marked (Q5). */
const char* scrivi_trunk_work_at(const char* projectRootPath, const char* eventID);
const char* scrivi_trunk_revisions(const char* projectRootPath, const char* optionsJSON);
/* EP-065 S7 (SP-301, T-0926): where passages taken from a work stand now. Read-only.
   trunk_follow(projectRoot, passagesJSON {passages:[provenance…]}) → {passages:[{state, takenAt? (its own event's time), otherBranch?,
       text?, provenance?, at?}…]}, in the order asked. Each is traced through its scenes' later edits along ITS OWN branch: to the work's current event when that
       is below it, else to its branch's tip (otherBranch) (Q2). state: same · newer (text, its words now; provenance, the event
       that last changed them and their spans there; at, when) · gone (no longer in the work) · unresolved (it cannot be told: a
       split through it, an event not in the history) (Q3, Q5). A work that cannot be read is an error. */
const char* scrivi_trunk_follow(const char* projectRootPath, const char* passagesJSON);
/* EP-065 S6 (SP-300, T-0921): Mosaics — the writer's compositions in the Trunk World, each with its own branching History.
   A Mosaic (`mosaic`) = {mosaicID, name ("" = unnamed), tiles?, links?, order?, eventID (the state it is at), at, undo?, redo? (the
   act each would undo or redo; OMITTED when there is none)}. The arrays are OMITTED when empty.
     tile = {id, kind, x, y (its top-left, whole points)} and, by kind:
       passage — text and provenance (a Trunk entry's; the tile's OWN copy, so nothing outside can empty it), follow? (true: it
       follows its work), seen? (the event of a newer revision kept away) · work — projectID,
       title (the work itself is not copied) · object (SP-301) — objectID, objectKind (a World-scoped kind), displayName (as last
       known), worldID, projectID (a work it is read through): a reference, never in the order · note — text, the writer's own words, the only text that can be edited here.
     link = {id, from, to (tile ids), direction: none | forward | both, name?, note?} · order = [tile id…], apart from x and y.
   mosaic_list → {mosaics?:[{mosaicID, name, createdAt, modifiedAt, tiles (how many)}…]} oldest first.
   mosaic_create(name) · mosaic_get(id) → {mosaic}.
   mosaic_apply(id, opsJSON {ops:[…]}) → {mosaic, made?:[new ids, in order]}: all the ops or none, recorded as ONE act:
     add {tiles:[tile without id…]} · remove {ids:[tiles or links…]} (a tile takes its links and its place in the order with it) ·
     move {tiles:[{id, x, y}…]} · note {id, text} · link {from, to, direction?, name?, note?} · editLink {id, direction?, name?,
     note?, reverse?} · order {ids:[…]} (the whole order; each tile once) · rename {name} ·
     annotate {id, tags?:[…], todo?:[{text, done}…]} ([SP-302] a passage or a note: each list given replaces the tile's; OMITTED when empty) ·
     follow {id, on, seen?} (a passage; off is the default) · adopt {id, text, provenance} (a following passage takes these words).
   mosaic_undo / mosaic_redo(id) → {moved, mosaic}: they still work after a relaunch.
   mosaic_states(id) → {states:[{eventID, at, act (an op's name, or "create"), current?, otherBranch?}…]} newest first, every branch.
   mosaic_go_to(id, eventID) → {mosaic} at that state. Nothing is lost: an act made there starts a branch.
   mosaic_delete(id) → {} (it waits in `removed/`) · mosaic_restore(id) → {mosaic: as mosaic_list}.
   EP-065 S8 (SP-302, T-0930) — mosaic_begin(id, optionsJSON {preview?, sources?:{projectID or a work tile's version: projectRootPath…}, versions?:{projectID: [projectRootPath…]} (SP-314: of a
     work with several, the first whose History holds a passage is its source), newProject?:{projectRootPath,
     title, slug?, form?, identityID, personaID, displayName}}) → {chapterCount, sceneCount, planned, words, works, unread?:[title…], leftOut:{works, notes}} and,
     unless preview, {projectRoot, projectID, links, linkedKinds:[the kinds of object linked], skipped?:[{name, why: work | world | link}…]}. The Mosaic's order as a NEW work: each passage a
     scene (one taken from several scenes keeps them, and its chapter headings open chapters, when it divides exactly), each
     note in the order an empty scene (`planned`) with the note as its outline. A note connected to an ordered tile joins that scene's
     outline; tags and To Dos go with their tile. Any other note is left out and counted. A work in the order (SP-312) is EVERY scene it has
     now, read through `sources` for a preview too, under its own chapters, with its titles, outlines, tags, To Dos and status; what follows
     it opens a new chapter; `works` counts them. One that cannot be read is named in `unread`, counted in leftOut.works and not in the other
     counts, and refuses the begin ("workUnread"). Each scene
     keeps its `origin` {projectID, workTitle, eventID, sceneID, offsetUtf8, length, chapterTitle?, sceneTitle?, takenAt?, mosaicID, mosaicEventID}
     (scene_notes returns it). Its World objects are the source scene's, by the same edges, their Worlds added by reference, and the Worlds of
     the Mosaic's object tiles; what cannot be reached is `skipped`. Its History begins with the barrier "begin". The Mosaic and
     the sources are only read. All or nothing: a failure removes what it made; a projectRootPath already there is refused ("exists");
     nothing in the order to begin from is refused ("nothingOrdered").
     A large work takes a while: call it off the UI thread. It holds nothing the Mosaic, the Keep or an open project waits for.
   mosaic_begin_progress(newProject's projectRootPath) → {fraction? (0…1, never back; OMITTED when none is being begun there), reading?:
     true while the sources and their Histories are still being read}: from any thread, while mosaic_begin runs. */
const char* scrivi_mosaic_list(const char* appSupportRoot);
const char* scrivi_mosaic_create(const char* appSupportRoot, const char* name);
const char* scrivi_mosaic_get(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_apply(const char* appSupportRoot, const char* mosaicID, const char* opsJSON);
const char* scrivi_mosaic_undo(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_redo(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_states(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_go_to(const char* appSupportRoot, const char* mosaicID, const char* eventID);
const char* scrivi_mosaic_delete(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_restore(const char* appSupportRoot, const char* mosaicID);
const char* scrivi_mosaic_begin(const char* appSupportRoot, const char* mosaicID, const char* optionsJSON);
const char* scrivi_mosaic_begin_progress(const char* projectRootPath);
/* SP-277 (T-0841): the Hall's folder — where the editions (the Bibliography World), the pen names and the arrangement are kept,
   so devices pointed at one shared folder share one Hall. Every Bibliography, pen-name and Hall call goes through it.
   hall_folder_get → {folder ("" = this device's app-support folder), asked (the one-time choice was made), available}.
   hall_folder_set {folder: path | ""} → hall_folder_get's result plus editionsToCopy (this device's editions the folder lacks).
       A folder must exist (refused, detail "hallFolderUnavailable"); adopting one merges this device's pen names into its list by
       name (a name there keeps its ID) and gives it this device's arrangement when it has none. Nothing is removed anywhere.
   hall_folder_copy_in → {copied}: this device's editions the folder lacks, copied in; the device's own are left as they are.
   While a chosen folder is not there, every call that needs it is refused with detail "hallFolderUnavailable" and creates nothing;
   get_pen_names answers with this device's last copy, and changing pen names is refused. The tab last shown is per device. */
const char* scrivi_hall_folder_get(const char* appSupportRoot);
const char* scrivi_hall_folder_set(const char* appSupportRoot, const char* optionsJSON);
const char* scrivi_hall_folder_copy_in(const char* appSupportRoot);
/* EP-063 S5a (SP-265, T-0789): Yggdrasil — a pen name's tree (H13, AC-H08) and the season (AC-H09). Pure, no I/O.
   hall_tree {penNameID, detail?: "simple" | "balanced" | "rich"} → {version, penNameID, detail, bounds, limbs:[…], sites:{…}};
   hall_season {date: "YYYY-MM-DD[THH:MM[:SS]]" (local), hemisphere?: "northern" | "southern"} → {position, month, bud, leafOut,
   blossom, turn, fall}. The geometry, and how a site reads the season (normative for every renderer): hall/HallTree.hpp. */
const char* scrivi_hall_tree(const char* inputJson);
const char* scrivi_hall_season(const char* inputJson);
/* EP-064 S7 (SP-274, T-0828, T-0829): the Arcade's sky (A11, A12; AC-A12–A15). Pure, no I/O, no time zone.
   arcade_sky {instant: ISO-8601 with Z or an offset, utcOffsetMinutes?, reference?: {latitude, longitude}, stars?, constellations?}
   → {environment, simplified, twilight, bodies:[{id, kind, altitude, azimuth, angularDiameter, illuminatedFraction,
   brightLimbAngle}], light:{source, altitude, azimuth, intensity, warmth, directional}, stars?:[…], constellations?:[…]};
   refused invalidInstant, invalidReference. Without a reference, an explicitly simplified cycle on the local clock.
   EP-069 S7 (SP-291): with scene {illumination?, shadow?} → also scene {view, lighting, description}, and x, y on what is drawn.
   arcade_sky_places {query} → {places:[{name, zone, countryCode, latitude, longitude}]} (≤ 50). Normative: arcade/ArcadeSky.hpp. */
const char* scrivi_arcade_sky(const char* inputJson);
/* EP-069 S3 (SP-286, T-0868): the Group presenter's geometry — the Arcade's arches and the Hall's open Groups. Pure, no I/O.
   group_geometry {widths:[…], gap, maxWidth, rotation?} → {width, step?, exposed, carouselFromLine, carouselFromCarousel,
   lineXs:[…], radius, front?, offsets?:[…]}. Normative for every presenter: arcade/GroupGeometry.hpp. */
const char* scrivi_group_geometry(const char* inputJson);
const char* scrivi_arcade_sky_places(const char* inputJson);
const char* scrivi_set_project_literary(const char* projectRootPath, const char* literaryJson);
const char* scrivi_folio_construction(const char* inputJson);
/* EP-061 S5a (SP-250, T-0729): the Folio's generated character — resembling Chinese characters / kanji, never copying one.
   artwork_generate {seed (1–64 chars; the app's own random value, never the projectID — K24), avoid?:["#rrggbb", …] (the
   colours of the works on this device's Keep and Shelf), style? ("mixed" | "kanji" | "rune" — a glyph, one of the three at random
   when omitted; "design" — a Generated Design (SP-251): an accent border, then a symmetric sigil)} → {version, seed, layout, strokes:[{kind, path:[x,y,w,…],
   outline:[x,y,…], tone?: "accent"}], colour:{field, ink, accent, l, c, h}}. Strokes are IN STROKE ORDER; unit square, y down; `path` is the brush's
   centre line with its width at each point, `outline` the filled shape. The same (seed, version) gives the same character on
   every platform; the colour is the one farthest (OKLab) from every colour in `avoid`. */
const char* scrivi_artwork_generate(const char* inputJson);
/* EP-061 S5a (SP-250, T-0728): a work's artwork and its History, in the project (`artwork/history.json`, scrivi.artwork.v1, and
   `artwork/<entryID>.png`) so it travels with it.
   artwork_history → {current, entries:[{entryID, committedAt, mode, image (package-relative), restoredFrom?, design}]}, oldest
                     first; both empty when the work has none.
   artwork_commit {mode (glyph | design | cover), design (what artwork_generate returned)} + imagePath (the rendered appearance,
                     copied in) → {current, entry}: a NEW entry, made current. The image is what is drawn from then on (Q10).
   artwork_restore entryID → {current, entry}: a NEW entry copying that one (restoredFrom); nothing is removed (K24).
   Each commit / restore also sets project.json's `artwork` {entryID, image, mode, field, ink, focus? (a cover's)}, which
   scrivi_get_project_summary returns as `artwork` (absent when the work has none). */
/* EP-061 S6a (SP-252, T-0734): the Keep's Ground — flat inscribed circles, rings, arcs, orbits, radial marks (K19).
   keep_ground {membership:[projectID…] — the works PRESENTED on the Keep, never the Shelf; order and repeats ignored,
   complexity?: "simple" | "balanced" (default) | "rich"} → {empty, primitives:[{kind, x, y, r, width, …, drift:{dx, dy, period,
   phase}, rotation, breathe:{amp, period, phase}}], links?:[{from, to, width}]}, back to front. The same membership gives the
   same base (AC-K05); the empty Keep its own, richer one (Q6). x, y are fractions of the surface; r and lengths fractions of its
   SHORTER side (a circle stays a circle). Pure, no I/O. Kinds and their fields: see keep/KeepGround.hpp. */
const char* scrivi_keep_ground(const char* inputJson);
/* EP-065 S3 (SP-296, T-0906): the Trunk's Ground — flat inscribed chamfered rectangles, triangles and pentagons, some with a
   side left open or a concentric inset (T07). trunk_ground {seed (the Trunk World's ID, or any fixed text before it exists),
   complexity?: "simple" | "balanced" (default) | "rich"} → {primitives:[{kind, x, y, r, points:[x0, y0, …], angle, width, open?,
   inset?, drift, rotation, breathe}], links?:[{from, to, width}]}, back to front. x, y fractions of the surface; points and r
   fractions of its SHORTER side, around the centre at angle 0. Same seed, same Ground. Pure, no I/O. See trunk/TrunkGround.hpp. */
const char* scrivi_trunk_ground(const char* inputJson);
/* EP-061 S6b (SP-253, T-0737): the Keep's Weave — elevated threads in orthogonal and 45° runs, mostly loops (K20).
   keep_weave {membership:[projectID…] — as keep_ground (never the Shelf; order and repeats ignored), density?: "sparse" |
   "normal" (default) | "dense"} → {empty, paths:[{points:[x0, y0, …], closed, kind}], nodes:[{x, y, paths:[index…]}],
   motion:[{ax, ay, kx, ky, period, phase}]}. Its own seed domain. A node is only where paths join, never a crossing; the
   crossings are keep_weave_crossings'. x, y fractions of a square on the surface's LONGER side, centred (a path may run 1/8 beyond it). Pure, no I/O. See keep/KeepWeave.hpp. */
const char* scrivi_keep_weave(const char* inputJson);
/* EP-066 S5b (SP-259, T-0762): the Weave's crossings and their over/under order (K20) — one place for every platform.
   keep_weave_crossings {threads:[{points:[x0, y0, …], closed}], nodes?:[x0, y0, …], base?:[crossing…]} →
   {crossings:[{x, y, upper, lower, upperDirection:[dx, dy], lowerDirection:[dx, dy], along}]}, in the caller's unit. Without
   `base`: the order at rest. With it (the crossings at rest): each moving crossing keeps its counterpart's order, matched by
   sequence along the thread. Crossings within 1 unit of a node are joins, dropped. Pure, no I/O. See keep/KeepWeave.hpp. */
const char* scrivi_keep_weave_crossings(const char* inputJson);
const char* scrivi_artwork_history(const char* projectRootPath);
const char* scrivi_artwork_commit(const char* projectRootPath, const char* commitJson, const char* imagePath);
const char* scrivi_artwork_restore(const char* projectRootPath, const char* entryID);
const char* scrivi_keep_organize(const char* inputJson);
const char* scrivi_keep_make_room(const char* inputJson);
const char* scrivi_keep_rummage(const char* inputJson);

const char* scrivi_assign_scene_to_band(const char* projectRootPath, const char* sceneID,
                                         const char* bandID);
const char* scrivi_unassign_scene_from_band(const char* projectRootPath, const char* sceneID);

const char* scrivi_get_story_structure(const char* projectRootPath);
const char* scrivi_set_story_structure(const char* projectRootPath, const char* structureID,
                                        const char* bandLayoutJSON);
const char* scrivi_update_band_layout(const char* projectRootPath, const char* bandLayoutJSON);
const char* scrivi_remove_story_structure(const char* projectRootPath);

/* Historical events. `tagsJSON` accepts EITHER `["a","b"]` OR `{"tags":["a","b"]}`
   — ⚠️ both are live: Linux sends the wrapped form, this header long documented the
   bare one, and T-0542 found that the bare form had NEVER worked. An absent or
   unparseable value means "no tags". `scrivi_list_historical_events` PROJECTS tags
   back (it did not before T-0542, which is why Linux read the package directly). */
const char* scrivi_create_historical_event(const char* projectRootPath,
                                             const char* title, int64_t offsetMs,
                                             const char* description, const char* tagsJSON,
                                             const char* identityID, const char* personaID,
                                             const char* displayName);
const char* scrivi_update_historical_event(const char* projectRootPath, const char* eventID,
                                             const char* title, int64_t offsetMs,
                                             const char* description, const char* tagsJSON);
const char* scrivi_delete_historical_event(const char* projectRootPath, const char* eventID);
const char* scrivi_list_historical_events(const char* projectRootPath);

const char* scrivi_import_external_timeline(const char* projectRootPath,
                                              const char* timelineJSON, int64_t epochOffsetMs,
                                              const char* assignedGreyShade);
const char* scrivi_update_imported_timeline_offset(const char* projectRootPath,
                                                     const char* timelineID,
                                                     int64_t epochOffsetMs);
const char* scrivi_set_imported_timeline_visible(const char* projectRootPath,
                                                   const char* timelineID, int visible);
const char* scrivi_list_imported_timelines(const char* projectRootPath);
const char* scrivi_remove_imported_timeline(const char* projectRootPath, const char* timelineID);
const char* scrivi_export_project_timeline(const char* projectRootPath);

/* SP-173 / I-0285 (Scrivi_Core_Concurrency_Design_v0_1.md D3) -- the timeline's five reads in ONE call, under ONE project
 * lock, so they describe one state of the project. Result keys, each exactly what its standalone endpoint returns:
 *   "timeline"          (scrivi_get_timeline)            "storyTimes"        (scrivi_list_story_times)
 *   "storyStructure"    (scrivi_get_story_structure)     "historicalEvents"  (scrivi_list_historical_events)
 *   "importedTimelines" (scrivi_list_imported_timelines)
 * A part that fails is replaced by "<part>Error" ({code, message}); the others are still returned.
 * WARNING: the standalone endpoints' empty-array traps apply inside each part (e.g. "storyTimes"."storyTimes" is OMITTED
 * when no scene has an explicit story time; use its "count").
 *
 * Every project endpoint's envelope carries "revision" (D2): this call's is the revision all five parts describe. */
const char* scrivi_load_timeline(const char* projectRootPath);

/* SP-173 / I-0285 (D4) -- the project's current "revision" (in the envelope) and nothing else; touches no file. Ask it on the
 * main thread just before applying a result read in the background: apply only if the two revisions match. */
const char* scrivi_get_project_revision(const char* projectRootPath);

/* SP-197 / EP-052 S3 (Background Writes v0.2 R3b) -- everything the Scene Inspector shows for one scene, in ONE call under
 * ONE project lock. Result keys, each exactly what its standalone endpoint returns:
 *   "notes"   (scrivi_get_scene_notes)      "edges"  (scrivi_list_edges_for, the scene as endpoint)
 *   "objects" (scrivi_list_objects, narrowed to the edges' far endpoints; the object index is built once)
 *   "worlds"  (scrivi_list_worlds)
 *   "citations" (only when includeCitations != 0): {"objects":[{"objectID", "edges":[...as scrivi_list_edges_for]}]}, one
 *               per far object that is not pending (its world is away, so its edges cannot be read).
 * A part that fails is replaced by "<part>Error" ({code, message, detail?, path?}, as an error envelope's); the others are
 * still returned. The empty-array traps apply inside each part. The envelope's "revision" is the state every part
 * describes (D4). */
const char* scrivi_load_scene_inspector(const char* projectRootPath, const char* sceneID, int includeCitations);

/* ---- Searchable content (EP-017 SP-044 — Spotlight indexing facade) ----- */

/*
 * Returns the indexable content of a .inkwyn project as the
 * scrivi.searchableContent.v1 envelope:
 *   {"ok":true,"result":{
 *     "schema":"scrivi.searchableContent.v1",
 *     "domainIdentifier":"project_...",      // delete-by-domain key (projectID)
 *     "projectRootPath":"/abs/path.inkwyn",
 *     "items":[ {"uniqueIdentifier":"...","kind":"...", ...}, ... ]
 *   }}
 * One record per project / scene / world object. Read-only. Both the in-app
 * donor and the importer extension call this for a single source of indexing
 * truth. Caller owns the result; free with scrivi_free.
 */
const char* scrivi_extract_searchable_text(const char* projectRootPath);

/* SP-197 / EP-052 S3 -- the same envelope with only the scene records of `sceneIDsJson` (a JSON array of scene IDs): no
 * project record, no world objects. For re-indexing the scenes typed in; an ID that is not a scene is skipped. */
const char* scrivi_extract_searchable_scenes(const char* projectRootPath, const char* sceneIDsJson);

/* ---- Undo/Redo history (EP-019 SP-052 — T-0202) ------------------------- */

/*
 * Persistent (per-project, on-disk) undo/redo history engine, one instance per
 * open project keyed by projectRootPath. Branching, disk persistence, capacity,
 * sessions, stale-branch detection/purge are all in place (EP-019 SP-052..055).
 * scrivi_history_get_tree landed in EP-030 SP-092 (T-0394) for the history CARD
 * (the panel moved to the Scene Inspector); scrivi_buffers_* (copy buffers)
 * landed in SP-056 — see the Copy buffers section below.
 *
 * Standard envelope conventions apply: each returns a heap JSON string freed
 * with scrivi_free. Offsets/cursors are scene-local UTF-8 byte offsets that
 * originate and are consumed entirely inside the engine.
 */

/* Opens (creates) a fresh history for the project and mints a session.
 * result: {sessionID, currentNodeID, canUndo, canRedo} */
const char* scrivi_history_open(const char* projectRootPath);

/* Seeds a scene's baseline (floor) text without recording an event. Call once,
 * with the scene's current on-disk text, before that scene is first edited this
 * session, so the first event diffs against real text and undo stops at the
 * baseline instead of emptying the scene. No-op if the scene already has a head.
 * result: {seeded} */
const char* scrivi_history_seed_scene(const char* projectRootPath,
                                      const char* sceneID,
                                      const char* sceneTextUtf8);

/* Records a text event by diffing newSceneTextUtf8 against the engine's cached
 * head text for sceneID. paramsJSON: {kind, cursorBefore, cursorAfter, bufferID?}
 *   kind is one of "typing|delete|replace|paste|cut" (default "typing").
 *   bufferID (optional, "1".."9") tags a cut-into-buffer event with the copy-buffer
 *   slot it fed (EP-019 SP-056, Trade T3); omitted/empty for ordinary events.
 *   It is metadata only — preserved across reload, not consumed by undo/redo.
 *   groupID (optional): events recorded with the SAME non-empty groupID, one after
 *   another, are ONE edit across several scenes (I-0270). scrivi_history_undo/redo
 *   step across the whole run in one call and return one entry per step in `changes`,
 *   in the order taken — the app applies ALL of them, not only the first.
 * result: {eventID, createdBranch, evictedCount, noOp, canUndo, canRedo} */
const char* scrivi_history_record_event(const char* projectRootPath,
                                         const char* sceneID,
                                         const char* newSceneTextUtf8,
                                         const char* paramsJSON);

/* Records a structural barrier node (section 4.5). paramsJSON: {barrierKind, note}.
 * OPTIONAL `structuralPayload` (an object): when present, records a REVERSIBLE
 * structural node instead of a hard barrier (T-0356 / AC6) — undo/redo step ACROSS it
 * and return the payload as `structuralInverse` for the app to replay (the inverse
 * fragment op + reload). The engine treats the payload as opaque. Absent ⇒ classic
 * barrier (undo stops with a notice).
 * OPTIONAL `sceneTexts` (an object, sceneID → text; classic barrier only) [I-0287]:
 * the text the structural op left in EACH scene it rewrote or created — a merge's
 * surviving scene, a split's head and tail. History reads those scenes as this text
 * from the barrier on. ⚠️ Omit it after an op that rewrote scene text and the next
 * edit's undo restores the PRE-op text. result: {eventID, canUndo, canRedo} */
const char* scrivi_history_record_barrier(const char* projectRootPath,
                                           const char* paramsJSON);

/* ---- Undo capture rules (SP-177 / T-0604, EP-026 S1) -------------------- *
 * WHEN an undo step ends — the rules every platform used to carry itself (Apple: HistoryCapture.swift) — decided by the
 * core, one session per open history (opened by scrivi_history_open; scrivi_history_close commits what is pending).
 * Carets are UTF-16 units of the scene text (SP-177 Q2). `nowMs` is any monotonic millisecond clock the platform keeps
 * (SP-177 Q1): the core never reads a clock or owns a timer — it returns `idleDeadlineMs`, and the platform calls
 * scrivi_capture_idle at that time. Every envelope's result carries
 *   {committed, canUndo, canRedo, hasPending, idleDeadlineMs, atBarrier}   (idleDeadlineMs -1 = nothing pending)
 * atBarrier [I-0302]: the newest step is a hard barrier — canUndo is false, but an undo there reports the barrier
 * (stoppedAtBarrier), so a platform keeps Undo available to show its notice.
 * undoCrossesSessionAt [I-0319] (present only then): the next undo crosses a session BORDER — it undoes a change, made
 * at this timestamp, from an earlier session than the undos are in (this session after a new change or an open; else the
 * session of the last change undone or redone) — the platform asks the writer (Undo / Cancel) BEFORE calling undo.
 * redoFork [I-0320] (present only then): the redo from here has >= 2 branches — {nodeID, children:[{eventID, preview,
 * timestamp, isPrimary, sceneID, changeOffsetUtf8}]} as forkAhead ([SP-192]: sceneID + scene-local UTF-8 byte where the
 * branch parts from the current text, as the tree's). The
 * platform shows the branch chooser on REDO (choosing = scrivi_history_select_branch, then redo), never after an undo.
 * Rules (design §4.a / §4.a.1): an edit LATCHES; it commits on `.` `!` `?` or a newline typed, a caret move (another
 * scene: always; the same scene: unless only whitespace changed), paste/cut, 45 s idle, a barrier, undo, close. An
 * autosave never commits unless already idle. A scene's floor is seeded on its first edit of the session. */

/* The writer changed sceneID to sceneTextUtf8 (its whole text); caretUtf16 = the caret after the edit; textBeforeUtf8 =
 * the scene before the edit. Do NOT call for text an undo/redo applied. */
const char* scrivi_capture_note_edit(const char* projectRootPath, const char* sceneID, const char* sceneTextUtf8,
                                     int caretUtf16, const char* textBeforeUtf8, long long nowMs);
/* The caret moved into sceneID. editInFlight: the move came from an edit this turn. applying: an undo/redo is being
 * applied (position only). */
const char* scrivi_capture_caret_moved(const char* projectRootPath, const char* sceneID, int editInFlight, int applying);
/* A paste or cut is about to change the text: commits what was pending and labels the next event kind ("paste"|"cut");
 * bufferID ("1".."9", or "") tags a cut into a copy buffer. Follow the change with scrivi_capture_flush(trigger=kind). */
const char* scrivi_capture_begin(const char* projectRootPath, const char* kind, const char* bufferID);
/* Commits the pending edit now (trigger is a label; kind defaults to "typing"). */
const char* scrivi_capture_flush(const char* projectRootPath, const char* trigger, const char* kind);
/* An autosave is about to write: commits only if the session is already idle (T-0396). */
const char* scrivi_capture_before_save(const char* projectRootPath, long long nowMs);
/* The platform's idle timer fired: commits if idle at nowMs (a stale timer does nothing). */
const char* scrivi_capture_idle(const char* projectRootPath, long long nowMs);
/* One edit across several scenes (I-0270): editsJSON = [{sceneID, textBefore, textAfter, caret}] (caret: UTF-16 in
 * textBefore, where the edit began); one undo step. */
const char* scrivi_capture_grouped_edit(const char* projectRootPath, const char* editsJSON, const char* kind);
/* Commits what was pending, then records a barrier — params as scrivi_history_record_barrier (including sceneTexts,
 * [I-0287]); with no sceneID the pending scene is the attribution. result adds eventID. */
const char* scrivi_capture_record_barrier(const char* projectRootPath, const char* paramsJSON);
/* Commits what was pending, then scrivi_history_undo; result as scrivi_history_undo plus hasPending. Each change also
 * carries cursorAfterUtf16. */
const char* scrivi_capture_undo(const char* projectRootPath);
/* scrivi_history_redo (nothing is committed first — as Apple); result as scrivi_history_redo plus hasPending. */
const char* scrivi_capture_redo(const char* projectRootPath);
/* After applying an undo/redo: the caret rests in sceneID, which now reads sceneTextUtf8. */
const char* scrivi_capture_note_applied(const char* projectRootPath, const char* sceneID, const char* sceneTextUtf8);
/* The current {canUndo, canRedo, hasPending, idleDeadlineMs}. */
const char* scrivi_capture_state(const char* projectRootPath);

/* Moves the current pointer back one node.
 * result: {moved, changes:[{sceneID,newText,cursorAfter}], nodeID, fromNodeID (where it stood before; redo too),
 *          canUndo, canRedo, crossedSessionBoundary, boundaryTimestamp?,
 *          (crossedSessionBoundary [I-0319]: this undo crossed a session border (see undoCrossesSessionAt);
 *           boundaryTimestamp = that change's time — never set for undoing this session's change),
 *          stoppedAtBarrier:{kind,note}?,
 *          structuralInverse:{direction:"undo"|"redo", payload:{…}}?,
 *          forkAhead:{nodeID, children:[{eventID,preview,timestamp,isPrimary}]}?}
 * structuralInverse is present only when the step crossed a reversible structural node
 * (T-0356 / AC6): `moved` is true, there are no `changes`, and the app runs the inverse
 * fragment op from `payload` then reloads the manuscript. forkAhead is present only when
 * the step lands on a fork (>= 2 children); it drives the inline fork popover
 * (SP-055 / §10 T2). */
const char* scrivi_history_undo(const char* projectRootPath);

/* Moves the current pointer forward to the primary child.
 * result: {moved, changes:[...], nodeID, canUndo, canRedo,
 *          structuralInverse:{direction:"undo"|"redo", payload:{…}}?, forkAhead?}
 * structuralInverse (T-0356) carries direction "redo" here — the app re-runs the
 * forward structural op. */
const char* scrivi_history_redo(const char* projectRootPath);

/* Re-primaries a fork: sets forkNodeID's primaryChildID to childEventID (SP-055 /
 * §5, §7). Does NOT move the current pointer — the caller walks the now-primary
 * branch via scrivi_history_redo. Fails if childEventID is not a child of the fork.
 * result: {ok, forkNodeID, childEventID, canRedo} */
const char* scrivi_history_select_branch(const char* projectRootPath,
                                         const char* forkNodeID,
                                         const char* childEventID);

/* Lists stale branches (SP-055 / §5, T-0212): every non-primary subtree whose
 * newest node (tip) is older than the project's staleBranchDays setting. A branch
 * holding the live pointer (on the root->current path) is never reported.
 * result: {staleBranchDays, branches:[{branchRootEventID, forkNodeID, preview,
 *          tipTimestamp, nodeCount}]}
 * branches is empty when staleBranchDays <= 0 or nothing is stale. */
/* A windowed read-only projection of the node graph for the history card
 * (EP-030 SP-092 / T-0394; design §10 Trade T2 option B).
 *
 * paramsJSON: {"aroundNodeID"?: string, "maxNodes"?: int} — both optional. The
 * window walks outward from aroundNodeID (default: the current node): ancestors
 * first, then descendants breadth-first, capped at maxNodes (default 200). An
 * unknown aroundNodeID falls back to the current node rather than erroring.
 *
 * Returns {rootID, currentNodeID, totalNodeCount, truncated, nodes:[{eventID,
 * parentID, primaryChildID, childIDs[], kind, sceneID, preview, timestamp,
 * sessionID, bufferID, barrierKind, barrierNote, onPrimarySpine, isCurrent,
 * changeOffsetUtf8, changeLength, removedLength, whitespaceKind}]}.
 *
 * whitespaceKind is set only when the event's change is ENTIRELY whitespace, as
 * "<kind>:<count>" — "newline:2" | "tab:1" | "space:3" — so a UI can NAME such an
 * event instead of rendering it as empty. `preview` rewrites \n/\r/\t to spaces, so
 * it cannot carry this: a newline-only event is indistinguishable from an empty one
 * once trimmed (T-0397). OMITTED (empty) for every event containing real text.
 *
 * changeOffsetUtf8/changeLength/removedLength locate the event's edit in its
 * scene: the scene-local UTF-8 byte offset, the INSERTED byte count, and the
 * REMOVED byte count. A pure deletion therefore has changeLength == 0 and
 * removedLength > 0 — consumers must use removedLength to give it a real span,
 * or a deletion collapses to a single offset and ties with the neighbouring
 * insertion (I-0106). All three are 0 for the root and for barriers.
 *
 * NOTE: childIDs is OMITTED for a leaf (empty arrays are not emitted) — decoders
 * must tolerate its absence (see I-0094). */
const char* scrivi_history_get_tree(const char* projectRootPath,
                                    const char* paramsJSON);

const char* scrivi_history_list_stale_branches(const char* projectRootPath);

/* Purges a branch subtree with user confirmation (SP-055 / §5, T-0212): erases
 * branchRootEventID and all descendants and writes a ctl:purge record so the
 * branch does not resurrect on reload. Rejects (ok=false) an unknown node, the
 * root, or a node on the root->current path. Does NOT move the current pointer.
 * ✅ [SP-292] (EP-062 Q3): the branch leaves the live tree and is ARCHIVED (history/archive/, at the next compaction):
 * scrivi_history_walk still finds it. scrivi_history_delete_branch is the permanent form.
 * result: {ok, branchRootEventID, purgedCount, canUndo, canRedo} */
const char* scrivi_history_purge_branch(const char* projectRootPath,
                                        const char* branchRootEventID);

/* [SP-292] Delete Permanently (EP-062 Q3): as scrivi_history_purge_branch, but the branch is NOT archived — its text is
 * gone from the history once the log is next compacted. Never reaches what is already archived.
 * result: as scrivi_history_purge_branch */
const char* scrivi_history_delete_branch(const char* projectRootPath,
                                         const char* branchRootEventID);

/* [SP-292] (EP-062 AC2): the WHOLE history, first to last — every event the project's history holds, archived (evicted,
 * purged, inconsistent) and live, parents before children, from the earliest root; read from disk (the write queue is
 * waited for), never at open. The history need not be open.
 * optionsJSON: {afterEventID?, limit? (default 500, at most 5000)} — a walk without afterEventID starts again from
 * the first event and rereads the disk.
 * result: {events:[{eventID, parentID ("" for the first), timestamp, sessionID, sceneID, kind, archived, reason?}],
 *          next?} — next is the afterEventID of the next page, absent on the last. */
const char* scrivi_history_walk(const char* projectRootPath, const char* optionsJSON);

/* [SP-292] Every scene's text as of eventID (sceneID empty), or that one scene's, in the whole history above.
 * result: {texts:{sceneID: text}} */
const char* scrivi_history_text_at(const char* projectRootPath, const char* eventID, const char* sceneID);

/* Head-hash validation (§6.b). Compares currentDiskTextUtf8 for sceneID against
 * the head hash persisted at last close; on mismatch (edited outside Scrivi)
 * records an externalChange barrier carrying the disk text (barrier.sceneTexts,
 * I-0288 — the scene reads it from that node on; its floor is untouched) —
 * never modifying the manuscript. Call once per loaded scene right after open.
 * result: {externalChange} (true if a mismatch/barrier occurred). */
const char* scrivi_history_validate_scene(const char* projectRootPath,
                                          const char* sceneID,
                                          const char* currentDiskTextUtf8);

/* Record the exact bytes just written to a scene file (I-0104). Call this from
 * the manuscript save path immediately AFTER the scene file is persisted,
 * passing the same text that was written. History then carries a disk-derived
 * head hash, so the next open compares disk-to-disk in
 * scrivi_history_validate_scene and only a genuine third-party edit raises an
 * externalChange barrier. Omitting this call does not corrupt anything — the
 * scene simply keeps its previous baseline. result: {recorded:true}. */
const char* scrivi_history_note_scene_persisted(const char* projectRootPath,
                                                const char* sceneID,
                                                const char* diskTextUtf8);

/* History capacity/session settings (Trade T1). result / settingsJSON:
 * {capacityEvents, staleBranchDays, idleRolloverHours}. project.json is
 * canonical; set writes the checkpoint mirror. get also returns archiveBytes
 * (read-only, [SP-293]): the bytes in history/archive/, kept in memory. */
const char* scrivi_history_get_settings(const char* projectRootPath);
const char* scrivi_history_set_settings(const char* projectRootPath,
                                        const char* settingsJSON);

/* Closes the history: writes a final state.json checkpoint and discards the
 * in-memory tree. result: {closed} */
const char* scrivi_history_close(const char* projectRootPath);

/* ---- Structured Cut/Copy/Paste (EP-029 SP-086 — T-0351) ----------------- */

/*
 * extract-fragment — turn a manuscript range that may cross scene/chapter
 * boundaries into a scrivi.fragment.v1 structured fragment. READ-ONLY: never
 * mutates the project (⌘C is non-destructive; cut and paste-splice are separate
 * endpoints, SP-088 / SP-087).
 *
 * `spansJson` is { "spans": [ { "sceneID", "startByte", "endByte" }, ... ] } — one
 * span per scene the selection touches, IN MANUSCRIPT READING ORDER. startByte/
 * endByte are scene-local UTF-8 byte offsets into the scene body (same convention
 * as the history engine); endByte is exclusive and >= startByte. The editor derives
 * these from its storage-range -> sceneID map; dividers/headings (UI-only) are never
 * part of a span.
 *
 * result: {
 *   schema: "scrivi.fragment.v1",
 *   pieces: [ { opensWith: "none"|"scene"|"chapter",
 *               chapterTitle?,           // present only when opensWith == "chapter"
 *               text,                     // this scene's selected body
 *               partial?: "head"|"tail"   // omitted (null) for whole scenes
 *             }, ... ],
 *   plainText                             // pieces joined by a blank-line seam (for the
 *                                         // system pasteboard; T2=A)
 * }
 *
 * invalidArgument if spans is empty, out of manuscript order, has startByte>endByte,
 * references an unknown scene, or a span exceeds its scene body. Standard envelope
 * conventions apply (heap JSON, free with scrivi_free). Design §3, §4.1. */
const char* scrivi_fragment_extract(const char* projectRootPath,
                                    const char* spansJson);

/*
 * cut-with-merge — extract the fragment (as scrivi_fragment_extract), then delete the
 * spanned text and collapse the spanned scenes/chapters into ONE continuous scene, exactly
 * as ⌘X behaves in a flat document (design §4.3, delete-and-fold). The head scene keeps its
 * prefix, the tail scene's suffix is folded onto it (blank-line seam), every other scene in
 * the span is deleted, and any chapter left empty is removed. Scenes AFTER the span in a
 * partially-covered chapter are left untouched. `spansJson` has the same shape + ordering as
 * scrivi_fragment_extract.
 *
 * result: { fragment: <scrivi.fragment.v1>, survivingSceneID, removedSceneIDs:[...],
 * removedChapterIDs:[...] } — the fragment is the removed content (for the buffer / undo);
 * the removed IDs are in reading order (for undo, §5). invalidArgument on the same
 * span-validation failures as extract. Standard envelope conventions (heap JSON, free with
 * scrivi_free). Design §4.3. */
const char* scrivi_fragment_cut(const char* projectRootPath,
                                const char* spansJson);

/*
 * paste-splice — insert a scrivi.fragment.v1 (as produced by scrivi_fragment_extract
 * or carried in a copy buffer) at a caret, reconstructing every carried scene/chapter
 * boundary as if inserting into one continuous flat document (design §4.2). The target
 * scene is split at the caret; the leading (head) piece extends the head; each subsequent
 * piece creates a scene (opensWith "scene") or a chapter + first scene (opensWith
 * "chapter") after the running insertion point via the EP-027 create primitives; the
 * target scene's tail-suffix follows the whole pasted run onto the last created scene.
 * Fresh scene/chapter IDs are minted; order-keys are assigned by the EP-027 model.
 *
 * `fragmentJson` is a scrivi.fragment.v1 object { pieces:[...], plainText? }. The caret is
 * (`caretSceneID`, `caretByteOffset`) — a scene-local UTF-8 byte offset into that scene's
 * body; it must be inside a real scene (the editor's caret-in-heading refusal + divider-span
 * normalisation are SP-089 preconditions). identity/persona/displayName authorise the create
 * primitives.
 *
 * result: { targetSceneID, createdSceneIDs:[...], createdChapterIDs:[...], sceneTexts:{sceneID: body} } — the created
 * IDs are in reading order (for history/undo, §5); sceneTexts [I-0297] is the body it WROTE to the target and every
 * created scene, exactly as on disk (no need to read them back). While the project's history is open, those writes are
 * recorded as Scrivi's own [I-0296]. invalidArgument if the fragment is empty, the
 * caret scene is unknown, or the caret offset exceeds the scene body. Standard envelope
 * conventions (heap JSON, free with scrivi_free). Design §4.2. */
const char* scrivi_fragment_paste(const char* projectRootPath,
                                  const char* appSupportRoot,
                                  const char* projectID,
                                  const char* fragmentJson,
                                  const char* caretSceneID,
                                  long long   caretByteOffset,
                                  const char* identityID,
                                  const char* personaID,
                                  const char* displayName);

/* uncut-paste — the exact inverse of scrivi_fragment_paste (EP-029 AC6 / T-0356): undo of a
 * structured paste, and redo of a structured cut. Folds the created scenes back into the target
 * scene and STRIPS the pasted fragment's piece texts (restoring the target's original pre-paste
 * body = head + tail), then deletes the created scenes/chapters. Keyed by IDs + the fragment,
 * never byte spans — the app does no byte-offset math for the inverse.
 *
 * `fragmentJson` is the same scrivi.fragment.v1 that was pasted (its piece lengths drive the
 * strip). `targetSceneID` is the scene the paste split. `createdIDsJson` is an object
 * { "sceneIDs":[...], "chapterIDs":[...] } listing exactly what the paste created (as reported by
 * scrivi_fragment_paste); absent keys ⇒ empty. result: { survivingSceneID, sceneTexts:{survivingSceneID: body} } —
 * sceneTexts [I-0297] is the restored body as written. invalidArgument if
 * the fragment is empty, the target/created scenes are unknown, or a scene body does not match the
 * pasted piece text it should bound (a state this fragment's paste could not have produced). */
const char* scrivi_fragment_uncut_paste(const char* projectRootPath,
                                        const char* fragmentJson,
                                        const char* targetSceneID,
                                        const char* createdIDsJson);

/* ---- Range operations (EP-053 S1, SP-186 — T-0614) ---------------------- */

/*
 * The Range (design v0.2 §4.2): ONE contiguous run through the manuscript, as an ordered list of scene entries —
 * scrivi.range.v1:
 *   { "schema": "scrivi.range.v1",
 *     "scenes": [ { sceneID, chapterID, chapterTitle, sceneTitle, start, length, sceneLength, text }, ... ] }
 * The array's order IS the links. A scene break is the step from one entry to the next; a CHAPTER break is a step between
 * entries whose chapterID differs. `start`, `length` and `sceneLength` are UTF-8 BYTES; only the first entry may start
 * mid-scene and only the last may end mid-scene; `length` is the byte length of `text`.
 *
 * The write operations return the DELTA, the whole change in reading order, for the platform to apply to its own scene
 * list instead of re-opening the project:
 *   { scenes: [ { change: "created"|"rewritten"|"moved", sceneID, chapterID, title, chapterTitle, metadataPath,
 *                 contentPath, chapterMetadataPath, afterSceneID, text? } ],      (text absent for "moved")
 *     removedSceneIDs: [...], createdChapters: [ { chapterID, title, metadataPath, afterChapterID } ],
 *     removedChapterIDs: [...] }
 * ⚠️ An empty list is an ABSENT key. `afterSceneID` is the scene before it in reading order now ("" = the first).
 * While the project's history is open, every scene text written is recorded as Scrivi's own [I-0296].
 * Standard envelope conventions (heap JSON, free with scrivi_free).
 * ✅ [SP-191] Q3b: a Range entry may carry `sceneMeta` / `chapterMeta` — the removed scene's / chapter's sidecar, serialized
 * as a STRING. A cut and a relabel that empties a chapter fill them; a paste that keeps an entry's ID (the manuscript no
 * longer has it) writes them back, so an undo restores the sidecar exactly. An empty `sceneID` / `chapterID` mints one.
 * ✅ SP-220: an entry with an EMPTY `sceneID` and a `sceneMeta` (an import's seed) gives the new scene that sidecar's
 * outline, tags and status — never its IDs or paths. The first entry joins the caret scene, so its seed is not applied.
 * ✅ [SP-188] Q3: a Range may carry a top-level `"join": { sceneID, byte, balanced, plain }` — set by scrivi_range_cut on
 * the Range it returns when it BALANCED the join (head and tail joined directly would leave an emphasis span open): at
 * `byte` of the survivor it wrote `balanced` where the plain join had `plain`. An UNDO RECORD: scrivi_range_paste puts
 * `plain` back before pasting, and refuses the Range anywhere but at that survivor as the cut left it. A platform drops it
 * before the Range goes on the clipboard or into a buffer. A cut ignores a join it is given.
 * ✅ [I-0428]: a Range may carry a top-level `"dropsChapter": true` — the EDITOR sets it on a cut that takes the whole of the
 * first entry's chapter and ends in a later one. The cut then removes that chapter, and the end scene and the scenes after it
 * keep THEIR chapter (without it they join the first entry's, title included). The returned Range keeps it, with that
 * chapter's `chapterMeta` on the first entry, so the undo puts the chapter back before the caret scene's.
 */

/* Reads the Range from (startSceneID, startByte) to (endSceneID, endByte), walking the manuscript's order — reads only
 * those scenes' texts. result: { range }. invalidArgument if a scene is unknown, the end precedes the start, or an
 * offset is outside its scene or inside a UTF-8 sequence. */
const char* scrivi_range_read(const char* projectRootPath,
                              const char* startSceneID, long long startByte,
                              const char* endSceneID, long long endByte);

/* EP-053 S4 ([SP-189], T-0617): what the DISK holds for the files a structural delta names — the read half of a platform's
 * background SYNC VERIFICATION (design P4, R3). Reads ONLY those files: one listing per chapter (membership and order are
 * the order-key file names, sorted as the core resolves the manuscript — no sidecar is read) and each named scene's text.
 * requestJson: { chapters: [ chapterMetadataPath, ... ],               each chapter the delta touched, removed or created
 *                scenes:   [ { sceneID, contentPath }, ... ],          each scene whose text the delta wrote
 *                chapterOrder: bool }                                  and the manuscript's chapter order (one more listing)
 * result: { chapters: [ { chapterMetadataPath, present, scenes: [ metadataPath, ... ] } ],
 *           scenes:   [ { sceneID, present, text } ],
 *           chapterOrder: [ chapterMetadataPath, ... ] }
 * ✅ THE COMPARISON ([SP-189] Q1 — the rule both platforms share). The platform's scene list DIFFERS from the disk when:
 *   1. a chapter's `scenes` (its scenes' metadataPath, in order) is not the list of the platform's scenes in that chapter, in
 *      order — or `present` is false while the platform still has scenes in it;
 *   2. a scene's `text` is not the platform's text for it — or `present` is false;
 *   3. (when asked) `chapterOrder` is not the platform's chapters, in order.
 * A difference is corrected FROM THE DISK, silently (design Q3) — except a scene the writer typed into since the operation,
 * which is skipped (Q2: the newer text wins; it saves as usual).
 * ⛔ invalidArgument for a path not under `manuscript/` (or with `..`). A file or folder that is not there is
 * `present: false`; one that is there and cannot be read is an ERROR, never "absent". Waits for the project's queued writes. */
const char* scrivi_range_verify_read(const char* projectRootPath, const char* requestJson);

/* Pastes a Range at a caret (design §4.4). The caret scene is split at `caretByteOffset`; its head takes the first
 * entry's text; each later entry creates a scene, or a chapter and its first scene where the chapter changes; the tail
 * goes onto the last created scene. When the Range opens a chapter, the caret chapter's scenes after the caret move into
 * the last created chapter [I-0311]. A scene or chapter is re-created under the Range's own ID when the manuscript does
 * not have it (it was cut), else under a fresh one (it was copied). ✅ [SP-191] Q7: at a scene's very start (offset 0,
 * more than one entry) the new scenes go BEFORE the caret scene, which keeps its identity and takes the LAST entry's text
 * in front of its own. `caretSceneText` is the caret scene's text as the
 * editor holds it: ⛔ refused (invalidArgument) when it is not what is on disk. result: { delta, range } — `range` is what
 * the paste INSERTED, under the real IDs (its undo is scrivi_range_cut of exactly that). */
const char* scrivi_range_paste(const char* projectRootPath,
                               const char* rangeJson,
                               const char* caretSceneID,
                               long long   caretByteOffset,
                               const char* caretSceneText,
                               const char* identityID,
                               const char* personaID,
                               const char* displayName);

/* Cuts a Range out of the manuscript (design §4.3): the start scene keeps the text before it, joined directly to the
 * text after it in the end scene; every other scene in it is deleted; every chapter left empty is deleted; the end
 * chapter's scenes after it join the start scene's chapter. Relationship edges are NOT pruned (a paste of the same Range
 * brings the IDs back). ⛔ Refused (invalidArgument) when the Range is not what the manuscript holds — its scenes
 * consecutive, in the chapters it names, its first and last texts as on disk. ✅ [SP-191] Q7: when the Range begins at
 * the start scene's very first character the END scene survives instead (with its tail): the scene whose text survives
 * keeps its identity. ✅ [SP-188] Q3: the join is BALANCED (emphasis never left open); `range` then carries the `join` its
 * undo needs. result: { delta, range, undoCaretSceneID, undoCaretByte } — `range` is the Range removed (the clipboard's
 * content, its join dropped); its undo is scrivi_range_paste of it at (undoCaretSceneID, undoCaretByte), a byte of the
 * PLAIN join. */
const char* scrivi_range_cut(const char* projectRootPath,
                             const char* rangeJson,
                             const char* identityID,
                             const char* personaID,
                             const char* displayName);

/* Relabels a run of whole scenes into another chapter ([SP-191] Q3e — a chapter merge, and its undo). `rangeJson` names the
 * run: one chapter's consecutive scenes (their text is not read; entries may carry empty text). `targetChapterID` is:
 *   • the chapter BEFORE the run's — the run must open its chapter; it is appended there (a chapter merge);
 *   • the chapter AFTER it — the run must close its chapter; it goes before that chapter's first scene;
 *   • a chapter the manuscript does not have ("" = a fresh ID) — the run must close its chapter; the chapter is created
 *     right after it, from the first entry's `chapterMeta` when it has one (an undo), else new.
 * The reading order never changes. On disk the scene files MOVE to the target chapter's folder (their sidecars' slug and
 * contentPath rewritten only when their names would collide there); no text is rewritten. A chapter left empty is deleted
 * after its scenes are out, and its sidecar travels as the result range's first entry's `chapterMeta`.
 * result: { delta, range, fromChapterID } — the inverse is scrivi_range_relabel(range, fromChapterID). */
const char* scrivi_range_relabel(const char* projectRootPath,
                                 const char* rangeJson,
                                 const char* targetChapterID,
                                 const char* identityID,
                                 const char* personaID,
                                 const char* displayName);

/* ---- The write queue (EP-052 SP-194 — T-0624) --------------------------- */

/*
 * One write queue per project, in the core (docs/Scrivi_Background_Writes_Design_v0_1.md W1–W7, v0.2 §3): ONE writer
 * thread takes the project's writes first-in-first-out, so they land in the order they were made. An enqueue returns at
 * once with a TICKET (increasing per project). Every synchronous endpoint that may touch the project's files first waits
 * for the jobs queued before it, so it sees every earlier write (W3). The history log's appends and checkpoints go through
 * the same queue. scrivi_history_close returns once its final records have landed.
 */

/* Queues scene saves — each one, when it runs, is scrivi_save_scene, and on success tells history the bytes it wrote
 * (scrivi_history_note_scene_persisted is then not the platform's to call). A scene queued again before its write starts
 * keeps one save, the newer, at the end of the queue — never moved past a queued structural operation.
 * scenesJson: { projectID, appSupportRoot, identityID, personaID, displayName,
 *               scenes: [ { sceneID, metadataPath, contentPath, markdown, selectionAnchor, selectionFocus, scroll } ] }
 * result: { tickets: [ { sceneID, ticket } ], ticket }   (ticket = the last; absent for an empty list) */
const char* scrivi_enqueue_save_scenes(const char* projectRootPath, const char* scenesJson);

/* Queues one structural operation — when it runs, scrivi_range_paste, scrivi_range_cut or scrivi_range_relabel with these
 * arguments, checked against the manuscript as it is THEN (W7c). Its outcome carries that endpoint's result, the delta
 * included (W7-Q1 (a)).
 * opJson: { op: "paste" | "cut" | "relabel", range, identityID, personaID, displayName,
 *           caretSceneID, caretByteOffset, caretSceneText   (paste)
 *           targetChapterID                                 (relabel) }
 * result: { ticket } */
const char* scrivi_enqueue_range_op(const char* projectRootPath, const char* opJson);

/* Waits until every job up to `ticket` has landed (ticket <= 0: every job queued so far), at most `timeoutMs` (negative:
 * as long as it takes; 0: just look). Holds no lock while it waits. Returns every outcome since the last call:
 * result: { landed, held, heldReason?, pending,
 *           outcomes: [ { ticket, kind: "save" | "structural" | "history", sceneID?, ok, result?, error?,
 *                         message?, supersededBy?, file?, held? } ] }
 * HELD: a save or structural write failed with an I/O or permission error (the drive is pulled, the share drops). It
 * stays first, every later job waits behind it, and the core retries it every 5 s; its first failure is an outcome (with
 * held: true), and so is its success when it lands. While held, this call returns at once (landed false), and every synchronous endpoint
 * that would wait behind the queue fails at once with error.detail "writeQueueHeld". scrivi_close_project does not wait
 * for a held queue: its jobs stay queued and land when the project is back. Any other failed write is reported and the
 * queue goes on.
 * A save's outcome with supersededBy was replaced by that later ticket's save. A history outcome is reported only when
 * it FAILED (one per file); its records are written ahead of the next ([I-0268]).
 * WARNING: "outcomes" is OMITTED when there are none. */
const char* scrivi_wait_for_writes(const char* projectRootPath, long long ticket, long long timeoutMs);

/* T-0628 (SP-315): writes that cannot reach the project (its drive is gone), kept on this computer so the app can quit.
 * One file per project FOLDER, `<appSupportRoot>/KeptWrites/<hash>.json`. ⚠️ It holds the writer's text outside the project.
 *
 * scrivi_keep_held_writes: every save and structural edit still in the queue, with the history between them, written there;
 *   queue the unsaved scenes first. The file follows the queue from then on, and goes when all of it lands in this process.
 *   result: { kept }  (0: nothing waited, nothing written)
 * scrivi_restore_kept_writes: call BEFORE scrivi_open_project, every time (it costs one file check when nothing is kept).
 *   Saves the kept writes in order, then deletes them. A write whose file is no longer as the core last saw it stops it: nothing
 *   is overwritten, and that writing and all behind it comes back, now and at every later call, until it is forgotten.
 *   result: { landed, conflicts?: [ { sceneID, title, text } ] }. Refused (detail "keptWrites"): the project went away again;
 *   the rest stays kept, and the project must not be opened. An unreachable project is no error here: the open reports it.
 * scrivi_forget_kept_conflicts: the writer has what they need of them. */
const char* scrivi_keep_held_writes(const char* projectRootPath, const char* appSupportRoot);
const char* scrivi_restore_kept_writes(const char* projectRootPath, const char* appSupportRoot);
const char* scrivi_forget_kept_conflicts(const char* projectRootPath, const char* appSupportRoot);

/* ---- Copy buffers (EP-019 SP-056 — T-0213) ------------------------------ */

/*
 * Multiple copy buffers — vim/emacs-register-style numbered slots (v1: IDs
 * "1"-"9") that the writer loads text into and pastes from WITHOUT touching the
 * system pasteboard (design §9). Per-project + persistent, stored by ScriviCore
 * in history/buffers.json (scrivi.buffers.v1). Independent of the undo/redo
 * history engine: each call is a stateless read-modify-write of buffers.json, so
 * there is no open/close pairing and buffers survive quit/relaunch trivially.
 * Whether a copy/cut/paste becomes a HISTORY event is decided by the app (Trade
 * T3: copy≠event, cut=event, paste=ordinary paste event) — this API only stores
 * the slots. Standard envelope conventions apply (heap JSON, free with
 * scrivi_free). A bufferID outside "1".."9" returns an invalidArgument error.
 */

/* Loads `textUtf8` into slot `bufferID` (create-or-replace), stamping updatedAt.
 * `rangeJson` is an OPTIONAL serialized scrivi.range.v1 object ("" / NULL = plain-text
 * slot, the SP-056 behaviour); when present the slot holds a structured Range for
 * cross-boundary paste. ⛔ Anything else (the old scrivi.fragment.v1 included) is refused
 * (invalidArgument). A load always replaces both text and range. result: {bufferID, updatedAt}
 * ✅ [SP-191] Q4a: a slot written before the buffers held Ranges (it holds a `fragment`)
 * reads as EMPTY, and the next write drops it. */
const char* scrivi_buffers_load(const char* projectRootPath,
                                const char* bufferID,
                                const char* textUtf8,
                                const char* rangeJson);

/* Reads one slot. result: {bufferID, text, updatedAt, present[, range]} —
 * `present` is false and text/updatedAt are empty when the slot is unset; `range`
 * (a nested scrivi.range.v1 object) appears only for structured slots. */
const char* scrivi_buffers_get(const char* projectRootPath,
                               const char* bufferID);

/* Lists all non-empty slots (ascending by bufferID).
 * result: {count, buffers:[{bufferID, text, updatedAt[, range]}, ...]} */
const char* scrivi_buffers_list(const char* projectRootPath);

/* Clears one slot (removes its entry). result: {bufferID, cleared} — `cleared`
 * is false when the slot was already empty. */
const char* scrivi_buffers_clear(const char* projectRootPath,
                                 const char* bufferID);

/* EP-048 L1 (SP-165) — what one BLOCK of manuscript Markdown is (a block = a maximal run of
 * non-blank lines). Stateless: no project. For a platform with no Markdown parser of its own
 * (Linux); it reports what Apple's MarkdownBlocks.analyze reports, and an interop test holds
 * the two in agreement.
 * Every range is {start, end}: half-open UTF-8 BYTE offsets relative to `blockUtf8`.
 * result: {length,
 *          headings:  [{line, prefix, level}],
 *          listItems: [{line, prefix, ordered, number}],
 *          markers:   [{range, opens}],          emphasis delimiters the parser used
 *          styleRuns: [{range, bits}],           bits: 1 italic, 2 bold; unstyled bytes omitted
 *          spans:     [{start, end}]}            emphasis + its markers (the reveal unit)
 * ⚠️ An EMPTY array is OMITTED (the envelope convention) — read a missing key as empty. */
const char* scrivi_analyze_markdown(const char* blockUtf8);

/* EP-069 S6a (SP-289 Q2, T-0877) -- THE TEXT A READER DRAWS from a work's Markdown (the Arcade's readable reader, the Hall's
 * edition reader), for both platforms: blocks (maximal runs of non-blank lines) joined by one blank line; `[words](target)`
 * leaves its words, `<a id="…"></a>` nothing; emphasis markers and heading prefixes dropped. A readable mark's {offset, length}
 * counts in `text`.
 * result: {text, segments: [{drawn, source, length}]} -- UTF-16 units; drawn [drawn, drawn+length) was copied from source
 *         [source, source+length) of `markdownUtf8`. A drawn unit in no segment (the blank line between blocks) has no source.
 * SP-290 Q3 (additive): links: [{drawn, length, target}] -- a link's drawn words and its target as written ("https://…",
 *         "#name"); targets: [{drawn, names: [..]}] -- what an inside link `#name` can go to, on the first unit drawn there: each
 *         `<a id>`/`<a name>` anchor on the next non-newline unit drawn at or after it, then a heading's GitHub-style slug on its
 *         first unit; lines: [{drawn, length, level?, first?, afterBody?}] -- every line of every block: its drawn units (the
 *         newline after it at drawn+length when the block goes on), its heading level (absent: body), whether it is its block's
 *         first line, whether the block before had no heading (the first-line indent rule); styles: [{drawn, length, style}] --
 *         runs of emphasis (1 italic, 2 bold), as `scrivi_analyze_markdown` reads them. Empty arrays and false/0 are omitted.
 * No files, no state. */
const char* scrivi_reader_text(const char* markdownUtf8);

/* SP-174 / T-0601 (EP-048 S3a) -- THE FORMAT COMMANDS AND BALANCED EDITS, for both platforms (a port of Apple's Swift).
 * Stateless: each takes ONE SCENE's text (UTF-8; a formatting block never crosses a scene) and returns ONE edit to apply as ONE
 * history event. ALL OFFSETS ARE UTF-16 UNITS of that text (both platforms index text in UTF-16).
 * An edit result: {refused, range:{location,length}, replacement, selection:{location,length}} -- `refused` true means "do
 * nothing" (a command that could only be done by destroying formatting is refused, never half-done).
 * Bits: 1 italic, 2 bold.
 *
 * word_range:      the word the caret is IN -> {found, range}; between words found is false (the platform's pending pair).
 * emphasis_edit:   toggle bold/italic on a selection; caret >= 0: a WORD formatted for that caret, which is kept.
 * paragraph_edit:  format = body | heading1 | heading2 | heading3 | bulletList | numberedList, per paragraph touched;
 *                  numbered items stay sequential.
 * list_return_edit: Return in a list item (continue / end the list); refused when the caret is not in one.
 * balanced_edit:   replace a range with `replacementUtf8` (stored form) keeping emphasis balanced -> {plain} when the edit as
 *                  typed is already balanced (the common case), else {range, replacement, caret}.
 *                  keepsOwnFormatting != 0: Scrivi's own copy being pasted keeps ITS styles; its first
 *                  line's heading or list mark stays only at a line's start.
 * balanced_copy:   {source, presented} -- what Scrivi's own paste gets, and what other apps get.
 * style_at_caret:  {style} -- what typing at the caret would take.
 * with_block_mark: {range} -- what a cut, copy or delete of a selection takes: all the visible text of a heading or list item
 *                  takes its hidden mark too; anything else is returned as given. (Typing or pasting over it keeps the mark.)
 * balance_paste_pieces: a cross-scene paste's pieces (JSON array of strings) inside the caret's span -> {pieces, count}.
 *                  caretStyle: 1 italic | 2 bold | 4 the caret is inside a line, so the first piece loses its block mark.
 *                  WARNING: "pieces" is OMITTED when empty; use "count". */
const char* scrivi_markdown_word_range(const char* sceneUtf8, int caret);
const char* scrivi_markdown_emphasis_edit(const char* sceneUtf8, int location, int length, int bit, int caret);
const char* scrivi_markdown_paragraph_edit(const char* sceneUtf8, int location, int length, const char* format);
const char* scrivi_markdown_list_return_edit(const char* sceneUtf8, int caret);
const char* scrivi_markdown_balanced_edit(const char* sceneUtf8, int location, int length, const char* replacementUtf8,
                                          int keepsOwnFormatting);
const char* scrivi_markdown_balanced_copy(const char* sceneUtf8, int location, int length);
const char* scrivi_markdown_with_block_mark(const char* sceneUtf8, int location, int length);
const char* scrivi_markdown_style_at_caret(const char* sceneUtf8, int caret);
const char* scrivi_markdown_balance_paste_pieces(const char* piecesJson, int caretStyle);

#ifdef __cplusplus
}
#endif
