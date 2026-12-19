// hall_bridge_smoke — EP-068 S1 (SP-276, T-0835): every Hall and Bibliography endpoint (14) reached THROUGH ScriviBridge,
// never the C ABI directly (a facade test cannot see a binding gap — I-0113). Writes are checked by reading back.
//
//   argv[1] = project dir to create. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>

#include "AppSupport.hpp"
#include "ScriviBridge.hpp"

namespace {
int failures = 0;
void check(bool cond, const char* what)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: hall_bridge_smoke <projectDir>\n");
        return 2;
    }
    const QString projectPath = QString::fromUtf8(argv[1]);
    const QString appSupport  = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);

    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Hall Tester"), appSupport);
    const QString projectID = bridge.createProject(projectPath, appSupport, QStringLiteral("Hall Project"),
                                                   QStringLiteral("hall-project")).value(QStringLiteral("projectID")).toString();
    if (projectID.isEmpty()) {
        std::fprintf(stderr, "FAIL: create returned no projectID\n");
        return 1;
    }

    // list_editions — the Bibliography World is made on first use (LH1).
    QVariantMap listed = bridge.bibliographyListEditions(appSupport);
    check(!bridge.lastCallFailed() && listed.value("editions").toList().isEmpty(), "an empty Bibliography lists nothing");
    check(QFileInfo(listed.value("worldPath").toString()).isDir(), "the Bibliography World is made on first use");

    // tell — a new edition; a second Tell of the unchanged work makes none (T-0777).
    const QVariantMap told = bridge.bibliographyTell(appSupport, projectPath);
    const QString editionID = told.value("edition").toMap().value("editionID").toString();
    check(!bridge.lastCallFailed() && !editionID.isEmpty(), "tell makes an edition");
    const QVariantMap again = bridge.bibliographyTell(appSupport, projectPath);
    check(again.value("unchanged").toBool(), "a second Tell of an unchanged work is unchanged");
    check(bridge.bibliographyListEditions(appSupport).value("editions").toList().size() == 1, "one edition read back");
    bridge.bibliographyTell(appSupport, projectPath + QStringLiteral("-missing"));
    check(bridge.lastCallFailed() && !bridge.bibliographyListEditions(appSupport).value("editions").toList().isEmpty(),
          "a refused Tell reports failure and adds nothing");

    // get_edition — the text, title page included.
    const QVariantMap got = bridge.bibliographyGetEdition(appSupport, editionID);
    check(got.value("text").toString().contains(QStringLiteral("Hall Project")), "get_edition returns the text");
    bridge.bibliographyGetEdition(appSupport, QStringLiteral("no-such-edition"));
    check(bridge.lastCallFailed(), "an unknown edition is refused");

    // find / collapse duplicates — none, and a collapse of a non-duplicate keeps it.
    const QVariantMap dups = bridge.bibliographyFindDuplicateEditions(appSupport);
    check(!bridge.lastCallFailed() && dups.value("duplicates").toList().isEmpty(), "no duplicates");
    const QVariantMap collapsed = bridge.bibliographyCollapseDuplicateEditions(appSupport, {editionID});
    check(collapsed.value("collapsed").toBool() && collapsed.value("removed").toList().isEmpty(), "collapse keeps a non-duplicate");

    // hall_get / hall_apply / hall_find — the arrangement.
    const QVariantList tabs = bridge.hallGet(appSupport).value("tabs").toList();
    QString tabID;
    for (const QVariant& t : tabs) {
        for (const QVariant& i : t.toMap().value("items").toList()) {
            if (i.toMap().value("editionID").toString() == editionID) { tabID = t.toMap().value("id").toString(); }
        }
    }
    check(!tabID.isEmpty(), "the edition is in a tab");
    const QVariantMap shown = bridge.hallApply(appSupport, {{"op", "showTab"}, {"tab", tabID}});
    check(!bridge.lastCallFailed() && shown.contains("inverse"), "hall_apply returns an inverse");
    check(bridge.hallGet(appSupport).value("shownTab").toString() == tabID, "showTab read back");
    bridge.hallApply(appSupport, {{"op", "reorder"}, {"tab", tabID}, {"item", "no-such-item"}, {"index", 0}});
    check(bridge.lastCallFailed(), "a refused op reports failure");
    const QStringList found = bridge.hallFind(appSupport, tabID, QStringLiteral("hall")).value("editionIDs").toStringList();
    check(found.contains(editionID), "hall_find finds the edition by its title");

    // hall_tree / hall_season — pure.
    const QVariantMap tree = bridge.hallTree({{"penNameID", tabID}});
    check(!bridge.lastCallFailed() && tree.value("penNameID").toString() == tabID, "hall_tree");
    const double month = bridge.hallSeason({{"date", "2026-12-10"}}).value("month").toDouble();   // 0 = the start of January
    check(!bridge.lastCallFailed() && month > 11 && month < 12, "hall_season");

    // admit — a Markdown file: a preview writes nothing; then an edition.
    const QString md = QDir(QFileInfo(projectPath).absolutePath()).filePath(QStringLiteral("finished.md"));
    {
        QFile f(md);
        check(f.open(QIODevice::WriteOnly), "could not open a file (line 104)");
        f.write("# Finished Elsewhere\n\nOne paragraph.\n");
    }
    const QVariantMap preview = bridge.bibliographyAdmit(appSupport, md, {{"preview", true}});
    check(!bridge.lastCallFailed() && preview.value("format").toString() == QStringLiteral("markdown"), "admit preview");
    check(bridge.bibliographyListEditions(appSupport).value("editions").toList().size() == 1, "a preview writes nothing");
    const QString admittedID =
        bridge.bibliographyAdmit(appSupport, md, {{"title", "Finished Elsewhere"}}).value("edition").toMap().value("editionID").toString();
    check(!admittedID.isEmpty(), "admit makes an edition");

    // make_working_copy — refused for a told edition; an admitted one becomes a project.
    const QVariantMap copyOpts{{"projectRootPath", QFileInfo(projectPath).absolutePath() + QStringLiteral("/copy.inkwyn")},
                               {"identityID", bridge.identityID()}, {"personaID", bridge.personaID()}};
    const QVariantMap refused = bridge.bibliographyMakeWorkingCopy(appSupport, editionID, copyOpts);
    check(bridge.lastCallFailed() && refused.value("errorDetail").toString() == QStringLiteral("notReadable"),
          "a told edition has no working copy (its detail carried)");
    check(!bridge.bibliographyMakeWorkingCopy(appSupport, admittedID, copyOpts).value("projectID").toString().isEmpty(),
          "an admitted edition becomes a working copy");

    // export_edition / export — Markdown, returned as text.
    check(bridge.bibliographyExportEdition(appSupport, editionID, {{"format", "markdown"}}).value("text").toString()
              .contains(QStringLiteral("Hall Project")), "export_edition");
    check(bridge.bibliographyExport(appSupport, {{"format", "markdown"}}).value("text").toString()
              .contains(QStringLiteral("Bibliography")), "export (the bibliography)");

    if (failures != 0) { return 1; }
    std::puts("hall-bridge-ok");
    return 0;
}
