# Scrivi — Linux Qt Widgets app (its QML retired in EP-066 / SP-254)
#
# Built only when -DSCRIVI_BUILD_LINUX=ON is passed to the root configure.
# Links the ScriviCore STATIC target from the parent build (no adapter — direct
# C ABI calls via scrivi.h, which ScriviCore exposes as a PUBLIC include).
#
# Toolchain pin (EP-020 Step-0, 2026-07-13): Ubuntu 24.04 LTS + Qt 6.4 (apt).
# See platforms/linux/README.md.

# Qt 6.4 is the pinned floor (Ubuntu 24.04 apt). Widgets is the whole UI: ✅ EP-066 (SP-254 Q2) retired the Landing QML,
# the app's last, so Quick, QuickWidgets and Qml are no longer needed.
# ⚠️ Test is needed by package_folder_smoke, which drives a REAL double-click
# (I-0185) — the pure-function checks all passed while the dialog still descended.
# ⚠️ Concurrent (I-0193/I-0195, SP-124): world and project reads MUST NOT run on
# the UI thread. Measured on the real rig 2026-09-08, a world on a dead cifs share
# blocked a single core call for 1m42s -- the app froze on an ordinary scene click
# and the writer's only escape was Force Quit.
#
# ⚠️ A QTimer cannot fix that: the UI thread is INSIDE a blocking read(), so no
# timer fires. Getting the call OFF the thread is what makes a timeout expressible
# at all -- the async move is the mechanism, not preparation for it.
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Test Concurrent Svg Pdf PdfWidgets WebEngineWidgets)   # Pdf: SP-284 Q2, the Arcade reads a PDF; PdfWidgets, WebEngineWidgets: SP-288 Q2, Q5, the Reader

# Qt's AUTOMOC etc. are enabled per-target below via qt_standard_project_setup.
qt_standard_project_setup(REQUIRES 6.4)

# ✅ EP-048 S5a ([SP-182] Q1): the bundled manuscript faces, COMPILED IN as a Qt resource (`:/fonts/…`). ⛔ The file list is
# READ from Resources/Fonts/fonts.json — THE one list (EP-047 P5a, shared with the Apple app) — never restated here. Each
# family's OFL.txt ships with it (EP-047 AC5). Re-configures when fonts.json changes.
set(SCRIVI_FONTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/Fonts")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SCRIVI_FONTS_DIR}/fonts.json")
file(READ "${SCRIVI_FONTS_DIR}/fonts.json" _scriviFontsJson)
set(SCRIVI_FONT_FILES "${SCRIVI_FONTS_DIR}/fonts.json")
string(JSON _scriviFaceCount LENGTH "${_scriviFontsJson}" faces)
math(EXPR _scriviFaceLast "${_scriviFaceCount} - 1")
foreach(_i RANGE ${_scriviFaceLast})
    string(JSON _folder GET "${_scriviFontsJson}" faces ${_i} folder)
    list(APPEND SCRIVI_FONT_FILES "${SCRIVI_FONTS_DIR}/${_folder}/OFL.txt")
    string(JSON _fileCount LENGTH "${_scriviFontsJson}" faces ${_i} files)
    math(EXPR _fileLast "${_fileCount} - 1")
    foreach(_j RANGE ${_fileLast})
        string(JSON _file GET "${_scriviFontsJson}" faces ${_i} files ${_j} file)
        list(APPEND SCRIVI_FONT_FILES "${SCRIVI_FONTS_DIR}/${_folder}/${_file}")
    endforeach()
endforeach()
function(scrivi_add_bundled_fonts target)
    # ⚠️ The resource NAME must be unique per target: BIG_RESOURCES writes `.qt/rcc/qrc_<name>.o` in this directory, and
    # two targets sharing a name collide ("already has a custom rule" — the rig's first configure, 2026-10-15).
    qt_add_resources(${target} "scrivi_bundled_fonts_${target}" PREFIX "/fonts" BASE "${SCRIVI_FONTS_DIR}" BIG_RESOURCES
                     FILES ${SCRIVI_FONT_FILES})
endfunction()

