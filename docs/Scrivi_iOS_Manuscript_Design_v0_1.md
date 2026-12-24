# Scrivi — The Manuscript on iOS — Design v0.1

**Status:** ✅ **Q1 RULED (c)** (user, 2026-10-30), and no undo on iOS in S1 — written 2026-10-30 for [SP-198] / [T-0632] ([EP-055] AC1).
Implemented in S1: `ManuscriptEditing.swift` (A, B, C1, C2) and `ManuscriptUITextView.swift` (D). ✅ S3a ([SP-222]): **C3**,
`ManuscriptStructure.swift` — undo/redo, structural edits, the cross-scene clipboard (§4a).
**Scope:** the manuscript editor's HOST — what `ManuscriptTextView.swift` and its companions do, which parts iOS can share,
and which it must re-implement. The rest of the app's surfaces are audited before EP-055 S3.
**Standing rulings it works under:** [EP-055] Q8 / [SP-198] R3: size classes and the system's defaults only, nothing
device- or keyboard-specific. `feedback_linux_adopts_apple_shape`: the Mac is the reference; iOS must not drift from it.

---

## 1. What the Mac host is (read 2026-10-30)

`ManuscriptTextView.swift` is 3,718 lines in four parts:

| Part | Lines | What it does |
| ---- | ----- | ------------ |
| `ManuscriptTextView: NSViewRepresentable` | `:37–284` | builds the `NSTextView` + `NSScrollView`, wires the presenter, the session's menu actions, the scroll/frame observers; `updateNSView` rebuilds storage when the scene list, the titles toggle, a chapter title or the typography changes |
| `Coordinator: NSTextViewDelegate` | `:287–2609` | the model sync (`textDidChange`, `textViewDidChangeSelection`), rendering (`renderedManuscript`, `renderRun`), autosave, history capture/undo apply, structural edits, cross-scene cut/copy/paste, buffers, boundary navigation, scroll restore and centring, TextKit 2 geometry, the fork popover and branch marks |
| `ManuscriptNSTextView: NSTextView` | `:2614–3412` | **the write path**: `shouldChangeText` (`:2648`), `insertText` (`:2839`), `insertNewline` (`:2863`), Option-Return (`:2897`), `deleteBackward`/`deleteForward` (`:3305,3374`); pasteboard read/write; Find; Format commands; key bindings (`keyDown` `:3223`); undo routing |
| Shared types | `:3414–3697` | `SceneDivider`, `StructuredClipboard`, `SceneBoundaryTable`, `DividerTextAttachment` |

Companions: `ManuscriptPresenter` (584, TextKit 2 delegates), `ManuscriptPresentedMap` (483), `ManuscriptTypography` (260),
`ManuscriptAccessibility` (296), `ManuscriptFind` (192), `ManuscriptCommands` (100), and the already-neutral
`MarkdownBlocks`, `MarkdownEmphasis`, `ManuscriptEscapes`.

## 2. The finding that decides the shape

⚠️ **What reaches the `.md` file is decided inside `ManuscriptNSTextView`'s AppKit overrides,** not in shared code:

