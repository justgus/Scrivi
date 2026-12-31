include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
FetchContent_MakeAvailable(nlohmann_json)

# EP-048 / SP-165 (Q2, ruled 2026-10-07) — md4c, the Markdown parser behind
# MarkdownAnalyzer. Pinned like nlohmann/json. ⚠️ md4c's own CMake project is NOT
# added (SOURCE_SUBDIR names nothing): only md4c.c is compiled, straight into this
# static library, so libScriviCore.a stays the app's single link input. PRIVATE —
# md4c never appears in a public header.
FetchContent_Declare(
    md4c
    URL https://github.com/mity/md4c/archive/refs/tags/release-0.5.2.tar.gz
    URL_HASH SHA256=55d0111d48fb11883aaee91465e642b8b640775a4d6993c2d0e7a8092758ef21
    SOURCE_SUBDIR not-a-cmake-project
)
FetchContent_MakeAvailable(md4c)

# EP-054 / SP-205 (Q7, ruled 2026-11-06) — miniz, the zip reader and writer behind the project archive (and, later,
# .docx and ePub). The release's amalgamated miniz.c is compiled straight into this static library, as md4c is, so
# libScriviCore.a stays the app's single link input and no platform needs zlib. PRIVATE — never in a public header.
FetchContent_Declare(
    miniz
    URL https://github.com/richgel999/miniz/releases/download/3.0.2/miniz-3.0.2.zip
    URL_HASH SHA256=ada38db0b703a56d3dd6d57bf84a9c5d664921d870d8fea4db153979fb5332c5
    SOURCE_SUBDIR not-a-cmake-project
)
FetchContent_MakeAvailable(miniz)

# EP-054 S6b / SP-219 (SP-218 Q6, ruled 2026-11-14) — pugixml, the XML reader behind .docx import. Pinned like miniz; only
# pugixml.cpp is compiled, straight into this library. PRIVATE — never in a public header. It never expands a DTD's entities.
FetchContent_Declare(
    pugixml
    URL https://github.com/zeux/pugixml/releases/download/v1.14/pugixml-1.14.tar.gz
    URL_HASH SHA256=2f10e276870c64b1db6809050a75e11a897a8d7456c4be5c6b2e35a11168a015
    SOURCE_SUBDIR not-a-cmake-project
)
FetchContent_MakeAvailable(pugixml)
enable_language(C)

add_library(ScriviCore STATIC)

target_compile_features(ScriviCore PUBLIC cxx_std_23)

