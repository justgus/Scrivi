include(FetchContent)

FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.6.0.tar.gz
    URL_HASH SHA256=485932259a75c7c6b72d4b874242c489ea5155d17efa345eb8cc72159f49f356
)

FetchContent_MakeAvailable(Catch2)

add_executable(ScriviCoreTests
    StrictMemoryCallsListener.cpp
    unit/ResultTests.cpp
    unit/IDTests.cpp
    unit/PathUtilsTests.cpp
    unit/PassageTrackerTests.cpp       # SP-294 T-0901: the passage-identity spike (tools/PassageTracker.hpp)
    unit/TrunkQueryTests.cpp           # SP-295 T-0902: Unicode and the search grammar
    integration/MosaicCApiTests.cpp    # SP-300 T-0921: Mosaics and their History
    integration/MosaicBeginTests.cpp   # SP-302 T-0930: a new work from a Mosaic's order
    integration/TrunkFollowTests.cpp   # SP-301 T-0926: a passage followed through its work's edits
    integration/TrunkSearchTests.cpp   # SP-295 T-0903/T-0904: the index and the search
    unit/SlugTests.cpp
    unit/TextStatsTests.cpp
    unit/MarkdownStripTests.cpp
    unit/MarkdownEditingCoreTests.cpp
    unit/JsonSchemaTests.cpp
    unit/HistoryServiceTests.cpp
    unit/LocalFileSystemTests.cpp
    unit/OrderKeyTests.cpp
    unit/ChapterIndexTests.cpp
    integration/GolemImportTool.cpp
    integration/AppSupportLayoutTests.cpp
    integration/AppSupportRootCApiTests.cpp
    integration/IdentityTests.cpp
    integration/CreateProjectTests.cpp
    integration/OpenProjectTests.cpp
    integration/OpenProjectReadAmplificationTests.cpp
    integration/StructuralOpIndexRebuildTests.cpp
    integration/AppleDoubleSidecarTests.cpp
    integration/SaveSceneTests.cpp
    integration/ExternalChangeTests.cpp
    integration/GitSnapshotTests.cpp
    integration/MvpLoopTests.cpp
    integration/ApplyRepairTests.cpp
    integration/ObjectCrudTests.cpp
    integration/ObjectCApiTests.cpp
    integration/InspectorLayoutCApiTests.cpp
    integration/ProjectConcurrencyCApiTests.cpp
    integration/ExpandedChaptersCApiTests.cpp
    integration/ObjectIndexRebuildTests.cpp
    integration/MarkdownEditingCApiTests.cpp
    integration/HistoricalEventTagsCApiTests.cpp
    integration/ObjectIndexTests.cpp
    integration/ProjectIndexTests.cpp
    integration/RelationshipTests.cpp
    integration/WorldTests.cpp
    integration/SceneNotesTests.cpp
    integration/AssetTests.cpp
    integration/ArchiveCApiTests.cpp            # EP-054 S1 (SP-205): the project archive through the C ABI
    integration/ManuscriptExportCApiTests.cpp   # EP-054 S3 (SP-207): Markdown and HTML export through the C ABI
    integration/ManuscriptImportCApiTests.cpp   # EP-054 S6a (SP-218): Markdown and plain-text import through the C ABI
    integration/AuthorshipCApiTests.cpp        # EP-058 S1 (SP-209): authors, writing as, world authors, pen names
    integration/BibliographyCApiTests.cpp      # EP-063 S1 (SP-260): the Bibliography World, editions, Tell
    integration/HallTreeCApiTests.cpp          # EP-063 S5a (SP-265): Yggdrasil and its season
    integration/ArcadeCApiTests.cpp            # EP-064 S1 (SP-267): the Arcade World, collected works, Collections
    integration/TrunkCApiTests.cpp             # EP-065 S1 (SP-294): the Trunk World and its entries
    integration/GroupGeometryCApiTests.cpp     # EP-069 S3 (SP-286): the Group presenter's geometry
    integration/ArcadeSkyCApiTests.cpp         # EP-064 S7 (SP-274): the sky against JPL Horizons
    integration/AssetCApiTests.cpp
    integration/CommentTests.cpp
    integration/InboxTests.cpp
    integration/MultiSceneTests.cpp
    integration/CreateSceneTests.cpp
    integration/DeleteSceneTests.cpp
    integration/MergeSceneTests.cpp
    integration/RenameSceneTests.cpp
    integration/ReorderTests.cpp
    integration/ChapterSlugCollisionTests.cpp
    integration/ChapterMigrationTests.cpp
    integration/SceneIdentityTests.cpp
    integration/SceneSplitRepro.cpp
    integration/TimelineTests.cpp
    integration/SearchableContentTests.cpp
    integration/HistoryCApiTests.cpp
    integration/CaptureCApiTests.cpp
    integration/BuffersCApiTests.cpp
    integration/MarkdownAnalyzerCApiTests.cpp
    integration/ReaderTextCApiTests.cpp      # EP-069 S6a (SP-289): scrivi_reader_text and the golden readable marks
    integration/ProjectSettingsCApiTests.cpp
    integration/ArtworkCApiTests.cpp       # EP-061 S5a (SP-250): the Folio's artwork
    integration/KeepCApiTests.cpp          # EP-061 S1 (SP-245): the Keep's core
    integration/FragmentExtractTests.cpp
    integration/RangeOperationBudgetTests.cpp   # EP-053 S1 (SP-186): the disk budget of a structural operation
    integration/RangeOperationCApiTests.cpp     # EP-053 S1 (SP-186): scrivi_range_* through the C ABI
    integration/WriteQueueCApiTests.cpp         # EP-052 S1 (SP-194): the per-project write queue through the C ABI
    integration/FragmentPasteTests.cpp
    integration/FragmentCutTests.cpp
    integration/EncryptedSecureStoreTests.cpp
    integration/KeychainSecureStoreTests.cpp
)