# SP-288 Q3: the Reader's script, shared with the Mac (`Resources/Reader/inkwyn-reader.js`). A name unique per target (see above).
set(SCRIVI_READER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/Reader")
function(scrivi_add_reader_script target)
    qt_add_resources(${target} "scrivi_reader_script_${target}" PREFIX "/reader" BASE "${SCRIVI_READER_DIR}"
                     FILES "${SCRIVI_READER_DIR}/inkwyn-reader.js")
endfunction()

qt_add_executable(scrivi_linux
    src/main.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    # SP-061 (EP-022): the Widgets host shell + native editor screen.
    # ⚠️ [SP-146] T-0560 — AppEnvironment.cpp is listed ONLY HERE, beside
    # ScriviWindow.cpp, while AppEnvironment.hpp is listed in every target.
    # ⛔ Its flushAllWindows() calls ScriviWindow::flushEditor(), so a smoke target
    # that compiles the .cpp WITHOUT ScriviWindow.cpp fails to LINK — measured, not
    # guessed: 2026-09-29 a blanket add broke persistence_smoke and lifecycle_smoke
    # with "undefined reference to ScriviWindow::flushEditor()".
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSky.cpp
    src/ArcadeSky.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ReaderLinks.cpp
    src/ReaderLinks.hpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/TrunkGround.cpp
    src/TrunkGround.hpp
    src/TrunkSearch.cpp
    src/HistoryGate.hpp
    src/Spyglass.cpp
    src/MosaicModel.cpp
    src/MosaicSurface.cpp
    src/MosaicPanels.cpp
    src/Spyglass.hpp
    src/MosaicModel.hpp
    src/MosaicSurface.hpp
    src/TrunkPage.cpp
    src/TrunkPage.hpp
    src/TrunkSurface.cpp
    src/TrunkSurface.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    # EP-026 S5 (SP-179): the one app-wide Buffers palette (AppEnvironment owns it).
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    # EP-043 / SP-145 — the session split (T-0551) + the open-project registry
    # (T-0552). ProjectSession is header-only (it holds state and does not act).
    # ⚠️ OpenProjectRegistry.cpp MUST accompany EditorShell.cpp in EVERY target:
    # `applyLoadedProject` calls `registerSession`, so a target that compiles the
    # shell without the registry fails to LINK. ⛔ Two smoke targets did exactly
    # that on the first build of this Sprint.
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    # SP-062 (EP-022): the editable writing surface with boundary integrity.
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    # SP-175 (EP-048 S3b): the Format menu — one builder, shared with format_smoke.
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    # SP-176 (EP-048 S4): Find over the presented text — the map (ManuscriptFind) and the bar + Edit ▸ Find (FindBar),
    # shared with find_smoke.
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-203 (EP-050 S4): Orca reads the page through the same map — shared with accessibility_smoke.
    src/ManuscriptAccessibility.cpp
    src/ManuscriptAccessibility.hpp
    # SP-067 (EP-023): the scene navigator with app-mediated drag-reorder.
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    # SP-078 (EP-024): the Scene Inspector side panel — data-backed by SP-125.
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    # SP-125 (EP-035): the object-kind scope partition, DERIVED from ScriviCore
    # (scrivi_list_object_kinds) and never restated in Qt.
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    # SP-126 (EP-035): inspector-layout.json read+write. ⚠️ PATCHES the document,
    # never reconstructs it — Linux does not model stackSort/defaultStacks/scenes
    # and must round-trip them untouched or the writer's Apple-side card layout
    # is silently deleted.
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    # SP-127 (EP-035 AC3): the Worlds surface — Manage Worlds + RELINK.
    # ⚠️ Closes `capability_without_surface` for worlds: addWorld / relinkWorld /
    # getWorldStatus / getWorldBinding were bridged with ZERO callers, so a
    # project whose world had MOVED could not be repaired from the app at all.
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    # Writer-facing WorldStatus phrasing, HOISTED out of SceneInspector when the
    # Worlds dialog became a second reader. ⚠️ Header-only and shared on purpose —
    # a second copy of the wording would rot silently (CLAUDE.md's derive rule).
    src/WorldStatusText.hpp
    # ⚠️ I-0186: secondary-text colours DERIVED from the live palette. Shared for
    # the same reason as the wording above — `palette(mid)` was used as a text
    # colour in BOTH surfaces and was invisible (1.07:1) in the real dark theme.
    src/ThemeColours.hpp
    # ⚠️ I-0185: a package-aware directory chooser. `.inkwyn`/`.inkwynworld` are
    # DIRECTORIES, so an ordinary picker walks INTO them. Shared by the Worlds
    # dialog and the Open Project path — ⚠️ NOT by "choose where to create".
    src/PackageFolderDialog.hpp
    # SP-079 (EP-025): the Timeline bottom strip (scene dots in story-time order).
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    # SP-080 (EP-025): the Time Delta Picker dialog (scene story-time placement).
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    # SP-081 (EP-025): built-in story-structure band presets.
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    # SP-082 (EP-025): the historical-event author/edit dialog.
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    # SP-082 (EP-025): the import epoch-offset dialog.
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux
    PRIVATE
        ScriviCore          # brings scrivi.h via its PUBLIC include dir
        Qt6::Widgets        # QFileDialog picker + QMainWindow/QPlainTextEdit shell
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent     # I-0193: world/project reads off the UI thread
)
scrivi_add_bundled_fonts(scrivi_linux)   # [SP-182]
# [SP-185] T-0612: export the app's symbols, so the diagnostic log's crash backtrace names functions, not only addresses.
set_property(TARGET scrivi_linux PROPERTY ENABLE_EXPORTS ON)

# --- The version ([T-0622]) -----------------------------------------------
#
# ✅ `1.0.<commits on HEAD> (<hash>[-dirty])`, read from git on EVERY build by `cmake/ScriviVersion.cmake` into a header
# in the BUILD tree (nothing generated is checked in; a commit cannot hold its own hash). The same numbers as Apple's.
#
# ⚠️ Two earlier attempts (2026-08-30) failed, and this shape avoids both:
#   1. A custom target that TOUCHED main.cpp trailed by one build: Ninja had planned the build before it ran. ✅ Here the
#      header is a declared BYPRODUCT, so Ninja re-checks it after the target runs and recompiles its includers in the
#      same build.
#   2. A custom COMMAND whose output already existed never re-ran, freezing the number. ✅ A custom TARGET runs on every
#      build; the script rewrites the header only when the numbers change.
# (The old route, a counter bumped and committed by `bump-build-stamp.sh`, is retired: git's count does its job.)
set(SCRIVI_VERSION_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/ScriviBuildStamp.hpp)
add_custom_target(scrivi_version ALL
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${SCRIVI_VERSION_HEADER}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriviVersion.cmake
    BYPRODUCTS ${SCRIVI_VERSION_HEADER}
    COMMENT "Scrivi version"
    VERBATIM)
add_dependencies(scrivi_linux scrivi_version)
target_include_directories(scrivi_linux PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_include_directories(scrivi_linux PRIVATE src)

# Match ScriviCore's C++ standard so the shared headers compile identically.
target_compile_features(scrivi_linux PRIVATE cxx_std_23)

# ── [T-0881]: the app's code, compiled ONCE ──────────────────────────────────────────────────────────────────────────────
# Every smoke below lists the app sources it needs, and each used to compile its own copy: 475 sources compiled 2,995 times,
# 95 % of a ~13 min build (ScriviBridge.cpp 52×). The library is the app's own list above, less main.cpp; the loop at the end
# of this file takes these files back out of every executable and links the library instead, so the lists below stay as
# they are (and still say which part of the app each smoke drives). No app source is compiled differently for any target.
# The fonts and the Reader script stay per target (scrivi_add_bundled_fonts / scrivi_add_reader_script), as before.
get_target_property(SCRIVI_APP_SOURCES scrivi_linux SOURCES)
list(REMOVE_ITEM SCRIVI_APP_SOURCES src/main.cpp)
add_library(scrivi_linux_app STATIC ${SCRIVI_APP_SOURCES})
target_link_libraries(scrivi_linux_app PUBLIC ScriviCore Qt6::Widgets Qt6::Pdf Qt6::PdfWidgets Qt6::WebEngineWidgets
                      Qt6::Concurrent scrivi_linux_glyphs)
target_include_directories(scrivi_linux_app PUBLIC src PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_features(scrivi_linux_app PUBLIC cxx_std_23)
add_dependencies(scrivi_linux_app scrivi_version)
# [SP-291] Q7: the acknowledgements, one text with the Mac's (Resources/About), compiled into the app's library.
qt_add_resources(scrivi_linux_app "scrivi_about" PREFIX "/about" BASE "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/About"
                 FILES "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/About/acknowledgements.md")

# session_store_smoke (EP-043 / SP-147, T-0565) — the SessionStore round-trip.
# ⚠️ SessionStore owns NO widgets, so this needs Core only: no Gui, no display.
# ✅ Driven by session_store_smoke.sh (two passes over one temp root — the
# "restart" case, proving the FILE carries the session, not process memory).
qt_add_executable(scrivi_linux_session_store_smoke
    tests/session_store_smoke.cpp
    src/SessionStore.cpp
    src/SessionStore.hpp
)

target_link_libraries(scrivi_linux_session_store_smoke
    PRIVATE
        Qt6::Core
)

target_include_directories(scrivi_linux_session_store_smoke PRIVATE src)
target_compile_features(scrivi_linux_session_store_smoke PRIVATE cxx_std_23)

# restore_guard_smoke (EP-043 / SP-147, T-0566/T-0567) — the R6 guard + AC4 skip.
# ⚠️ Asserts `AppEnvironment::projectsToRestore()` returns nothing under
# QT_QPA_PLATFORM=offscreen and SCRIVI_NO_RESTORE, and leaves session.ini
# BYTE-IDENTICAL (AC6). ✅ Core only: AppEnvironment's guard is header-inline.
# Driven by restore_guard_smoke.sh (three passes, the first a negative control).
qt_add_executable(scrivi_linux_restore_guard_smoke
    tests/restore_guard_smoke.cpp
    src/AppEnvironment.hpp
    src/OpenProjectRegistry.hpp
    src/ProjectWindowManager.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
)

target_link_libraries(scrivi_linux_restore_guard_smoke
    PRIVATE
        Qt6::Core
)

target_include_directories(scrivi_linux_restore_guard_smoke PRIVATE src)
target_compile_features(scrivi_linux_restore_guard_smoke PRIVATE cxx_std_23)

# --- Headless persistence smoke (SP-059 / T-0228) -------------------------
# A console (no-GUI) harness that exercises the same AppSupport + the Keep (recents until EP-066) +
# ScriviBridge code the app uses, proving identity (AC4) and recents (AC5)
# persist across a simulated restart. Driven by the persistence_smoke.sh script
# (two passes against one temp $XDG_DATA_HOME). Does not open a window — but links
# Widgets because ScriviBridge references QFileDialog (chooseFolder), unused here.
qt_add_executable(scrivi_linux_persistence_smoke
    tests/persistence_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_persistence_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_persistence_smoke PRIVATE src)
target_compile_features(scrivi_linux_persistence_smoke PRIVATE cxx_std_23)

# --- Headless full-loop lifecycle smoke (SP-060 / T-0233) -----------------
# Drives create → open (ready) → close → reopen-recent (and across a restart)
# through the same ScriviBridge code the app uses (the Keep, recents until EP-066). Driven by
# lifecycle_smoke.sh. Same link set as the persistence smoke (no window).
qt_add_executable(scrivi_linux_lifecycle_smoke
    tests/lifecycle_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_lifecycle_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_lifecycle_smoke PRIVATE src)
target_compile_features(scrivi_linux_lifecycle_smoke PRIVATE cxx_std_23)

# --- Headless scene-load smoke (SP-061 / T-0237, EP-022 AC1/AC2) -----------
# Builds a 3-scene fixture (distinct bodies via the C ABI), then replicates
# EditorShell::load's assembly — scrivi_open_project + scrivi_open_scene loop +
# SceneDocument::build — and asserts every body landed in the one QTextDocument at
# the offset the map records. Driven by scene_load_smoke.sh. Links Qt6::Gui for
# QTextDocument (offscreen platform via QT_QPA_PLATFORM=offscreen in the script).
qt_add_executable(scrivi_linux_scene_load_smoke
    tests/scene_load_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_load_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui            # QTextDocument / QTextCursor (SceneDocument)
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_scene_load_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_load_smoke PRIVATE cxx_std_23)

# --- Headless editable-map smoke (SP-062 / T-0238) -------------------------
# Pure SceneDocument logic (no project I/O): builds a 3-scene fixture and asserts
# the boundary classification (editable body vs. protected heading/separator) and
# the offset-map maintenance on insert + delete. Guards the edit-routing authority
# that keeps edits inside their owning scene. Driven by editor_map_smoke.sh.
qt_add_executable(scrivi_linux_editor_map_smoke
    tests/editor_map_smoke.cpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_editor_map_smoke
    PRIVATE
        Qt6::Core
        Qt6::Gui            # QTextDocument / QTextCursor (SceneDocument)
        Qt6::Widgets        # QPlainTextDocumentLayout (SceneDocument ctor)
)

target_include_directories(scrivi_linux_editor_map_smoke PRIVATE src)
target_compile_features(scrivi_linux_editor_map_smoke PRIVATE cxx_std_23)

# --- escape_smoke (EP-049 / SP-160, T-0586) — Linux writes Apple's manuscript format ---------------
# Drives the REAL ManuscriptEditor over a real SceneDocument through the SHARED corpus
# (ScriviCore/tests/fixtures/manuscript_format_corpus.json — the same cases Apple's interop suite runs).
# Driven by escape_smoke.sh (offscreen; no project on disk).
qt_add_executable(scrivi_linux_escape_smoke
    tests/escape_smoke.cpp
    # SP-175: the editor keeps edits BALANCED through ScriviCore (`scrivi_markdown_*`), so it needs the bridge.
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/ManuscriptEditor.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ThemeColours.hpp
)

target_link_libraries(scrivi_linux_escape_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_escape_smoke PRIVATE src)
target_compile_features(scrivi_linux_escape_smoke PRIVATE cxx_std_23)

# --- EP-048 S2 presenter smoke (SP-166 / T-0595) ----------------------------
# The Linux manuscript presenter, offscreen, against the REAL analyzer (ScriviCore through
# ScriviBridge::analyzeMarkdown): stored text untouched, hidden widths ~0, caret stops, reveal,
# atomic markers, scene edges, cost on a large document.
qt_add_executable(scrivi_linux_presenter_smoke
    tests/presenter_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/ManuscriptEditor.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ThemeColours.hpp
)

target_link_libraries(scrivi_linux_presenter_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_presenter_smoke PRIVATE src)
target_compile_features(scrivi_linux_presenter_smoke PRIVATE cxx_std_23)

# --- EP-048 S3b Format commands smoke (SP-175 / T-0602) -------------------------
# The Format menu and the balanced edits, offscreen, through the REAL dispatch: the shared Format-menu builder's
# QAction shortcuts (QTest key clicks), keyPressEvent, the mime paths — against ScriviCore's `scrivi_markdown_*`.
qt_add_executable(scrivi_linux_format_smoke
    tests/format_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/ManuscriptEditor.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ThemeColours.hpp
)

target_link_libraries(scrivi_linux_format_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks reach QAction shortcuts (sendEvent does not)
)

target_include_directories(scrivi_linux_format_smoke PRIVATE src)
target_compile_features(scrivi_linux_format_smoke PRIVATE cxx_std_23)

# --- Find smoke (SP-176 / T-0603, EP-048 S4) --------------------------------
# Find over the PRESENTED text, offscreen, through the REAL dispatch: the shared Edit ▸ Find builder's QAction shortcuts
# (QTest key clicks), the bar's own keys — against the presenter's at-rest hidden set. Also MEASURES the presented-text
# build and a search on a ~1.85 MB manuscript.
qt_add_executable(scrivi_linux_find_smoke
    tests/find_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/FindBar.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptEditor.hpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ThemeColours.hpp
)

target_link_libraries(scrivi_linux_find_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks reach QAction shortcuts (sendEvent does not)
)

target_include_directories(scrivi_linux_find_smoke PRIVATE src)
target_compile_features(scrivi_linux_find_smoke PRIVATE cxx_std_23)

# accessibility_smoke (EP-050 S4 / SP-203, T-0659) — what Orca is given: the page at rest, every member through one map,
# the caret both ways, Qt's events translated. Driven by accessibility_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_accessibility_smoke
    tests/accessibility_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptAccessibility.cpp
    src/ManuscriptAccessibility.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_accessibility_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test
)

target_include_directories(scrivi_linux_accessibility_smoke PRIVATE src)
target_compile_features(scrivi_linux_accessibility_smoke PRIVATE cxx_std_23)

# --- Headless per-scene save smoke (SP-062 / T-0239, EP-022 AC3) -----------
# Drives create → open → saveScene(new body) → reopen and asserts the new bytes
# came back (via open_scene and via the reopened activeScene) — proving
# scrivi_save_scene wrote the real .md through the same ScriviBridge::saveScene the
# editor's auto-save uses. Driven by scene_save_smoke.sh (no display).
qt_add_executable(scrivi_linux_scene_save_smoke
    tests/scene_save_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_scene_save_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_scene_save_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_save_smoke PRIVATE cxx_std_23)

# --- Headless in-editor create-scene smoke (SP-062 / T-0240, EP-022 AC3) ---
# Drives the ⌘↩ create path headlessly: bridge.createScene after the active scene
# (asserts it persists in order on reopen) + SceneDocument::insertSceneAfter (asserts
# the new empty scene splices into the map and later offsets shift). Needs Widgets
# for QApplication + QPlainTextDocumentLayout (SceneDocument). scene_create_smoke.sh.
qt_add_executable(scrivi_linux_scene_create_smoke
    tests/scene_create_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_create_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_scene_create_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_create_smoke PRIVATE cxx_std_23)

# --- Headless in-navigator delete smoke (SP-065 / T-0253, EP-023 AC1/AC2) ---
# Drives the navigator Delete path headlessly: builds a 4-scene/2-chapter fixture,
# splices scenes/chapters out of a SceneDocument via removeScene / removeChapter
# (asserts the offset map stays well-formed and survivors keep their bodies), then
# deletes via bridge.deleteScene / deleteChapter and asserts the removals persist on
# reopen. Needs Widgets for QApplication + QPlainTextDocumentLayout (SceneDocument).
# scene_delete_smoke.sh.
qt_add_executable(scrivi_linux_scene_delete_smoke
    tests/scene_delete_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_delete_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_scene_delete_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_delete_smoke PRIVATE cxx_std_23)

# --- Headless in-navigator rename smoke (SP-066 / T-0257, EP-023 AC3) -------
# Drives the navigator Rename path headlessly: builds a 2-chapter fixture, renames a
# scene + a chapter via bridge.renameScene / renameChapter (asserts the sidecar title
# round-trips on reopen, incl. blank→cleared), and applies the label/heading update to
# a SceneDocument (setSceneTitle: no document change; setChapterTitle: live heading
# rewrite via reflowBoundaryAt with the offset map staying well-formed). Needs Widgets
# for QApplication + QPlainTextDocumentLayout (SceneDocument). scene_rename_smoke.sh.
qt_add_executable(scrivi_linux_scene_rename_smoke
    tests/scene_rename_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_rename_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_scene_rename_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_rename_smoke PRIVATE cxx_std_23)

# --- Headless scene/chapter reorder smoke (SP-067 / T-0263, EP-023 AC4 + ---
# --- I-0063/I-0064) --------------------------------------------------------
# Builds a 5-scene/2-chapter fixture, splices scenes within + across chapters via
# SceneDocument::moveScene (offset map well-formed, bodies preserved, chapter-first
# re-promotion), persists a cross-chapter reorder via ScriviBridge::reorderScene
# (asserts the new order on reopen), replays the I-0064 chapter-split orchestration
# (create_chapter → reorder_chapter → reorder_scene followers → save head/tail) for the
# end-of-scene + mid-scene cases, and renumbers created "Chapter N" chapters (I-0063).
# Needs Widgets for QApplication + QPlainTextDocumentLayout (SceneDocument).
# scene_reorder_smoke.sh.
qt_add_executable(scrivi_linux_scene_reorder_smoke
    tests/scene_reorder_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_reorder_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_scene_reorder_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_reorder_smoke PRIVATE cxx_std_23)

# --- Headless chapter-reorder smoke (SP-073 / T-0296, EP-023 AC5) -----------
# Chapter drag-reorder as a container: SceneDocument::moveChapter block splice (map
# well-formed, bodies + member order preserved, no-op landings refused),
# ScriviBridge::reorderChapter persistence (reopen order + bodies), and the SP-073
# stale-path refresh — the reorder reslugs the chapter's folder, so a save must go
# through the refreshed paths (the I-0074/I-0079 class). Needs Widgets for
# QApplication + QPlainTextDocumentLayout (SceneDocument). chapter_reorder_smoke.sh.
qt_add_executable(scrivi_linux_chapter_reorder_smoke
    tests/chapter_reorder_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_chapter_reorder_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_chapter_reorder_smoke PRIVATE src)
target_compile_features(scrivi_linux_chapter_reorder_smoke PRIVATE cxx_std_23)

# --- Headless scene/chapter merge smoke (SP-076 / T-0306, EP-028 AC5/AC6/AC7; ✅ [SP-191] as range calls) --
# Builds a 5-scene/2-chapter fixture, then through the bridge: merges a scene into the previous same-chapter scene — a
# rangeCut of the break (the survivor holds both bodies, joined directly) — and undoes it; and merges a whole chapter into
# the previous one — a rangeRelabel (every scene relocated, nothing lost: the I-0083 fix; the emptied chapter removed) — and
# undoes it. Needs Widgets for QApplication. scene_merge_smoke.sh.
qt_add_executable(scrivi_linux_scene_merge_smoke
    tests/scene_merge_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
)

target_link_libraries(scrivi_linux_scene_merge_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_scene_merge_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_merge_smoke PRIVATE cxx_std_23)

# --- Headless timeline story-time smoke (SP-080 / T-0328, EP-025 AC3) ------
# Builds a 3-scene fixture, then through the bridge (the layer
# EditorShell::showTimeDeltaPicker calls): places a scene manually 2h after the
# previous scene's end (setSceneStoryTime source="manual") + re-persists the chain,
# asserts on reopen the manual gap persisted and later default scenes stayed on the
# chain, then resets to default and asserts it returns to the chain. The drag + picker
# QDialog UI is verified live over VNC; the endpoint + gap-chain math are headless here.
# timeline_story_time_smoke.sh (no display — QCoreApplication only).
qt_add_executable(scrivi_linux_timeline_story_time_smoke
    tests/timeline_story_time_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_timeline_story_time_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_timeline_story_time_smoke PRIVATE src)
target_compile_features(scrivi_linux_timeline_story_time_smoke PRIVATE cxx_std_23)

# --- Headless story-structure smoke (SP-081 / T-0332, EP-025 AC4) ----------
# Sets a built-in structure (three-act) + asserts it persisted on reopen; assigns a
# scene to a band + asserts the bandID persisted; re-proportions the bands
# (update_band_layout) + asserts the new proportions persisted; removes the structure +
# asserts the scene's band assignment is PRESERVED (the AC4 "remove keeps offsets +
# assignments" contract). The band painting + border/assignment drags are verified live
# over VNC; the layout + assignment persistence are headless here. story_structure_smoke.sh.
qt_add_executable(scrivi_linux_story_structure_smoke
    tests/story_structure_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
)

target_link_libraries(scrivi_linux_story_structure_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_story_structure_smoke PRIVATE src)
target_compile_features(scrivi_linux_story_structure_smoke PRIVATE cxx_std_23)

# --- Headless bridge-parity smoke (SP-121 / T-0464, EP-034) ----------------
# ⚠️ Every endpoint SP-121 bridged, exercised THROUGH ScriviBridge — never the C
# ABI directly. `feedback_boundary_tests_not_facade`: a facade test cannot see a
# boundary gap, which is exactly how I-0113 shipped green.
#
# ⚠️ This is SP-121's ONLY acceptance evidence (user-ruled 2026-08-24): no UI
# ships, so there is no live click-through. That signal is deferred to EP-035.
# bridge_parity_smoke.sh.
qt_add_executable(scrivi_linux_bridge_parity_smoke
    tests/bridge_parity_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_bridge_parity_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_bridge_parity_smoke PRIVATE src)
target_compile_features(scrivi_linux_bridge_parity_smoke PRIVATE cxx_std_23)

# --- keep_bridge_smoke (EP-066 S1 / SP-254, T-0741) — the Keep's 13 endpoints through the bridge ------------------------
qt_add_executable(scrivi_linux_keep_bridge_smoke
    tests/keep_bridge_smoke.cpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)
target_link_libraries(scrivi_linux_keep_bridge_smoke PRIVATE ScriviCore Qt6::Core Qt6::Gui Qt6::Widgets)
target_include_directories(scrivi_linux_keep_bridge_smoke PRIVATE src)
target_compile_features(scrivi_linux_keep_bridge_smoke PRIVATE cxx_std_23)

# --- hall_bridge_smoke (EP-068 S1 / SP-276, T-0835) — the Hall's and the Bibliography's 14 endpoints through the bridge -----
qt_add_executable(scrivi_linux_hall_bridge_smoke
    tests/hall_bridge_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)
target_link_libraries(scrivi_linux_hall_bridge_smoke PRIVATE ScriviCore Qt6::Core Qt6::Gui Qt6::Widgets)
target_include_directories(scrivi_linux_hall_bridge_smoke PRIVATE src)
target_compile_features(scrivi_linux_hall_bridge_smoke PRIVATE cxx_std_23)

# --- arcade_bridge_smoke (EP-069 S1 / SP-284, T-0860) — the Arcade's 26 endpoints through the bridge -----
qt_add_executable(scrivi_linux_arcade_bridge_smoke
    tests/arcade_bridge_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)
target_link_libraries(scrivi_linux_arcade_bridge_smoke PRIVATE ScriviCore Qt6::Core Qt6::Gui Qt6::Widgets)
target_include_directories(scrivi_linux_arcade_bridge_smoke PRIVATE src)
target_compile_features(scrivi_linux_arcade_bridge_smoke PRIVATE cxx_std_23)

# --- artwork_study (EP-066 S4 / SP-257, T-0754, Q1) — on demand, not a test: the study seeds drawn by KeepArtwork into
# <out>/linux-<name>.png, to sit beside the Mac's (ScriviInteropTests' artworkStudy). Run: scrivi_linux_artwork_study <out>.
qt_add_executable(scrivi_linux_artwork_study
    tests/artwork_study.cpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepGround.cpp
    src/TrunkGround.cpp
    src/TrunkGround.hpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)
target_link_libraries(scrivi_linux_artwork_study PRIVATE ScriviCore Qt6::Core Qt6::Gui Qt6::Widgets)
target_include_directories(scrivi_linux_artwork_study PRIVATE src)
target_compile_features(scrivi_linux_artwork_study PRIVATE cxx_std_23)

# --- frame_probe (I-0433 / SP-313 Q10) — on demand, not a test: what a whole frame of the Keep and of the Trunk costs.
qt_add_executable(scrivi_linux_frame_probe tests/frame_probe.cpp)
target_link_libraries(scrivi_linux_frame_probe PRIVATE scrivi_linux_app Qt6::Test)
scrivi_add_bundled_fonts(scrivi_linux_frame_probe)
scrivi_add_reader_script(scrivi_linux_frame_probe)

# --- inscription_study (EP-070 S8 / SP-313 Q9) — on demand, not a test: the inscriptions as <out>/<name>.png, beside the Mac's
# (docs/Sprints/SP-313-render-study). Run: scrivi_linux_inscription_study <out>.
qt_add_executable(scrivi_linux_inscription_study tests/inscription_study.cpp)
target_link_libraries(scrivi_linux_inscription_study PRIVATE scrivi_linux_app)
scrivi_add_bundled_fonts(scrivi_linux_inscription_study)
scrivi_add_reader_script(scrivi_linux_inscription_study)

# --- range_smoke (EP-053 S2a / SP-187, T-0615) — the range endpoints through the bridge ---------------
# scrivi_range_read / _paste / _cut reached THROUGH ScriviBridge; the delta decoded into RangeDelta; every write checked
# by reopening. Driven by range_smoke.sh (offscreen; no window).
qt_add_executable(scrivi_linux_range_smoke
    tests/range_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/RangeDelta.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_range_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_range_smoke PRIVATE src)
target_compile_features(scrivi_linux_range_smoke PRIVATE cxx_std_23)

# --- Headless timeline-events smoke (SP-082 / T-0344, EP-025 AC5) -----------
# Historical events + imported timelines + export through the bridge (the layer
# EditorShell's SP-082 slots call): create/update/delete a historical event (list
# round-trip); import a fixture .scrivi-timeline.json (stored, metadata, on-disk file);
# hide/show + update-offset persist; export yields a valid scrivi.externalTimeline.v1
# body carrying the surviving historical event; remove clears the list. The dot
# rendering + drag + dialogs are verified live over VNC; persistence is headless here.
# timeline_events_smoke.sh.
qt_add_executable(scrivi_linux_timeline_events_smoke
    tests/timeline_events_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_timeline_events_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_timeline_events_smoke PRIVATE src)
target_compile_features(scrivi_linux_timeline_events_smoke PRIVATE cxx_std_23)

# --- Headless clustering smoke (SP-084 / T-0349, EP-025 AC6b) ---------------
# Drives TimelinePanel's clustering pass directly (no mouse/paint) via its test hooks:
# co-located dots collapse into one aggregate of N; zooming in resolves them into
# singletons (zoom-resolve, FR-032); well-separated dots never cluster; a historical
# event co-located with scenes joins the aggregate. The aggregate paint + hover fan-out
# are verified live over VNC; the pass math is headless here. timeline_cluster_smoke.sh.
# Links the whole TimelinePanel (QtWidgets) — no ScriviBridge/ScriviCore.
qt_add_executable(scrivi_linux_timeline_cluster_smoke
    tests/timeline_cluster_smoke.cpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp       # [SP-289] Q8: the partition is the core's
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_timeline_cluster_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_timeline_cluster_smoke PRIVATE src)
target_compile_features(scrivi_linux_timeline_cluster_smoke PRIVATE cxx_std_23)

# --- Headless Scene Inspector read-path smoke (SP-125 / T-0480–T-0483) ------
# The Scene Inspector's read path through ScriviBridge + ObjectKindScope: the
# kind partition DERIVED from the core and matched kind-for-kind against its own
# answer (a restatement here would make the test itself occurrence nine); the
# unknown-kind fallback being world-scoped on purpose; the edge label and far
# endpoint's kind arriving ALREADY RESOLVED; and an EMPTY listing being
# distinguishable from a FAILED one, which is what lets the panel tell "no
# objects" from "could not read them" (T-0483, absence is never deletion).
# The panel's rendering, double-click and context menu are verified LIVE (AC9).
# scene_inspector_smoke.sh.
qt_add_executable(scrivi_linux_scene_inspector_smoke
    tests/scene_inspector_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_scene_inspector_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_scene_inspector_smoke PRIVATE src)
target_compile_features(scrivi_linux_scene_inspector_smoke PRIVATE cxx_std_23)

# --- Dumas world fixture (SP-128, T-0501, [I-0195]) -------------------------
# NOT a test — it asserts nothing. Builds a LARGE throwaway project + world so
# the [I-0195] live pass has a load that legitimately takes a long time.
# ⚠️ An artificial delay would prove only that a bar animates; it would not
# exercise the real cost (one openScene round trip PER SCENE over the mount).
# The setting is Alexandre Dumas' France (public domain — Dumas d. 1870).
# dumas_world_fixture.sh.
qt_add_executable(scrivi_linux_dumas_world_fixture
    tests/dumas_world_fixture.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_dumas_world_fixture
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_dumas_world_fixture PRIVATE src ${CMAKE_SOURCE_DIR}/ScriviCore/tools)
target_compile_features(scrivi_linux_dumas_world_fixture PRIVATE cxx_std_23)

# --- Open-progress smoke (SP-128, T-0500, [I-0195]) -------------------------
# Drives a REAL EditorShell::load() and asserts the progress it reports is
# DETERMINATE: the total arrives with the FIRST report (before the per-scene
# reads), never changes mid-load, never goes backwards, and ends exactly at the
# total. ⚠️ That is the arithmetic under SP-128 §2a's ruling -- a count, not an
# estimate. ⚠️ It does NOT cover responsiveness on a slow mount: Docker has no
# such mount, and that is T-0501's live pass.
# open_progress_smoke.sh.
qt_add_executable(scrivi_linux_open_progress_smoke
    tests/open_progress_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_open_progress_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

target_include_directories(scrivi_linux_open_progress_smoke PRIVATE src)
target_compile_features(scrivi_linux_open_progress_smoke PRIVATE cxx_std_23)

# --- Undo / redo smoke (SP-178 / T-0605, EP-026 S2) --------------------------
# A REAL EditorShell + real key events: one step per sentence, Ctrl+Z / Ctrl+Shift+Z (not Ctrl+Y), paste and cross-scene
# delete as one step, persistence + the session warning, a split's barrier and its reload keeping the same history.
# Driven by undo_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_undo_smoke
    tests/undo_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_undo_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks: the real dispatch, ShortcutOverride included
)

target_include_directories(scrivi_linux_undo_smoke PRIVATE src)
target_compile_features(scrivi_linux_undo_smoke PRIVATE cxx_std_23)

# --- Structured cut / copy / paste smoke (SP-180 / T-0607, EP-026 S4) ---------
# A REAL EditorShell + real key events: Ctrl+C / Ctrl+V across scene and chapter breaks rebuild them as ONE undo step; a
# selection is replaced; the copy buffers hold the structure; a history made on the Mac replays here.
# Driven by structured_paste_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_structured_paste_smoke
    tests/structured_paste_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_structured_paste_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks: the real dispatch, ShortcutOverride included
)

target_include_directories(scrivi_linux_structured_paste_smoke PRIVATE src)
target_compile_features(scrivi_linux_structured_paste_smoke PRIVATE cxx_std_23)

# --- structural_baseline_smoke (EP-053 S2a / SP-187, T-0615) — what each structural op costs today ------
# A real EditorShell: split, merge, chapter split and merge, copy, structured paste and its undo, each printing the
# baseline S2b removes (GUI-thread core calls, project loads, document builds). Same link set as structured_paste_smoke.
qt_add_executable(scrivi_linux_structural_baseline_smoke
    tests/structural_baseline_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_structural_baseline_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks: the real dispatch, ShortcutOverride included
)

target_include_directories(scrivi_linux_structural_baseline_smoke PRIVATE src)
target_compile_features(scrivi_linux_structural_baseline_smoke PRIVATE cxx_std_23)

# --- Replace / Replace All smoke (SP-181 / T-0608, EP-048 S4b) ----------------
# A REAL EditorShell + the find bar driven as the writer drives it: Replace types over the current match, Replace All runs
# off the GUI thread as ONE undo step and writes only the scenes holding a match. Driven by replace_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_replace_smoke
    tests/replace_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/EditorShell.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    # EP-026 S5 (SP-179): the copy buffers — EditorShell owns one per project.
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    # SP-145 — required by EditorShell::applyLoadedProject (registerSession).
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_replace_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test           # QTest key clicks: the real dispatch, ShortcutOverride included
)