- a typed character is stored **escaped** (`insertText` → `MarkdownEscapes.escape`), with the empty pending-pair rule;
- Return stores a **paragraph** (`\n\n`), trims trailing spaces, collapses a trailing `\\`, continues a list;
- Option-Return stores a **hard break** (`\` + `\n`);
- ⌫ / ⌦ treat markers as **atomic**, join paragraphs with **one space**, never remove a divider;
- `shouldChangeText` **refuses** an edit that touches a chapter title or a divider ([I-0270]: deleting a divider saved one
  scene's text into another's file), **snaps** an escape pair, and **re-issues** an unbalancing edit as a balanced one.

A `UITextView` reaches the same moments through `UIKeyInput` (`insertText(_:)`, `deleteBackward()`; Return arrives as
`insertText("\n")`) and `textView(_:shouldChangeTextIn:replacementText:)`. **If iOS re-wrote these, the two platforms
would write different bytes for the same keystrokes** — exactly what [EP-049] had to repair on Linux.

## 3. Dispositions

| # | Disposition | What |
| - | ----------- | ---- |
| **A** | **Shared as is** (compile for iOS, no change) | `MarkdownBlocks`, `MarkdownEmphasis`, `ManuscriptEscapes`; `SceneDivider`, `SceneBoundaryTable`, `StructuredClipboard`, `DividerRenderState`, the `.scriviHeading` / `.scriviDivider` keys |
| **B** | **Shared after a font / colour / image swap** | `ManuscriptPresenter`, `ManuscriptPresentedMap`, `ManuscriptTypography`'s drawing half (`:129–260`), `DividerTextAttachment` (its TextKit 2 API is the same on both; it draws with `NSImage`/`NSBezierPath`/`NSColor`) |
| **C1** | **Moved out of the host into shared code — the write path** | every decision in §2, as functions of (storage, selection, presenter, input) returning *let the system do it* / *refuse* / *replace this range with this stored text and put the caret here*. The Mac overrides call them and apply the result exactly as today. |
| **C2** | **Moved out of the host — the model sync** | the render (`renderedPrefix`, `renderedManuscript`), and what an edit and a caret move do to the loader: extract the scene's text, `updateText`, history `noteEdit` / `caretMoved`, the 1 s autosave, the live title, the viewport scene and cursor offsets. None of it needs the view, only the storage and the selection. |
| **D** | **Re-implemented per host** | the view and scrolling (`NSScrollView` + clip view vs `UITextView`, which *is* the scroll view); TextKit 2 geometry in view coordinates; restoring and centring the writer's place; focus; pasteboard (`NSPasteboard` vs `UIPasteboard`); menus and key commands; the fork popover, branch marks and alerts; the Find bar (`NSTextFinder` vs `UIFindInteraction`); accessibility (`NSAccessibility` vs `UIAccessibility`) |

## 4. What S1 needs, and what waits

- **S1 ([SP-198]):** A, B, C1, C2, and D's view, scrolling and place-restore. The writer reads, scrolls, types with the Mac's
  storage rules, and the scene autosaves; dividers and chapter titles show and cannot be edited away.
- **Later:** structural edits (⌘↩ etc.), undo/redo and the fork chooser, cross-scene cut/copy/paste, buffers, Find, the
  Format commands, accessibility, key commands → EP-055 S2/S3, each moving its part out of the Mac host the same way when
  it is reached.
- **Undo in S1:** the Mac turns AppKit's undo off (`allowsUndo = false`) because Scrivi's history owns undo. iOS does the
  same, so **S1 has no undo** until the history apply path is shared (S2). Shake-to-undo and the keyboard's undo key do
  nothing rather than undo behind the history's back.
- **Smart quotes:** the Mac forces them off ([I-0283]: they corrupted escapes). iOS sets `smartQuotesType = .no` for the
  same reason. Smart dashes are measured on the simulator, not assumed.

## 4a. C3 — undo/redo, structural edits, the cross-scene clipboard (S3a, [SP-222], 2026-11-18)

✅ Q2 (user, 2026-11-18): **moved** out of the Mac `Coordinator` into `ManuscriptStructure` (`Scrivi/Views/ManuscriptStructure.swift`),
as C1 and C2 were: the history's apply path (text steps, structural inverses, [I-0319]'s earlier-session question, [I-0302]'s
barrier, the branch question), `runStructuralEdit` and every edit on it (split, chapter split, merge, chapter merge, paste), and
the cross-scene copy / cut / paste with the structured clipboard. The run render's storage half is shared too
(`ManuscriptSceneSync.runFits` / `spliceRun`). ⚠️ **A change to any of these goes into the shared file, never into one host.**

Each host is a `ManuscriptStructureHost`: the caret, the scroll, the render, alerts and the pasteboard. On iOS:
- **Undo** (Q3): the view's `undoManager` runs the history, so ⌘Z / ⇧⌘Z, the Edit menu, the keyboard's undo key, the
  three-finger swipe and shake all reach it; what UITextView registers there is never used. ✅ [I-0435]: Undo and Redo buttons on the
  manuscript's bar call it too, at every width. They come first, before View; Close is always last (user, 2026-12-24).
  ⛔ They are ONE toolbar item: the folded Duo's side bar splits a group when the keyboard is up.
- **The cue** (SP-191 Q5): the view holds its input (`inputHeld`). ⛔ Not `isEditable = false`: on iOS that resigns first
  responder and the keyboard goes.
- **Structural edits** (Q3): the Mac's keys as key commands with priority over the system's ⌘⌫; the text's edit menu at the
  caret; the iPad menu bar's Scene and Chapter menus.
- **Redo at a branch** (Q4): an action sheet — a popover at the caret on the iPad, a sheet on the iPhone. The branch marks
  drawn in the text wait for S3b.

## 4b. C4 — Find, Format, the copy buffers, branch marks (S3b, [SP-223], 2026-11-18)

The same rule: the decision is shared, the host applies it.
- **Find** (Q1): UITextView's own find bar (`isFindInteractionEnabled`), but its session searches `ManuscriptTextSearcher`
  (`ManuscriptFind.swift`) over the shared `PresentedText` — the Mac's map, now built for both (`ManuscriptPresentedMap.swift`).
  A match is the view's own range of STORAGE. ⛔ UITextView's default session searches storage, markers and all.
- **Replace All**: `ManuscriptStructure.replaceAll` (moved from the Mac) — one undo step, computed off the main actor ([I-0333]).
- **Format** (Q4): `ManuscriptPresenter.formatStep` decides (an edit, a refusal, or the pending pair); the Mac and iOS views apply
  it. iOS gains the pending pair (typing into it, whitespace before it, ⌫ and leaving it). UIKit's ⌘B / ⌘I go to it.
- **Copy buffers** (Q2): `ManuscriptStructure.copyIntoBuffer` / `cutIntoBuffer` / `pasteFromBuffer` (moved from the Mac); on
  iOS the Mac's chords as key commands, the iPad's Edit menu, and a Buffers submenu in the edit menu.
- **Branch marks** (Q3): drawn by each host (the Mac's in AppKit, iOS's as `UIButton`s in the margin); a tap opens the chooser.
- **Go To** (Q5): the iPad menu bar's Scene, Chapter and Project menus, as the Mac; the toolbar's Go To stays on every platform.
- **The caret and the hints** (SP-223 live pass): the Mac's caret snap (`MarkdownEscapes.snapCaret` / `snapSelection` over
  `ManuscriptEditRules.runLookup`) and `ManuscriptPresenter.reveal`, called from `textViewDidChangeSelection`. ⛔ Missing since S1:
  ← / → stepped through the hidden `**`, and no marker was ever shown at the caret.
- **The iPad menu bar** (SP-223 live pass, user: *"make the iPad menus look like the … mac menus"*): the Mac's menus and order.
  ⚠️ iPadOS builds Edit ▸ Find, Format and View only when the scene asks for `TextEditingCommands`, `TextFormattingCommands` and
  `SidebarCommands`; without them ⌘F had no item and the `.textFormatting` / `.sidebar` groups had no menu.

## 5. Q1 — the shape

| Option | What | Verdict |
| ------ | ---- | ------- |
| (a) | A `UITextView` subclass that re-implements §2 and a slim iOS coordinator | ⛔ Two write paths that must stay byte-identical by hand: the EP-049 defect, built in |
| (b) | Make the whole `Coordinator` and text view compile on both, via typealiases | ⛔ Half of the Coordinator is geometry and AppKit UI; `#if` would land in most functions |
| **(c)** | **Move C1 and C2 into shared files; a new, thin `UITextView` host; the Mac host calls the same code** | ✅ **Recommended.** One write path. ⚠️ It edits the Mac's write path, which is guarded by the interop suite (325 tests, 55 of them driving `ManuscriptNSTextView`'s typing paths) and a Mac live pass |