# SP-144 / [I-0231] — the read-amplification bounds live HERE, not in the test
# source, so that tightening one is a visible, reviewable change rather than an
# edit buried in an assertion.
#
# ⚠️ EVERY VALUE BELOW IS A POST-FIX MEASUREMENT PLUS STATED HEADROOM.
# ⛔ Raising one to make a test pass is the defect, not the fix — the Sprint
# requires a recorded REASON, not a quiet bump.
target_compile_definitions(ScriviCoreTests PRIVATE
    # MEASURED 2: `migrateScenes` reads a chapter sidecar, then REWRITES it when
    # it rebuilds the scenes[] cache, and the rewrite correctly invalidates the
    # cached copy — so the next pass re-reads the NEW bytes. ✅ That second read
    # is the repair working, not amplification. Was 8 before the fix.
    SCRIVI_AMP_MAX_READS_PER_FILE=3

    # MEASURED 1 across a 24-resolution sweep (12 edges x 2 endpoints x 1 bound
    # world). ⚠️ Was 25 — verified by reverting the fix, not assumed.
    SCRIVI_AMP_MAX_ABSENT_PROBES=2

    # MEASURED 1.71 calls/file small vs 1.56 large — per-file cost FALLS as the
    # manuscript grows. 1.25 leaves room for fixture noise while still failing
    # on any return of per-scene re-resolution, whose signature is a RISING
    # per-file cost ([I-0196]).
    SCRIVI_AMP_SCALING_TOLERANCE=1.25

    # SP-174: the Markdown editing parity fixture (MarkdownEditingCApiTests).
    SCRIVI_TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
)

# EncryptedFileSecureStore is Linux-only (SP-059 / AC4). Its symbols live in the
# ScriviCore static lib; the test TU needs the same compile define to enable its
# body (and pulls OpenSSL headers transitively via the store header).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(ScriviCoreTests PRIVATE SCRIVI_HAS_ENCRYPTED_SECURE_STORE)
    find_package(OpenSSL 3 REQUIRED)
    target_link_libraries(ScriviCoreTests PRIVATE OpenSSL::Crypto)
endif()

# [I-0216] — KeychainSecureStore is Apple-only; same pattern as the Linux store above.
if(APPLE)
    target_compile_definitions(ScriviCoreTests PRIVATE SCRIVI_HAS_KEYCHAIN_SECURE_STORE)
endif()

target_include_directories(ScriviCoreTests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/ScriviCore/src
        ${CMAKE_SOURCE_DIR}/ScriviCore/tools   # SP-294: the spike's PassageTracker.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ScriviCoreTests
    PRIVATE
        ScriviCore
        Catch2::Catch2WithMain
)

# On MSVC: compile source as UTF-8 so em-dash literals in test names survive.
# On Windows at runtime: set the process code page to UTF-8 so CTest name
# matching works correctly with non-ASCII test names.
if(MSVC)
    target_compile_options(ScriviCoreTests PRIVATE /utf-8)
    target_compile_options(ScriviCore PRIVATE /utf-8)
    # Embed UTF-8 active code page manifest so non-ASCII test names survive
    # CTest's PRE_TEST subprocess launch on Windows.
    target_sources(ScriviCoreTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/utf8.manifest)
endif()

# EP-054 S1: ArchiveCApiTests builds hostile zips with miniz, which ScriviCore compiles in.
target_include_directories(ScriviCoreTests SYSTEM PRIVATE ${miniz_SOURCE_DIR})
target_compile_definitions(ScriviCoreTests PRIVATE MINIZ_NO_ZLIB_COMPATIBLE_NAMES)

include(CTest)
include(Catch)
# DISCOVERY_MODE PRE_TEST defers test enumeration to run time — required for
# the Xcode generator, which sandboxes post-build scripts and kills the
# subprocess that BUILD_TIME mode tries to launch.
catch_discover_tests(ScriviCoreTests DISCOVERY_MODE PRE_TEST)

# SP-173 / I-0285 (D1): every project endpoint runs under its project's lock — a source check, so a NEW endpoint cannot ship
# unlocked. Needs bash + python3 (present on the macOS and Linux build hosts).
add_test(NAME AbiProjectGuards
         COMMAND bash "${CMAKE_SOURCE_DIR}/scripts/check-abi-project-guards.sh")