target_include_directories(scrivi_linux_replace_smoke PRIVATE src)
target_compile_features(scrivi_linux_replace_smoke PRIVATE cxx_std_23)

# buffers_smoke (EP-026 S5 / SP-179, T-0606) — the copy buffers 1–9 on Linux, end to end.
# REAL project windows through AppEnvironment (the palette follows the FRONT project) + real key events: Ctrl+N copy,
# Ctrl+Shift+N paste, Alt+N cut, View ▸ Show Buffers, the palette's modifier-following button. Text read FROM DISK, slots
# through `scrivi_buffers_*` (the Mac's view). ⚠️ The app's own sources minus main.cpp — ScriviWindow needs them all.
# Driven by buffers_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_buffers_smoke
    tests/buffers_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_buffers_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test           # QTest key clicks: the real dispatch, ShortcutOverride included
)

target_include_directories(scrivi_linux_buffers_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_buffers_smoke scrivi_version)
target_compile_features(scrivi_linux_buffers_smoke PRIVATE cxx_std_23)

# background_wait_smoke (SP-181, [I-0304] / [I-0305]) — a failed save stays dirty; closing a window or quitting while a
# project's background writes run waits for them behind "Please wait — saving updates…". REAL project windows through
# AppEnvironment, Replace All through the find bar, text read FROM DISK. ⚠️ Must run as a NON-ROOT user (a read-only scene
# directory is how a save is made to fail). The app's own sources minus main.cpp, as buffers_smoke.
# Driven by background_wait_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_background_wait_smoke
    tests/background_wait_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_background_wait_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_background_wait_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_background_wait_smoke scrivi_version)
