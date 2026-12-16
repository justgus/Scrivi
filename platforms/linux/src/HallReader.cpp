#include "HallReader.hpp"

#include "AsyncCall.hpp"
#include "HallSurface.hpp"
#include "ManuscriptLayout.hpp"
#include "ManuscriptPresenter.hpp"
#include "ManuscriptTypography.hpp"
#include "ReaderLinks.hpp"
#include "ScriviBridge.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QHash>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QSettings>
#include <QVBoxLayout>

namespace {

QHash<QString, QPointer<HallReader>>& openReaders()
{
    static QHash<QString, QPointer<HallReader>> readers;
    return readers;
}

QString placeKey(const QString& editionID) { return QStringLiteral("hall/readerPlace/") + editionID; }

// The edition's typography (the Mac's `ManuscriptTypography(Edition.Typography?)`): what the Tell recorded, else the defaults.
ManuscriptTypography typographyOf(const QVariantMap& edition)
{
    const QVariantMap t = edition.value(QStringLiteral("typography")).toMap();
    const ManuscriptTypography d;
    return ManuscriptTypography(t.value(QStringLiteral("typeface"), d.faceName).toString(),
                                t.value(QStringLiteral("textSize"), d.size).toDouble(),
                                t.contains(QStringLiteral("paragraphIndent"))
                                    ? ManuscriptTypography::indentFromName(t.value(QStringLiteral("paragraphIndent")).toString())
                                    : d.indent,
                                t.value(QStringLiteral("indentEm"), d.indentEm).toDouble());
}

} // namespace

void HallReader::open(const QString& appSupportRoot, const QString& editionID)
{
    if (HallReader* r = find(editionID)) {
        r->show();
        r->raise();
        r->activateWindow();
        return;
    }
    AsyncCall::run<QVariantMap>(qApp, [root = appSupportRoot, editionID] {
        ScriviBridge b;
        QVariantMap r = b.bibliographyGetEdition(root, editionID);
        r.insert(QStringLiteral("failed"), b.lastCallFailed());
        return r;
    }, [editionID](QVariantMap r) {
        if (r.value(QStringLiteral("failed")).toBool()) {
            QMessageBox::warning(nullptr, QObject::tr("Read this Work"),
                                 QObject::tr("This edition could not be read: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
            return;
        }
        if (find(editionID) != nullptr) { open({}, editionID); return; }   // opened twice while reading: one window
        auto* reader = new HallReader(r.value(QStringLiteral("edition")).toMap(), r.value(QStringLiteral("text")).toString());
        openReaders().insert(editionID, reader);
        reader->show();
        reader->restorePlace();
    }, {}, AsyncCall::kDefaultTimeoutMs);
}

HallReader* HallReader::find(const QString& editionID)
{
    return openReaders().value(editionID).data();
}

int HallReader::place(const QString& editionID)
{
    return std::max(QSettings().value(placeKey(editionID), 0).toInt(), 0);
}

void HallReader::setPlace(const QString& editionID, int position)
{
    QSettings().setValue(placeKey(editionID), std::max(position, 0));
}

HallReader::HallReader(const QVariantMap& edition, const QString& text)
    : QWidget(nullptr, Qt::Window), editionID_(edition.value(QStringLiteral("editionID")).toString()),
      drawnText_(ScriviBridge::readerText(text))
{
    setAttribute(Qt::WA_DeleteOnClose);
    // I-0410 (the Mac's window subtitle, T-0776): which edition this is, from the second on.
    const bool later = edition.value(QStringLiteral("editionNumber")).toInt() > 1;
    setWindowTitle(later ? HallSurface::titleOf(edition) + QStringLiteral(" — ") + HallSurface::ordinalEdition(edition)
                         : HallSurface::titleOf(edition));
    resize(720, 820);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // As the manuscript: a plain-text document laid out by `ManuscriptLayout` (line heights, indents), drawn by the presenter.
    doc_.setDocumentLayout(new ManuscriptLayout(&doc_));
    doc_.setPlainText(text);
    doc_.setUndoRedoEnabled(false);
    view_ = new QPlainTextEdit(this);
    view_->setObjectName(QStringLiteral("hallReaderText"));
    view_->setAccessibleName(tr("%1, the text").arg(HallSurface::titleOf(edition)));
    view_->setDocument(&doc_);
    view_->setReadOnly(true);
    view_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);   // arrows, Page Down
    view_->setFrameShape(QFrame::NoFrame);
    doc_.setDocumentMargin(40);   // a page's margin around the text
    layout->addWidget(view_);

    const ManuscriptTypography type = typographyOf(edition);
    view_->setFont(type.bodyFont());
    doc_.setDefaultFont(type.bodyFont());
    presenter_ = new ManuscriptPresenter(&ScriviBridge::analyzeMarkdown, this);
    presenter_->setHintsEnabled(false, 0, 0);   // a finished work: every marker hidden, whatever the caret
    presenter_->setParagraphs(type.indent, type.indentEm);
    presenter_->setReaderText(&drawnText_);   // SP-290 Q4: what the core draws, link syntax and anchors hidden
    presenter_->attach(&doc_);
    links_ = new ReaderLinks(view_, &drawnText_, [this](int at) { scrollTo(at); }, this);   // Q5: the Hall's reader follows links too

    remember_.setSingleShot(true);
    remember_.setInterval(400);
    connect(&remember_, &QTimer::timeout, this, [this] { setPlace(editionID_, topPosition()); });
    connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, &remember_, qOverload<>(&QTimer::start));
}

// ⚠️ `doc_` is a member, destroyed BEFORE the child widgets: the presenter (which detaches from it) and the view go first.
HallReader::~HallReader()
{
    delete presenter_;
    delete view_;
}

int HallReader::topPosition() const
{
    return view_->cursorForPosition(QPoint(0, 0)).position();
}

void HallReader::restorePlace()
{
    const int at = std::min(place(editionID_), doc_.characterCount() - 1);
    if (at <= 0) { return; }
    // ⚠️ After the presenter's first highlight (the next turn of the event loop), which changes every line's height.
    QTimer::singleShot(0, this, [this, at] { scrollTo(at); });
}

void HallReader::scrollTo(int at)
{
    // Scrolled to the end, then back until the place is visible: the place's line comes to rest at the top.
    view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());
    QTextCursor c(&doc_);
    c.setPosition(std::clamp(at, 0, std::max(doc_.characterCount() - 1, 0)));
    view_->setTextCursor(c);
    view_->ensureCursorVisible();
}

void HallReader::closeEvent(QCloseEvent* event)
{
    remember_.stop();
    setPlace(editionID_, topPosition());
    openReaders().remove(editionID_);   // closing: a reopen now makes a new window, never this dying one
    QWidget::closeEvent(event);
}