## 6. Tests

[T-0635]'s iOS target runs the shared C1/C2 code on the iOS simulator: typed text stored escaped, Return a paragraph, a
divider never deleted, a heading refused, the scene text reaching the loader. The Mac's interop tests keep running the
same functions through `ManuscriptNSTextView`.

## 7. Measured while building it (2026-10-30)

- ⚠️ **UIKit does not ask `textView(_:shouldChangeTextIn:replacementText:)` for every `insertText` / `deleteBackward`.** The iOS
  overrides pass `ManuscriptEditRules.verdict` themselves before calling `super` (an escape pair was half-deleted otherwise).
- ⚠️ **`UITextView(usingTextLayoutManager:)` on a subclass left its stored properties uninitialised** (they read as nil — the
  pasteboard, the undo manager). `ManuscriptUITextView` has a designated `init()`; with no container it is TextKit 2.
- ⛔ **Never edit or move the caret inside `textView(_:shouldChangeTextIn:replacementText:)`** ([I-0437]): a slid word or a suggestion asks
  it from the keyboard's own queue, which then waits for itself and the app freezes. Answer first, edit right after.
- ⚠️ `disableUndoRegistration()` did not stop UITextView registering; the iOS view's undo manager refuses instead.

## 8. Panels, gestures and the toolbar (ruled 2026-10-31)