target_compile_features(scrivi_linux_background_wait_smoke PRIVATE cxx_std_23)

# settings_smoke (EP-048 S5a / SP-182, T-0609) — Linux's Project Settings dialog, the bundled typefaces and Markup Hints.
# REAL project windows through AppEnvironment, the dialog through the real menu, Ctrl+Shift+H through the real dispatch;
# every file claim read FROM DISK. The bundled faces compiled in, as the app has them. Driven by settings_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_settings_smoke
    tests/settings_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_settings_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_settings_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_settings_smoke scrivi_version)
target_compile_features(scrivi_linux_settings_smoke PRIVATE cxx_std_23)

# authorship_smoke (EP-058 S3 / SP-211, T-0672) — authorship on Linux: the bridge's five calls, the questions on open over a
# REAL project window, the menus and Project Settings ▸ Authors; the edit's author read FROM DISK. Driven by
# authorship_smoke.sh (offscreen). Built from settings_smoke's source list (the same window stack).
qt_add_executable(scrivi_linux_authorship_smoke
    tests/authorship_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_authorship_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_authorship_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_authorship_smoke scrivi_version)
target_compile_features(scrivi_linux_authorship_smoke PRIVATE cxx_std_23)

# keep_smoke (EP-066 S1 / SP-254, T-0742–T-0745) — the Keep window: the first admission, Folios and AT-SPI, destinations, what
# admits, form and the bar. Driven by keep_smoke.sh (offscreen). Built from authorship_smoke's source list.
qt_add_executable(scrivi_linux_keep_smoke
    tests/keep_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_keep_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_keep_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_keep_smoke scrivi_version)
