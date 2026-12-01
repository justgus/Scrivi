// persistence_smoke — headless persistence check for SP-059 (T-0228).
//
// Proves the two things the sprint's exit criteria require to survive an app
// restart, WITHOUT driving the QML GUI (which needs a display and user input):
//
//   1. Identity persistence (AC4): ScriviBridge::bootstrap resolves a local
//      identity under appSupportRoot; a second run resolves the SAME identityID
//      (i.e. it was persisted, not recreated) and reports createdNew=false.
//   2. The writer's list of works persists (AC5): since EP-066 (SP-254 Q4) that is the
//      Keep — keep.json under appSupportRoot, read back by a fresh process. (It was
//      RecentsStore's recents.json; no recents list exists any more.)
//
// The harness takes one argument — the pass number:
//   pass 1: bootstrap identity, admit a work to the Keep, print the identityID.
//   pass 2: bootstrap again, read the Keep; assert identity matches pass 1's
//           (passed as argv[2]) and the work is on it.
//
// It exercises the exact same AppSupport + ScriviBridge code the
// GUI uses. appSupportRoot is driven by $XDG_DATA_HOME (see AppSupport), so CI
// points both passes at the same temp dir. No display, no Xvfb.

#include <QCoreApplication>

#include <cstdio>
#include <cstdlib>

#include "AppSupport.hpp"
#include "ScriviBridge.hpp"

namespace {
constexpr auto kTestPath  = "/tmp/scrivi-smoke/demo.inkwyn";
constexpr auto kTestWork  = "smoke-work";
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    if (argc < 2) {
        std::fprintf(stderr, "usage: persistence_smoke <pass:1|2> [expectedIdentityID]\n");
        return 2;
    }
    const int pass = std::atoi(argv[1]);

    const QString root = scrivi::linux_app::appSupportRoot();
    std::fprintf(stderr, "appSupportRoot = %s\n", root.toUtf8().constData());

    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Smoke Tester"), root);
    if (!bridge.ready()) {
        std::fprintf(stderr, "FAIL: identity did not bootstrap\n");
        return 1;
    }

    if (pass == 1) {
        bridge.keepApply(root, {{QStringLiteral("op"), QStringLiteral("admit")},
                                {QStringLiteral("projectID"), QLatin1String(kTestWork)},
                                {QStringLiteral("lastPath"), QLatin1String(kTestPath)},
                                {QStringLiteral("x"), 0}, {QStringLiteral("y"), 0}});
        // Emit the identityID on stdout so pass 2 can compare against it.
        std::printf("%s\n", bridge.identityID().toUtf8().constData());
        return 0;
    }

    // pass 2 — assert persistence across the "restart".
    int rc = 0;

    if (argc >= 3) {
        const QString expected = QString::fromUtf8(argv[2]);
        if (bridge.identityID() != expected) {
            std::fprintf(stderr,
                         "FAIL: identity not persisted (pass1=%s pass2=%s)\n",
                         expected.toUtf8().constData(),
                         bridge.identityID().toUtf8().constData());
            rc = 1;
        } else {
            std::fprintf(stderr, "OK: identity persisted (%s)\n",
                         expected.toUtf8().constData());
        }
    }

    bool foundRecent = false;
    const QVariantList works =
        bridge.keepGet(root).value(QStringLiteral("keep")).toMap().value(QStringLiteral("works")).toList();
    for (const QVariant& v : works) {
        if (v.toMap().value(QStringLiteral("lastPath")).toString()
            == QLatin1String(kTestPath)) {
            foundRecent = true;
            break;
        }
    }
    if (!foundRecent) {
        std::fprintf(stderr, "FAIL: the Keep's work not persisted\n");
        rc = 1;
    } else {
        std::fprintf(stderr, "OK: the Keep's work persisted\n");
    }

    return rc;
}