target_include_directories(ScriviCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_sources(ScriviCore
    PRIVATE
        src/public_api/ScriviCore.cpp
        src/public_api/scrivi_c_api.cpp
        src/public_api/ProjectLock.cpp
        src/public_api/WriteQueue.cpp
        src/identity/IdentityService.cpp
        src/identity/AuthorStore.cpp
        src/platform/SystemUUIDProvider.cpp
        src/project_package/ProjectCreator.cpp
        src/project_package/ProjectValidator.cpp
        src/project_package/ProjectOpener.cpp
        src/project_package/ProjectArchive.cpp
        src/manuscript/ManuscriptOrderResolver.cpp
        src/manuscript/ManuscriptExport.cpp
        src/manuscript/ManuscriptDocx.cpp
        src/manuscript/ManuscriptImport.cpp
        src/manuscript/ManuscriptRtf.cpp
        src/manuscript/ManuscriptScrivener.cpp
        src/manuscript/ManuscriptEpub.cpp
        src/manuscript/ProjectIndex.cpp
        src/manuscript/ChapterIndex.cpp
        src/manuscript/SceneIndex.cpp
        src/manuscript/ChapterCreator.cpp
        src/manuscript/ChapterDeleter.cpp
        src/manuscript/ChapterRenamer.cpp
        src/manuscript/ChapterReorderer.cpp
        src/manuscript/SceneCreator.cpp
        src/manuscript/SceneDeleter.cpp
        src/manuscript/SceneRenamer.cpp
        src/manuscript/SceneReorderer.cpp
        src/manuscript/ChapterMerger.cpp
        src/manuscript/SceneReader.cpp
        src/manuscript/SceneWriter.cpp
        src/manuscript/FragmentExtractor.cpp
        src/manuscript/Range.cpp            # EP-053 S1: scrivi.range.v1
        src/manuscript/RangeOperations.cpp  # EP-053 S1: range read / paste / cut
        src/manuscript/FragmentPaster.cpp
        src/manuscript/FragmentCutter.cpp
        src/workspace/WorkspaceStateService.cpp
        src/repair/RepairClassifier.cpp
        src/repair/ExternalChangeScanner.cpp
        src/repair/RepairDispatcher.cpp
        src/repair/RepairHandlers.cpp
        src/git/SystemGitProvider.cpp
        src/git/SnapshotService.cpp
        src/domain/IDs.cpp
        src/domain/Slug.cpp
        src/domain/TextStats.cpp
        src/platform/AppSupportLayout.cpp
        src/util/Process.cpp
        src/util/PathUtils.cpp
        src/util/OrderKey.cpp
        src/util/Json.cpp
        src/util/AtomicWrite.cpp
        src/util/Hash.cpp
        src/util/MarkdownStrip.cpp
        src/platform/LocalFileSystem.cpp
        src/schemas/ProjectJson.cpp
        src/schemas/ManuscriptMetaJson.cpp
        src/schemas/ChapterMetaJson.cpp
        src/schemas/SceneMetaJson.cpp
        src/schemas/ProjectMembersJson.cpp
        src/schemas/ProjectPersonasJson.cpp
        src/schemas/WorkspaceStateJson.cpp
        src/schemas/SnapshotMetadataJson.cpp
        src/schemas/RepairIssueJson.cpp
        src/schemas/ObjectJson.cpp
        src/schemas/WorldJson.cpp
        src/schemas/AssetMetaJson.cpp
        src/schemas/CommentJson.cpp
        src/schemas/TimelineMetaJson.cpp
        src/schemas/StoryStructureJson.cpp
        src/schemas/HistoricalEventJson.cpp
        src/schemas/ExternalTimelineJson.cpp
        src/objects/EndpointResolver.cpp
        src/objects/ObjectIndex.cpp
        src/objects/ObjectStore.cpp
        src/objects/RelationTypes.cpp
        src/objects/RelationshipStore.cpp
        src/worlds/WorldStore.cpp
        src/assets/AssetStore.cpp
        src/comments/CommentStore.cpp
        src/inbox/InboxStore.cpp
        src/history/HistoryService.cpp
        src/history/HistoryStore.cpp
        src/history/BufferStore.cpp
        src/history/CaptureSession.cpp
        src/markdown/MarkdownAnalyzer.cpp
        src/markdown/MarkdownText.cpp
        src/markdown/ReaderText.cpp         # EP-069 S6a (SP-289 Q2): the readable reader's drawn text, shared by both platforms
        src/markdown/Escapes.cpp
        src/markdown/Emphasis.cpp
        src/markdown/Editing.cpp
        src/keep/KeepStore.cpp            # EP-061 S1 (SP-245): the Keep
        src/keep/ProjectSummary.cpp
        src/keep/FolioConstruction.cpp
        src/keep/KeepOrganize.cpp
        src/keep/ArtworkGlyph.cpp          # EP-061 S5a (SP-250): the generated character
        src/keep/ArtworkStore.cpp          # EP-061 S5a (SP-250): the artwork and its History
        src/keep/KeepGround.cpp            # EP-061 S6a (SP-252): the Ground's base
        src/keep/KeepWeave.cpp             # EP-061 S6b (SP-253): the Weave's network
        src/hall/HallStore.cpp             # EP-063 S4 (SP-264): the Hall's arrangement
        src/hall/HallTree.cpp              # EP-063 S5a (SP-265): Yggdrasil and its season
        src/arcade/ArcadeDocuments.cpp     # EP-064 S1 (SP-267): what a collected document says of itself
        src/arcade/ArcadeCollections.cpp   # EP-064 S1 (SP-267): Collections, ops and inverses
        src/arcade/ArcadeArrangement.cpp   # EP-064 S2 (SP-268): arcade.json, the arches
        src/arcade/CollectionPackage.cpp   # EP-064 S4 (SP-270): the .inkwyncollection zip
        src/arcade/ArcadeMarks.cpp         # EP-064 S6 (SP-272): marks, ops and inverses
        src/arcade/ArcadeSky.cpp           # EP-064 S7 (SP-274): the sky — Sun, Moon, twilight, the key light
        src/arcade/GroupGeometry.cpp       # EP-069 S3 (SP-286): the Group presenter's geometry
        src/arcade/ArcadeSkyData.cpp       # EP-064 S7 (SP-274): GENERATED — places, stars, constellation lines
        src/trunk/Unicode.cpp              # EP-065 S2 (SP-295): NFC, case folding, words
        src/trunk/UnicodeTables.cpp        # EP-065 S2 (SP-295): GENERATED by tools/gen_unicode_tables.py
        src/trunk/Query.cpp                # EP-065 S2 (SP-295): the search grammar
        src/trunk/Replay.cpp               # EP-065 S2 (SP-295): passages and matches through the whole history
        src/trunk/WordIndex.cpp            # EP-065 S2 (SP-295): a work's word index
        src/trunk/Search.cpp               # EP-065 S2 (SP-295): a query over a work's whole history
        src/trunk/TrunkGround.cpp          # EP-065 S3 (SP-296): the Trunk's polygon Ground
        src/trunk/Mosaic.cpp               # EP-065 S6 (SP-300): a Mosaic's state and its acts
        src/trunk/Begin.cpp                # EP-065 S8 (SP-302): a new work from a Mosaic's order
        src/trunk/Follow.cpp               # EP-065 S7 (SP-301): a passage through its work's later edits
        src/trunk/Discover.cpp             # EP-065 S4 (SP-297): the Scriptorium's Discovery arrangement
        src/util/PositionClusters.cpp      # EP-064 S6 (SP-272): the shared clustering rule (timeline, side tabs)
        ${md4c_SOURCE_DIR}/src/md4c.c
        ${miniz_SOURCE_DIR}/miniz.c
        ${pugixml_SOURCE_DIR}/src/pugixml.cpp
)

target_include_directories(ScriviCore SYSTEM PRIVATE ${md4c_SOURCE_DIR}/src)
target_include_directories(ScriviCore SYSTEM PRIVATE ${miniz_SOURCE_DIR})
target_include_directories(ScriviCore SYSTEM PRIVATE ${pugixml_SOURCE_DIR}/src)
target_compile_definitions(ScriviCore PRIVATE PUGIXML_NO_XPATH)
# Only mz_* names: the zlib-compatible aliases could collide with a zlib a platform layer links (Qt on Linux).
target_compile_definitions(ScriviCore PRIVATE MINIZ_NO_ZLIB_COMPATIBLE_NAMES)

# Persistent SecureStore (SP-059 / AC4, per T-0058 trade study). On Linux the
# in-memory PrototypeSecureStore is replaced by EncryptedFileSecureStore
# (AES-256-GCM via OpenSSL 3), so the local identity survives process restart.
# Gated to Linux for now; Apple/Windows keep their current wiring. libssl-dev is
# in the Docker/CI apt lists.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(OpenSSL 3 REQUIRED)
    target_sources(ScriviCore PRIVATE src/platform/EncryptedFileSecureStore.cpp)
    target_compile_definitions(ScriviCore PRIVATE SCRIVI_HAS_ENCRYPTED_SECURE_STORE)
    target_link_libraries(ScriviCore PRIVATE OpenSSL::Crypto)
endif()

# [I-0216] (SP-151) — Apple's persistent SecureStore: the KEYCHAIN, via
# Security.framework's C API. ⚠️ Until this, Apple fell through to the in-memory
# PrototypeSecureStore and minted a NEW identity on every launch.
# ✅ `APPLE` covers macOS, iOS and visionOS. ⚠️ The app links the static lib, so each
# Xcode target must ALSO pass `-framework Security` (OTHER_LDFLAGS).
if(APPLE)
    target_sources(ScriviCore PRIVATE src/platform/KeychainSecureStore.cpp)
    target_compile_definitions(ScriviCore PRIVATE SCRIVI_HAS_KEYCHAIN_SECURE_STORE)
    target_link_libraries(ScriviCore PRIVATE "-framework Security" "-framework CoreFoundation")
endif()

# [I-0332] (a), ruled 2026-11-01: the JSON parser is compiled OPTIMISED even in a Debug build — every other file stays Debug.
# Opening the undo history parses its whole log, and nlohmann's lexer unoptimised was ~90% of a 1.35 s open on dumas
# (0.25 s optimised). ⚠️ Not on MSVC: its Debug runtime checks (/RTC1) cannot be combined with /O2.
if(NOT MSVC)
    set_source_files_properties(src/util/Json.cpp PROPERTIES COMPILE_OPTIONS "-O2")
endif()
# EP-066 SP-259 (T-0762): the Weave's crossings are found to the last bit alike on every platform — a crossing ON a thread's
# vertex (the lattice makes them common) is counted by whichever segment the rounding favours. ARM compilers fuse a*b+c into
# one FMA by default (Clang "on", GCC "fast"); Swift and x86 do not. ⚠️ No fusing here, so the Mac, Linux and CI find the same.
if(NOT MSVC)
    set_source_files_properties(src/keep/KeepWeave.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()

target_link_libraries(ScriviCore
    PRIVATE
        nlohmann_json::nlohmann_json
        $<$<PLATFORM_ID:Windows>:Shell32>
)

if(SCRIVI_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# T-0477 (EP-038 / SP-124) — drive-loss INSTRUMENTATION, not product code.
#
# ⚠️ Qt-FREE BY DESIGN: links ScriviCore alone, so it builds on a rig with no Qt
# configured. SP-124 §4 requires capturing what `scrivi_get_world_status`
# returns at each phase of a volume event — the core's verdict is the INPUT to
# T-0478 — and nothing else in the tree can produce it.
#
# Built with the core by default; -DSCRIVI_BUILD_TOOLS=OFF opts out.
option(SCRIVI_BUILD_TOOLS "Build ScriviCore instrumentation tools" ON)
if(SCRIVI_BUILD_TOOLS)
    add_executable(scrivi_world_probe tools/scrivi_world_probe.cpp)
    target_link_libraries(scrivi_world_probe PRIVATE ScriviCore)

    # SP-128 / T-0501 ([I-0195]) — builds a deliberately LARGE test project +
    # world so the live pass has a load that is genuinely slow. Qt-free, so it
    # runs anywhere the core builds (the macOS workstation included, which is
    # where a corpus is most conveniently generated before being copied to a
    # slow mount). ⚠️ NOT a test — it asserts nothing.
    add_executable(scrivi_make_test_world tools/scrivi_make_test_world.cpp)
    target_link_libraries(scrivi_make_test_world PRIVATE ScriviCore)

    # [I-0331] — copies a project and drives a LONG undo history into the copy through scrivi_*, so the history's open,
    # tree and undo can be measured on one a writer could have. ⚠️ NOT a test. Uses the core's internal Json wrapper.
    add_executable(scrivi_make_test_history tools/scrivi_make_test_history.cpp)
    target_link_libraries(scrivi_make_test_history PRIVATE ScriviCore)
    target_include_directories(scrivi_make_test_history PRIVATE src)

    # [SP-292] — times the history's open, the whole-history walk and text_at on a COPY of a project (EP-062 AC3).
    add_executable(scrivi_history_probe tools/scrivi_history_probe.cpp)
    target_link_libraries(scrivi_history_probe PRIVATE ScriviCore)
    target_include_directories(scrivi_history_probe PRIVATE src)
    # SP-295 Q9 (EP-065): times the Trunk index's build, searches and catch-up on a COPY — a measurement, not a test.
    add_executable(scrivi_trunk_probe tools/scrivi_trunk_probe.cpp)
    target_link_libraries(scrivi_trunk_probe PRIVATE ScriviCore)
    target_include_directories(scrivi_trunk_probe PRIVATE src)
    # SP-294 T-0901 (EP-065 Q5): the passage-identity spike — a measurement, not a test.
    add_executable(scrivi_passage_spike tools/scrivi_passage_spike.cpp)
    target_link_libraries(scrivi_passage_spike PRIVATE ScriviCore)
    target_include_directories(scrivi_passage_spike PRIVATE src tools)
endif()