target_compile_features(scrivi_linux_keep_smoke PRIVATE cxx_std_23)

# hall_smoke (EP-068 S1 / SP-276, T-0836–T-0839) — the Hall: the empty Hall, Tell this story…, tabs and covers and AT-SPI, Read
# this Work and its place, Return to Production…, the duplicates. Driven by hall_smoke.sh (offscreen). Built from keep_smoke's list.
qt_add_executable(scrivi_linux_hall_smoke
    tests/hall_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_hall_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_hall_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_hall_smoke scrivi_version)
target_compile_features(scrivi_linux_hall_smoke PRIVATE cxx_std_23)

# arcade_smoke (EP-069 S1 / SP-284, Q8) — the Arcade in the REAL Landing window: empty, Add a Work… (one file, a PDF read by
# Qt PDF, a folder into a new Collection), the arches and their plates, Get Info… saved with its History, the AT-SPI names.
qt_add_executable(scrivi_linux_arcade_smoke
    tests/arcade_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_arcade_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_arcade_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_arcade_smoke scrivi_version)
target_compile_features(scrivi_linux_arcade_smoke PRIVATE cxx_std_23)
# SP-289 Q9: the golden fixtures every platform marks the same (ScriviCore/tests/fixtures/reader).
target_compile_definitions(scrivi_linux_arcade_smoke PRIVATE SCRIVI_READER_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/../../ScriviCore/tests/fixtures/reader")

# arcade_reader_smoke (EP-069 S5 / SP-288, Q9) — the EPUB Reader on Qt WebEngine, offscreen: the book's own script never runs
# and ours does, nothing from the network, pages and the place, a fixed layout, Find… across chapters. Driven by
# arcade_reader_smoke.sh.
qt_add_executable(scrivi_linux_arcade_reader_smoke
    tests/arcade_reader_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_arcade_reader_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_arcade_reader_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_arcade_reader_smoke scrivi_version)
target_compile_features(scrivi_linux_arcade_reader_smoke PRIVATE cxx_std_23)
# SP-289 Q9: the golden fixtures every platform marks the same (ScriviCore/tests/fixtures/reader).
target_compile_definitions(scrivi_linux_arcade_reader_smoke PRIVATE SCRIVI_READER_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/../../ScriviCore/tests/fixtures/reader")

# branch_smoke (EP-026 S3 / SP-204, T-0662) — branching undo: the chooser on Ctrl+Shift+Z, the branch mark in the gutter, a
# branch written before the window opened, the History section, Undo History settings, the stale-branch purge. A REAL
# EditorShell, real keys, every text claim read FROM DISK. Driven by branch_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_branch_smoke
    tests/branch_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_branch_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_branch_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_branch_smoke scrivi_version)
target_compile_features(scrivi_linux_branch_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_settings_smoke)

# indent_smoke (EP-048 S5b / SP-183, T-0610) — the fixed line heights and first-line indent (`ManuscriptLayout`), with zero
# characters in the file, and [I-0351] (a repaint walked the whole document). REAL project windows through AppEnvironment;
# what is drawn read from the laid-out lines; every file claim FROM DISK. Driven by indent_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_indent_smoke
    tests/indent_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_indent_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_indent_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_indent_smoke scrivi_version)