The user, 2026-10-31: the iPhone and Duo passes wait until the Navigator, Inspector and Timeline can be hidden, because
at compact width *"the display isn't good for anything but the Manuscript view."* The rulings below came from four questions,
and each one took the recommended option.

**Size classes** (Apple has no "expanded"; each axis is compact or regular). iPhone portrait is width compact; iPhone
landscape is width compact except Plus/Max; a full-screen iPad is regular/regular; a narrow iPad window is width compact.
The Duo simulator measured **466×678, width compact**, with the navigation controls on the right (2026-10-31). ⚠️ The layout branches on **horizontal size class only**, so a narrow iPad
window behaves like a phone.

| | Width compact | Width regular |
| - | - | - |
| **Layout** | One navigation stack: **Navigator → Manuscript → Inspector**, the Inspector a **pushed page** (G3), not the system sheet `.inspector` gives (Apple: *"adapt to a sheet in a horizontally compact size class"*). It opens on the Manuscript. | A two- or three-panel split: the Navigator sidebar, the Manuscript, and the Inspector as the `.inspector` trailing column (the Mac's shape). ⏳ Which one looks best is to be judged on the simulator. |
| **Swipe right** | Previous page (the system back swipe) | From the left edge: show the Navigator. Ending at the right edge: hide the Inspector. |
| **Swipe left** | Next page (custom: there is no system forward swipe) | From the right edge: show the Inspector. Ending at the left edge: hide the Navigator. |
| **Full-width swipe** | — | ✅ **G1**: the edge rules combine. A swipe right across the screen shows the Navigator and hides the Inspector; a swipe left across does the reverse. |
| **Timeline** | ✅ **G2**: a grabber strip above the bottom edge. Swiping up on it shows the Timeline and swiping down hides it. | same |

- ⚠️ **Why G2 is a grabber.** A one-finger vertical swipe scrolls the manuscript, and so does a two-finger one. The bottom edge
  is Home and the app switcher, and the top edge opens Notification Center and Control Center.
- ✅ **G4, the way without gestures:** the iPad menu bar's Project menu with ⇧⌘I / ⇧⌘T (⚠️ not the Mac's ⌥⌘, which collides with the menu iOS synthesizes, `ScriviApp.swift:531`), VoiceOver actions,
  and Show Inspector and Show Timeline in the toolbar's ⋯ menu. ⛔ No show/hide buttons on the toolbar. A gesture is never
  the only way (porting outline §4.7).
- **The toolbar** carries the Mac's buttons (`ProjectWindowManager.swift`: the Scene and Chapter groups, Worlds, Project
  Settings) at the **system's default placement**. It sits at the top on iPad and iPhone and down the right side on the Duo,
  wherever the system puts it. ⛔ There is no placement code ([SP-198] R3).

**Revised after the iPad live pass (user, 2026-10-31):**
- **iOS opens with the Navigator, Inspector and Timeline hidden**, so the writing surface comes first. Show/hide on iOS is
  kept for the session only and never written to `inspector-layout.json`, so an iPad never changes the Mac's layout.
- **G2 is now a tap.** Tapping the grabber toggles the Timeline; swiping up on it also raised the Dock and the app switcher.
- **Swipes count only when they start on the manuscript.** Over the Timeline they took its drag-to-scroll. ⚠️ At compact
  width this means no swipe from the Navigator page; tapping a scene goes to the Manuscript.
- The start edge zone is wider (44 pt), and a swipe can be slower or longer. Swipes often needed a second try.

*Last Updated: 2026-11-18 (§4a: C3 shared in S3a, [SP-222].)*

*Last Updated: 2026-10-31 (§8 revised after the iPad live pass.)*

*Last Updated: 2026-10-31 (§8: panels, gestures and the toolbar ruled.)*

*Last Updated: 2026-10-30 (Q1 ruled; §7 what the build measured.)*

*Last Updated: 2026-10-30 (v0.1 written for T-0632.)*
