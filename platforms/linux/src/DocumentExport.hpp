#pragma once

// EP-068 S2 (SP-278 Q2): one export path for the manuscript, Export Work and Export Bibliography — the Mac's
// `AppEnvironment.exportDocument`. Only the core call differs: Markdown and HTML come back as text and are written here; a .docx
// or .epub the core writes itself to `destPath`; a PDF is the core's print page, paginated by `writeManuscriptPdf`.
// Header-only, as ManuscriptPdf.hpp: included by EditorShell.cpp and HallSurface.cpp, so no build target lists a new file.
// The caller chooses the path (its own dialog, or a smoke's hook) and says what an error means to the writer.

#include "AsyncCall.hpp"
#include "ManuscriptTypography.hpp"   // BundledFonts
#include "ManuscriptPdf.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QLocale>
#include <QPointer>
#include <QProgressDialog>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <functional>
#include <memory>

struct DocumentExport {
    QString format;           // markdown | html | docx | epub | pdf
    QString path;             // where — already chosen
    bool titlePage = true;    // a PDF's unnumbered first page (a chapter has none)
    // The core call for `options` (format, document, and for some formats defaultTypeface, destPath, language). Run OFF the UI
    // thread: it must touch no widget.
    std::function<QVariantMap(const QVariantMap& options)> make;
};

inline QString exportExtension(const QString& format) { return format == QLatin1String("markdown") ? QStringLiteral("md") : format; }

inline QString exportFilter(const QString& format)
{
    const auto tr = [](const char* s) { return QCoreApplication::translate("DocumentExport", s); };
    if (format == QLatin1String("pdf")) { return tr("PDF (*.pdf)"); }
    if (format == QLatin1String("epub")) { return tr("ePub (*.epub)"); }
    if (format == QLatin1String("docx")) { return tr("Word Document (*.docx)"); }
    if (format == QLatin1String("html")) { return tr("HTML (*.html)"); }
    return tr("Markdown (*.md)");
}

// Runs the export off the UI thread; `done(error)` runs on it — `error` empty when the file is written.
inline void exportDocument(QObject* context, const DocumentExport& x, std::function<void(const QString& error)> done)
{
    const bool toPdf = x.format == QLatin1String("pdf");
    QVariantMap options{{QStringLiteral("format"), toPdf ? QStringLiteral("html") : x.format},
                        {QStringLiteral("document"), toPdf ? QStringLiteral("print") : QStringLiteral("page")}};
    if (toPdf) { options.insert(QStringLiteral("defaultTypeface"), BundledFonts::manifest().defaultFace); }
    if (x.format == QLatin1String("docx") || x.format == QLatin1String("epub")) {
        options.insert(QStringLiteral("destPath"), x.path);
        options.insert(QStringLiteral("defaultTypeface"), BundledFonts::manifest().defaultFace);
        // SP-213 Q6: the system's preferred language (there is no project language).
        options.insert(QStringLiteral("language"), QLocale().uiLanguages().value(0, QStringLiteral("und")));
    }
    AsyncCall::run<QVariantMap>(
        context,
        [x, options, toPdf]() {
            QVariantMap r = x.make(options);
            if (toPdf && !r.contains(QStringLiteral("errorMessage"))) {
                const QString error = writeManuscriptPdf(r.value(QStringLiteral("text")).toString(), x.titlePage, x.path);
                if (!error.isEmpty()) { r.insert(QStringLiteral("errorMessage"), error); }
                else { r.insert(QStringLiteral("path"), x.path); }
            }
            return r;
        },
        [x, done](QVariantMap r) {
            if (r.contains(QStringLiteral("errorMessage"))) { return done(r.value(QStringLiteral("errorMessage")).toString()); }
            if (r.contains(QStringLiteral("path"))) { return done(QString()); }   // a .docx or .epub: the core wrote it; a PDF: above
            QFile file(x.path);   // boundary-ok: an export, the file the writer chose
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
                file.write(r.value(QStringLiteral("text")).toString().toUtf8()) < 0) {
                return done(file.errorString());
            }
            done(QString());
        },
        [done] { done(QCoreApplication::translate("DocumentExport", "it did not finish")); },
        0);
}

// SP-278 Q3: a progress dialog with no steps, shown only once the work has taken half a second; never modal. Call the returned
// function when the work is done (it closes the dialog, or stops it ever showing).
inline std::function<void()> progressAfterDelay(QWidget* parent, const QString& label)
{
    auto shown = std::make_shared<QPointer<QProgressDialog>>();
    auto over = std::make_shared<bool>(false);
    QTimer::singleShot(500, parent, [parent, label, shown, over] {
        if (*over) { return; }
        auto* p = new QProgressDialog(label, QString(), 0, 0, parent);
        p->setWindowModality(Qt::NonModal);
        p->setMinimumDuration(0);
        p->setAttribute(Qt::WA_DeleteOnClose);
        p->show();
        *shown = p;
    });
    return [shown, over] {
        *over = true;
        if (*shown) { (*shown)->close(); }
    };
}