target_compile_features(scrivi_linux_indent_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_indent_smoke)

# chapter_titles_smoke (EP-048 S5c / SP-184, T-0611) — Show chapter titles (on by default) and the divider that closes a
# chapter: painted colours read from the viewport, Orca's words from the presented page, files FROM DISK. Driven by
# chapter_titles_smoke.sh (offscreen). (Every structural edit with titles OFF is structural_baseline_smoke's second run.)
qt_add_executable(scrivi_linux_chapter_titles_smoke
    tests/chapter_titles_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_chapter_titles_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_chapter_titles_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_chapter_titles_smoke scrivi_version)
target_compile_features(scrivi_linux_chapter_titles_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_chapter_titles_smoke)

# navigator_search_smoke (EP-059 E / SP-230, T-0692 + T-0249) — untitled-scene names (the Mac's first-line rule), the six Go To
# commands, and the Navigator's search with the Mac's rules. Driven by navigator_search_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_navigator_search_smoke
    tests/navigator_search_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_navigator_search_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_navigator_search_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_navigator_search_smoke scrivi_version)
target_compile_features(scrivi_linux_navigator_search_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_navigator_search_smoke)

# world_warning_smoke (EP-059 D / SP-231, T-0497 + T-0693) — create a world from the Worlds dialog, Reconnect Worlds, the
# world-warning strip, and the Timeline's banner for a broken imported timeline. Driven by world_warning_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_world_warning_smoke
    tests/world_warning_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_world_warning_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_world_warning_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_world_warning_smoke scrivi_version)
target_compile_features(scrivi_linux_world_warning_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_world_warning_smoke)

# toolbar_smoke (EP-059 F1 / SP-232, T-0694) — the project window's toolbar: the Mac's items in its order, each the menus' own
# action, the overflow, View ▸ Show Toolbar, none on Landing. Driven by toolbar_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_toolbar_smoke
    tests/toolbar_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_toolbar_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_toolbar_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_toolbar_smoke scrivi_version)
target_compile_features(scrivi_linux_toolbar_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_toolbar_smoke)

# inspector_stack_smoke (EP-059 B5, B6, A7 / SP-233, T-0695, T-0491) — the Scene Inspector's Writing and Worldbuilding
# card stacks, read from and written to inspector-layout.json. Driven by inspector_stack_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_inspector_stack_smoke
    tests/inspector_stack_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_inspector_stack_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)

target_include_directories(scrivi_linux_inspector_stack_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_inspector_stack_smoke scrivi_version)
target_compile_features(scrivi_linux_inspector_stack_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_inspector_stack_smoke)

# inspector_objects_smoke (EP-059 A3–A6 / SP-234, T-0696) — the object verbs on a kind's card: Add…, New, rename,
# Remove from Scene, the unfinished-draft prompt, thumbnails. Driven by inspector_objects_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_inspector_objects_smoke
    tests/inspector_objects_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_inspector_objects_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)
target_include_directories(scrivi_linux_inspector_objects_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_inspector_objects_smoke scrivi_version)
target_compile_features(scrivi_linux_inspector_objects_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_inspector_objects_smoke)

# object_detail_smoke (EP-059 B1–B4 / SP-235, T-0697) — the object detail view: fields, Save / Undo Changes, the guarded
# close, the image, read-only and a world going away. Driven by object_detail_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_object_detail_smoke
    tests/object_detail_smoke.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
    src/AppEnvironment.cpp
    src/LandingWindow.cpp
    src/HallSurface.cpp
    src/HallArrange.cpp
    src/HallSurface.hpp
    src/HallTree.cpp
    src/HallTree.hpp
    src/HallGround.cpp
    src/HallGround.hpp
    src/ArcadeSurface.cpp
    src/GroupPresenter.cpp
    src/ArcadeArrange.cpp
    src/ArcadeSurface.hpp
    src/GroupPresenter.hpp
    src/ArcadeAdd.cpp
    src/ArcadeAdd.hpp
    src/ArcadeInfo.cpp
    src/ArcadeInfo.hpp
    src/ArcadeExchange.cpp
    src/ArcadeExchange.hpp
    src/ArcadeReader.cpp
    src/ArcadeReader.hpp
    src/ArcadeEpub.cpp
    src/ArcadeEpub.hpp
    src/HallTell.cpp
    src/HallTell.hpp
    src/HallReader.cpp
    src/HallReader.hpp
    src/KeepModel.cpp
    src/KeepGround.cpp
    src/KeepWeave.cpp
    src/KeepGround.hpp
    src/KeepSettings.cpp
    src/KeepSettings.hpp
    src/KeepModel.hpp
    src/KeepSurface.cpp
    src/KeepSurface.hpp
    src/KeptPictures.hpp
    src/KeepShelf.cpp
    src/KeepShelf.hpp
    src/KeepArtwork.cpp
    src/KeepArtwork.hpp
    src/KeepArtworkMenu.cpp
    src/KeepArtworkMenu.hpp
    src/BeginStoryDialog.cpp
    src/Inscription.cpp
    src/Inscription.hpp
    src/BeginStoryDialog.hpp
    src/LandingWindow.hpp
    src/ScriviWindow.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
    src/ProjectSettingsDialog.cpp
    src/ProjectSettingsDialog.hpp
    src/ScriviWindow.hpp
    src/BuffersPalette.cpp
    src/BuffersPalette.hpp
    src/EditorShell.cpp
    src/ManuscriptTypography.cpp
    src/ManuscriptTypography.hpp
    src/ProjectPreferences.cpp
    src/ProjectPreferences.hpp
    src/HistoryCapture.cpp
    src/HistoryCapture.hpp
    src/BufferService.cpp
    src/BufferService.hpp
    src/EditorShell.hpp
    src/ProjectSession.hpp
    src/OpenProjectRegistry.cpp
    src/OpenProjectRegistry.hpp
    src/SceneDocument.cpp
    src/SceneDocument.hpp
    src/ManuscriptLayout.cpp
    src/ManuscriptLayout.hpp
    src/ManuscriptEditor.cpp
    src/ManuscriptPresenter.cpp
    src/ManuscriptPresenter.hpp
    src/MarkdownAnalysis.hpp
    src/ManuscriptEditor.hpp
    src/ManuscriptEscapes.cpp
    src/ManuscriptEscapes.hpp
    src/FormatMenu.cpp
    src/FormatMenu.hpp
    src/FindBar.cpp
    src/FindBar.hpp
    src/ManuscriptFind.cpp
    src/ManuscriptFind.hpp
    src/NavigatorTree.cpp
    src/NavigatorTree.hpp
    src/SceneInspector.cpp
    src/ObjectDetailDialog.cpp
    src/ObjectDetailDialog.hpp
    src/RelationTypes.cpp
    src/RelationTypes.hpp
    src/HistorySection.cpp
    src/HistorySection.hpp
    src/SceneInspector.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/WorldsDialog.cpp
    src/WorldWarningStrip.cpp
    src/AuthorshipDialogs.cpp
    src/WorldsDialog.hpp
    src/WorldStatusText.hpp
    src/ThemeColours.hpp
    src/PackageFolderDialog.hpp
    src/TimelinePanel.cpp
    src/TimelinePanel.hpp
    src/TimeDeltaPicker.cpp
    src/TimeDeltaPicker.hpp
    src/StoryStructures.cpp
    src/StoryStructures.hpp
    src/HistoricalEventDialog.cpp
    src/HistoricalEventDialog.hpp
    src/EpochOffsetDialog.cpp
    src/EpochOffsetDialog.hpp
)

target_link_libraries(scrivi_linux_object_detail_smoke
    PRIVATE
        ScriviCore
        Qt6::Widgets
        Qt6::Pdf           # SP-284 Q2
        Qt6::PdfWidgets       # SP-288 Q5: the Reader's PDF
        Qt6::WebEngineWidgets  # SP-288 Q3: the Reader's EPUB
        Qt6::Concurrent
        Qt6::Test
)
target_include_directories(scrivi_linux_object_detail_smoke PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_dependencies(scrivi_linux_object_detail_smoke scrivi_version)
target_compile_features(scrivi_linux_object_detail_smoke PRIVATE cxx_std_23)
scrivi_add_bundled_fonts(scrivi_linux_object_detail_smoke)


# --- Live-pass fixture builder (SP-125, EP-035 AC9) -------------------------
# NOT a test — it asserts nothing. Builds a throwaway project whose first scene
# has objects of several kinds related to it, so the AC9 live click-through runs
# against real data instead of an empty panel (which would exercise only one of
# the four states T-0483 separates). The kinds come from ObjectKindScope, so this
# harness names none of them either.
qt_add_executable(scrivi_linux_inspector_fixture
    tests/inspector_fixture.cpp
    src/AppSupport.cpp
    src/AppSupport.hpp
    src/AppEnvironment.hpp
    src/SessionStore.cpp
    src/SessionStore.hpp
    src/ProjectWindowManager.hpp
    src/ObjectKindScope.cpp
    src/ObjectKindScope.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_inspector_fixture
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets
)

target_include_directories(scrivi_linux_inspector_fixture PRIVATE src)
target_compile_features(scrivi_linux_inspector_fixture PRIVATE cxx_std_23)

# --- Headless inspector-layout round-trip smoke (SP-126 / T-0486) -----------
# ⚠️ THE SPRINT'S DATA-LOSS TEST. `inspector-layout.json` is a SHARED, app-side
# schema that Apple already populates. Linux does not model stackSort,
# defaultStacks or per-scene stacks — so the store must PATCH the decoded
# document, never reconstruct it from a typed struct. This asserts an
# Apple-written layout survives a Linux write with every key intact, including
# keys this build has never heard of; plus unknown-tab degradation, missing-file
# defaults, and that a CORRUPT file is left untouched rather than overwritten.
# inspector_layout_smoke.sh.
# ⚠️ T-0537: this target gained ScriviBridge + ScriviCore. The store no longer
# opens `inspector-layout.json` itself — it goes through [SP-141]'s core endpoints
# — so the smoke needs a bootstrapped bridge to exercise it at all.
# ⛔ Its ASSERTIONS did not change: they were always about the SCHEMA's behaviour.
qt_add_executable(scrivi_linux_inspector_layout_smoke
    tests/inspector_layout_smoke.cpp
    src/InspectorLayoutStore.cpp
    src/InspectorLayoutStore.hpp
    src/ScriviBridge.cpp
    src/ScriviBridge.hpp
)

target_link_libraries(scrivi_linux_inspector_layout_smoke
    PRIVATE
        ScriviCore
        Qt6::Core
        Qt6::Widgets        # ScriviBridge references QFileDialog (link-only here)
)

target_include_directories(scrivi_linux_inspector_layout_smoke PRIVATE src)
target_compile_features(scrivi_linux_inspector_layout_smoke PRIVATE cxx_std_23)

# ⚠️ I-0184 — the Worlds row's PATH must be READABLE at the width the row gets.
# It elided against a hardcoded 360 px, ONCE, at construction: a narrow row showed
# little more than an ellipsis and widening the dialog never revealed more. The
# user reported the row as name+status only — the path was there and unreadable.
# ⚠️ A LAYOUT defect, so only laying the widget out at real widths catches it;
# the string was correct the whole time. worlds_path_smoke.sh.
qt_add_executable(scrivi_linux_worlds_path_smoke
    tests/worlds_path_smoke.cpp
)

target_link_libraries(scrivi_linux_worlds_path_smoke
    PRIVATE
        Qt6::Widgets
)

target_include_directories(scrivi_linux_worlds_path_smoke PRIVATE src)
target_compile_features(scrivi_linux_worlds_path_smoke PRIVATE cxx_std_23)

# ⚠️ I-0186 — secondary text must be LEGIBLE under a REAL theme. `palette(mid)`
# measured 1.07:1 in Yaru-dark and 1.03:1 in Yaru light; the world path was
# invisible in both. ⚠️ Qt's no-theme fallback renders those roles as readable
# greys, which is exactly why offscreen tests and screenshots missed it — so the
# wrapper forces the gtk3 platform theme. theme_contrast_smoke.sh.
qt_add_executable(scrivi_linux_theme_contrast_smoke
    tests/theme_contrast_smoke.cpp
)

target_link_libraries(scrivi_linux_theme_contrast_smoke
    PRIVATE
        Qt6::Widgets
)

target_include_directories(scrivi_linux_theme_contrast_smoke PRIVATE src)
target_compile_features(scrivi_linux_theme_contrast_smoke PRIVATE cxx_std_23)

# ⚠️ I-0185 — a package is a LEAF. `.inkwyn`/`.inkwynworld` are directories, so an
# ordinary picker walks into them and the writer lands in the package's plumbing.
# ⚠️ It still WORKED, which is why nothing caught it. package_folder_smoke.sh.
qt_add_executable(scrivi_linux_package_folder_smoke
    tests/package_folder_smoke.cpp
)

target_link_libraries(scrivi_linux_package_folder_smoke
    PRIVATE
        Qt6::Widgets
        # ⚠️ Qt6::Test is for QTest::mouseDClick — the smoke drives a REAL
        # double-click, because the pure-function checks all passed while the
        # dialog still descended.
        Qt6::Test
)

target_include_directories(scrivi_linux_package_folder_smoke PRIVATE src)
target_compile_features(scrivi_linux_package_folder_smoke PRIVATE cxx_std_23)

# --- Diagnostic log smoke (SP-185 / T-0612) -------------------------------------
# The log read back from the file: the watchdog reports a deliberate stall with what was running, the writer's typing is
# never written, two sessions are kept, and a real crash leaves its report. Driven by diagnostic_log_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_diagnostic_log_smoke
    tests/diagnostic_log_smoke.cpp
    src/DiagnosticLog.cpp
    src/DiagnosticLog.hpp
)

target_link_libraries(scrivi_linux_diagnostic_log_smoke
    PRIVATE
        Qt6::Widgets
        Qt6::Test
)

target_include_directories(scrivi_linux_diagnostic_log_smoke PRIVATE src)
target_compile_features(scrivi_linux_diagnostic_log_smoke PRIVATE cxx_std_23)
# Function names in the crash backtrace the smoke reads.
set_property(TARGET scrivi_linux_diagnostic_log_smoke PROPERTY ENABLE_EXPORTS ON)

# ── EP-060 SP-243: the Inkwyn glyphs ─────────────────────────────────────────────────────────────────────────────────────
# GlyphIcon draws the SVGs scripts/make-glyph-symbols.swift writes to resources/glyphs (the same drawings as the Apple
# symbols), bundled at :/glyphs/…, plus the app icon at :/icons/…. A static library, so the ~20 targets that restate the app's
# source list need no edit: every target compiling a glyph user is linked to it by the loop below, read from its own SOURCES.
file(GLOB SCRIVI_GLYPH_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/glyphs/*.svg")
add_library(scrivi_linux_glyphs STATIC src/GlyphIcon.cpp src/GlyphIcon.hpp)
target_link_libraries(scrivi_linux_glyphs PUBLIC Qt6::Gui Qt6::Widgets Qt6::Svg)
target_include_directories(scrivi_linux_glyphs PUBLIC src)
qt_add_resources(scrivi_linux_glyphs "scrivi_glyphs" PREFIX "/glyphs" BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources/glyphs"
                 FILES ${SCRIVI_GLYPH_FILES})
qt_add_resources(scrivi_linux_glyphs "scrivi_app_icon" PREFIX "/icons" BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
                 FILES "${CMAKE_CURRENT_SOURCE_DIR}/resources/inkwyn-256.png"
                       "${CMAKE_CURRENT_SOURCE_DIR}/resources/inkwyn-32.png")

# The sources that draw glyphs. ⚠️ A file that starts using GlyphIcon goes here, or its targets fail to LINK (loudly).
set(SCRIVI_GLYPH_USERS main.cpp ScriviWindow.cpp SceneInspector.cpp ObjectDetailDialog.cpp HistorySection.cpp
    EditorShell.cpp NavigatorTree.cpp LandingWindow.cpp WorldsDialog.cpp WorldWarningStrip.cpp glyph_smoke.cpp)
get_property(_scriviTargets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(_t IN LISTS _scriviTargets)
    if(_t STREQUAL "scrivi_linux_glyphs")
        continue()
    endif()
    get_target_property(_type ${_t} TYPE)
    if(NOT _type STREQUAL "EXECUTABLE")
        continue()
    endif()
    get_target_property(_srcs ${_t} SOURCES)
    foreach(_s IN LISTS _srcs)
        get_filename_component(_n "${_s}" NAME)
        if(_n IN_LIST SCRIVI_GLYPH_USERS)
            target_link_libraries(${_t} PRIVATE scrivi_linux_glyphs)
            break()
        endif()
    endforeach()
endforeach()

# glyph_smoke (EP-060 SP-243, T-0706) — every bundled glyph loads and draws; the palette tints it (light, dark, disabled); a tint
# wins; HiDPI renders at full pixels; the app icon is bundled. Driven by glyph_smoke.sh (offscreen).
qt_add_executable(scrivi_linux_glyph_smoke tests/glyph_smoke.cpp)
target_link_libraries(scrivi_linux_glyph_smoke PRIVATE scrivi_linux_glyphs Qt6::Widgets)
target_compile_features(scrivi_linux_glyph_smoke PRIVATE cxx_std_23)

# --- trunk_bridge_smoke (EP-070 S1 / SP-304, T-0939) — the Trunk's and Mosaics' 27 endpoints through the bridge -----
qt_add_executable(scrivi_linux_trunk_bridge_smoke tests/trunk_bridge_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_bridge_smoke PRIVATE scrivi_linux_app)

# --- trunk_smoke (EP-070 S1 / SP-304, T-0940–T-0942) — Set Aside and the Trunk through the real Landing window -----
qt_add_executable(scrivi_linux_trunk_smoke tests/trunk_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_versions_smoke (SP-314, T-0978, T-0980) — several versions of one work: one in the Keep, the others in the Trunk; the menu ---
qt_add_executable(scrivi_linux_trunk_versions_smoke tests/trunk_versions_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_versions_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_passages_smoke (EP-070 S2 / SP-305, T-0943–T-0946) — passages, scenes and chapters to the Trunk while writing ---
qt_add_executable(scrivi_linux_trunk_passages_smoke tests/trunk_passages_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_passages_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_search_smoke (EP-070 S3 / SP-307, T-0952–T-0955) — the search, its results, Discovery and World criteria -----
qt_add_executable(scrivi_linux_trunk_search_smoke tests/trunk_search_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_search_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_spyglass_smoke (EP-070 S4 / SP-308, T-0956–T-0958) — a work read as it stood, its revisions and branches, and coming back ---
qt_add_executable(scrivi_linux_trunk_spyglass_smoke tests/trunk_spyglass_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_spyglass_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_mosaic_smoke (EP-070 S5 / SP-309, T-0959–T-0963) — the writer's Mosaics: tabs, tiles, notes, connections, order, Undo ---
qt_add_executable(scrivi_linux_trunk_mosaic_smoke tests/trunk_mosaic_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_mosaic_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_follow_smoke (EP-070 S6 / SP-310, T-0964–T-0967) — a passage follows its work; World objects; tags and To Dos ---
qt_add_executable(scrivi_linux_trunk_follow_smoke tests/trunk_follow_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_follow_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- trunk_begin_smoke (EP-070 S7 / SP-311, T-0968–T-0970) — a story begun from a Mosaic, its ceremony, where a scene came from ---
qt_add_executable(scrivi_linux_trunk_begin_smoke tests/trunk_begin_smoke.cpp)
target_link_libraries(scrivi_linux_trunk_begin_smoke PRIVATE scrivi_linux_app Qt6::Test)

# --- inscription_smoke (EP-070 S8 / SP-313, T-0974–T-0976) — each place's invitation; what scrolls clear of it; the tabs' fade ---
qt_add_executable(scrivi_linux_inscription_smoke tests/inscription_smoke.cpp)
target_link_libraries(scrivi_linux_inscription_smoke PRIVATE scrivi_linux_app Qt6::Test)
target_compile_definitions(scrivi_linux_inscription_smoke PRIVATE SCRIVI_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/../../ScriviCore/tests/fixtures")
scrivi_add_bundled_fonts(scrivi_linux_inscription_smoke)

# SP-288 Q3: every target with the Arcade's Reader carries its script.
scrivi_add_reader_script(scrivi_linux_trunk_begin_smoke)
scrivi_add_reader_script(scrivi_linux_inscription_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_follow_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_mosaic_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_spyglass_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_search_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_passages_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_smoke)
scrivi_add_reader_script(scrivi_linux_trunk_versions_smoke)
scrivi_add_reader_script(scrivi_linux)
scrivi_add_reader_script(scrivi_linux_buffers_smoke)
scrivi_add_reader_script(scrivi_linux_background_wait_smoke)
scrivi_add_reader_script(scrivi_linux_settings_smoke)
scrivi_add_reader_script(scrivi_linux_authorship_smoke)
scrivi_add_reader_script(scrivi_linux_keep_smoke)
scrivi_add_reader_script(scrivi_linux_hall_smoke)
scrivi_add_reader_script(scrivi_linux_arcade_smoke)
scrivi_add_reader_script(scrivi_linux_branch_smoke)
scrivi_add_reader_script(scrivi_linux_indent_smoke)
scrivi_add_reader_script(scrivi_linux_chapter_titles_smoke)
scrivi_add_reader_script(scrivi_linux_navigator_search_smoke)
scrivi_add_reader_script(scrivi_linux_world_warning_smoke)
scrivi_add_reader_script(scrivi_linux_toolbar_smoke)
scrivi_add_reader_script(scrivi_linux_inspector_stack_smoke)
scrivi_add_reader_script(scrivi_linux_inspector_objects_smoke)
scrivi_add_reader_script(scrivi_linux_object_detail_smoke)
scrivi_add_reader_script(scrivi_linux_arcade_reader_smoke)

# [T-0881]: every executable that lists app sources gets them from scrivi_linux_app instead of compiling its own copy (see
# the library's definition, after the app target). Headers too: a Q_OBJECT header left in a target would be moc'd there again.
get_property(_scriviTargets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(_t IN LISTS _scriviTargets)
    get_target_property(_type ${_t} TYPE)
    if(NOT _type STREQUAL "EXECUTABLE")
        continue()
    endif()
    get_target_property(_srcs ${_t} SOURCES)
    set(_own ${_srcs})
    list(REMOVE_ITEM _own ${SCRIVI_APP_SOURCES})
    if(NOT _own STREQUAL _srcs)
        set_property(TARGET ${_t} PROPERTY SOURCES ${_own})
        target_link_libraries(${_t} PRIVATE scrivi_linux_app)
    endif()
endforeach()
