#include "LastFolder.hpp"
#include "KeepArtworkMenu.hpp"

#include "KeepModel.hpp"

#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QCoreApplication>

#include <algorithm>

namespace KeepArtworkMenu {

namespace {

QString tr(const char* s) { return QCoreApplication::translate("KeepArtworkMenu", s); }

QString kindOf(const QString& mode, const QString& style)
{
    if (mode == QLatin1String("cover")) { return tr("Cover image"); }
    if (mode == QLatin1String("design")) { return tr("Generated design"); }
    if (style == QLatin1String("kanji")) { return tr("Kanji glyph"); }
    if (style == QLatin1String("rune")) { return tr("Rune glyph"); }
    if (style == QLatin1String("mixed")) { return tr("Mixed glyph"); }
    return tr("Glyph");
}

QString when(const QString& iso)
{
    const QDateTime t = QDateTime::fromString(iso, Qt::ISODateWithMs).isValid() ? QDateTime::fromString(iso, Qt::ISODateWithMs)
                                                                                 : QDateTime::fromString(iso, Qt::ISODate);
    return t.isValid() ? QLocale().toString(t.toLocalTime(), QLocale::ShortFormat) : iso;
}

// The cover's preview: the image filling the Folio's mature 2:3 shape, aspect-fill, dragged to choose what is cut.
class CoverPreview : public QWidget
{
public:
    static constexpr int kW = 200, kH = 300;
    QImage  image;
    QPointF focus{0.5, 0.5};

    explicit CoverPreview(QWidget* parent) : QWidget(parent)
    {
        setFixedSize(kW, kH);
        setAccessibleName(tr("No cover chosen"));
    }
    void setImage(const QImage& i)
    {
        image = i;
        focus = {0.5, 0.5};
        setAccessibleName(tr("The cover, as the Folio shows it"));
        update();
    }

protected:
    [[nodiscard]] QSizeF drawn() const
    {
        const double k = std::max(double(kW) / image.width(), double(kH) / image.height());
        return {image.width() * k, image.height() * k};
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
        QColor empty = palette().color(QPalette::WindowText);
        empty.setAlphaF(0.12);
        g.fillPath(frame, empty);
        if (!image.isNull()) {
            const QSizeF d = drawn();
            g.save();
            g.setClipPath(frame);
            g.setRenderHint(QPainter::SmoothPixmapTransform);
            g.drawImage(QRectF(-(d.width() - kW) * focus.x(), -(d.height() - kH) * focus.y(), d.width(), d.height()), image);
            g.restore();
        }
        QColor edge = palette().color(QPalette::WindowText);
        edge.setAlphaF(0.5);
        g.strokePath(frame, QPen(edge, 1));
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        pressAt_ = e->position();
        pressFocus_ = focus;
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (image.isNull() || !(e->buttons() & Qt::LeftButton)) { return; }
        const QSizeF d = drawn();
        const double ox = std::max(d.width() - kW, 1.0), oy = std::max(d.height() - kH, 1.0);
        const QPointF t = e->position() - pressAt_;
        focus = {std::clamp(pressFocus_.x() - t.x() / ox, 0.0, 1.0), std::clamp(pressFocus_.y() - t.y() / oy, 0.0, 1.0)};
        update();
    }

private:
    QPointF pressAt_, pressFocus_;
};

// K24 / R2-Q2: every committed design, newest first; Use This Design commits a copy as a new entry and the list is read again.
class HistoryDialog : public QDialog
{
public:
    HistoryDialog(KeepModel* model, QString id, QWidget* parent) : QDialog(parent), model_(model), id_(std::move(id))
    {
        setWindowTitle(tr("Folio Artwork History"));
        setMinimumSize(420, 380);
        auto* layout = new QVBoxLayout(this);
        auto* heading = new QLabel(tr("Folio Artwork History"), this);
        QFont hf = heading->font();
        hf.setPointSizeF(hf.pointSizeF() * 1.4);
        hf.setWeight(QFont::DemiBold);
        heading->setFont(hf);
        layout->addWidget(heading);
        scroll_ = new QScrollArea(this);
        scroll_->setWidgetResizable(true);
        scroll_->setFrameShape(QFrame::NoFrame);
        layout->addWidget(scroll_, 1);
        status_ = new QLabel(tr("Reading…"), this);
        layout->addWidget(status_);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("Done"));
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        layout->addWidget(buttons);
    }

    void read()
    {
        const QPointer<HistoryDialog> self(this);
        model_->readArtworkHistory(id_, [self](QVariantMap history, QHash<QString, QImage> images) {
            if (self) { self->fill(history, images); }
        });
    }

private:
    void fill(const QVariantMap& history, const QHash<QString, QImage>& images)
    {
        const QVariantList entries = history.value("entries").toList();
        if (entries.isEmpty()) {
            status_->setText(tr("The History could not be read."));
            return;
        }
        status_->hide();
        const QString current = history.value("current").toString();
        auto* grid = new QWidget;
        auto* g = new QGridLayout(grid);
        g->setSpacing(12);
        int n = 0;
        for (auto it = entries.crbegin(); it != entries.crend(); ++it, ++n) {   // newest first
            const QVariantMap e = it->toMap();
            const QString entryID = e.value("entryID").toString();
            const bool isCurrent = entryID == current;
            auto* cell = new QWidget(grid);
            auto* v = new QVBoxLayout(cell);
            v->setContentsMargins(0, 0, 0, 0);
            auto* picture = new QLabel(cell);
            picture->setFixedSize(126, 126);
            picture->setAlignment(Qt::AlignCenter);
            picture->setPixmap(QPixmap::fromImage(images.value(entryID).scaled(120, 120, Qt::KeepAspectRatioByExpanding,
                                                                               Qt::SmoothTransformation).copy(0, 0, 120, 120)));
            picture->setStyleSheet(isCurrent ? QStringLiteral("border: 3px solid palette(highlight); border-radius: 6px;")
                                             : QStringLiteral("border: 3px solid transparent;"));
            const QString kind = kindOf(e.value("mode").toString(), e.value("design").toMap().value("style").toString());
            const QString date = when(e.value("committedAt").toString());
            picture->setAccessibleName(isCurrent ? tr("%1, %2, current").arg(kind, date) : tr("%1, %2").arg(kind, date));
            v->addWidget(picture, 0, Qt::AlignHCenter);
            auto* label = new QLabel(date, cell);
            label->setAlignment(Qt::AlignHCenter);
            v->addWidget(label);
            if (isCurrent) {
                auto* cur = new QLabel(tr("Current"), cell);
                QFont f = cur->font();
                f.setWeight(QFont::DemiBold);
                cur->setFont(f);
                cur->setAlignment(Qt::AlignHCenter);
                v->addWidget(cur);
            } else {
                auto* use = new QPushButton(tr("Use This Design"), cell);
                use->setAccessibleDescription(tr("%1, %2").arg(kind, date));
                const QPointer<HistoryDialog> self(this);
                connect(use, &QPushButton::clicked, this, [this, entryID, self] {
                    model_->restoreArtwork(id_, entryID, [self] { if (self) { self->read(); } });
                });
                v->addWidget(use, 0, Qt::AlignHCenter);
            }
            g->addWidget(cell, n / 3, n % 3);
        }
        scroll_->setWidget(grid);
    }

    KeepModel*   model_;
    QString      id_;
    QScrollArea* scroll_ = nullptr;
    QLabel*      status_ = nullptr;
};

}   // namespace

QString describe(const KeepModel* model, const QString& id)
{
    const auto art = model->art(id);
    return art ? kindOf(art->mode, art->style) : QString();
}

void add(QMenu* menu, KeepModel* model, const QString& id, QWidget* parent)
{
    const QString mode = model->artworkMode(id);
    QMenu* m = menu->addMenu(tr("Folio Artwork"));
    QObject::connect(m->addAction(tr("Another Symbol")), &QAction::triggered, model, [model, id] { model->anotherSymbol(id); });
    if (mode != QLatin1String("glyph")) {
        QObject::connect(m->addAction(tr("Glyph")), &QAction::triggered, model, [model, id] { model->newArtwork(id, false); });
    }
    if (mode != QLatin1String("design")) {
        QObject::connect(m->addAction(tr("Generated Design")), &QAction::triggered, model, [model, id] { model->newArtwork(id, true); });
    }
    QPointer<QWidget> p(parent);
    QObject::connect(m->addAction(tr("Cover Image…")), &QAction::triggered, model, [model, id, p] { chooseCover(model, id, p); });
    m->addSeparator();
    QObject::connect(m->addAction(tr("History…")), &QAction::triggered, model, [model, id, p] { showHistory(model, id, p); });
}

void showHistory(KeepModel* model, const QString& id, QWidget* parent)
{
    auto* dialog = new HistoryDialog(model, id, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    dialog->read();
}

void chooseCover(KeepModel* model, const QString& id, QWidget* parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(tr("Cover Image"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* heading = new QLabel(tr("Cover Image"), &dialog);
    QFont hf = heading->font();
    hf.setPointSizeF(hf.pointSizeF() * 1.4);
    hf.setWeight(QFont::DemiBold);
    heading->setFont(hf);
    layout->addWidget(heading, 0, Qt::AlignHCenter);
    auto* preview = new CoverPreview(&dialog);
    layout->addWidget(preview, 0, Qt::AlignHCenter);
    auto* hint = new QLabel(tr("Choose an image. It fills the Folio and is never stretched."), &dialog);
    hint->setAlignment(Qt::AlignHCenter);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto* choose = new QPushButton(tr("Choose Image…"), &dialog);
    layout->addWidget(choose, 0, Qt::AlignHCenter);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    QPushButton* use = buttons->addButton(tr("Use This Cover"), QDialogButtonBox::AcceptRole);
    use->setEnabled(false);
    use->setDefault(true);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    QObject::connect(choose, &QPushButton::clicked, &dialog, [&dialog, preview, hint, use] {
        QStringList patterns;
        for (const QByteArray& f : QImageReader::supportedImageFormats()) { patterns.append(QStringLiteral("*.") + QString::fromLatin1(f)); }
        const QString file = LastFolder::openFile(&dialog, QStringLiteral("image"), tr("Choose a Cover Image"),
                                                      tr("Images (%1)").arg(patterns.join(QLatin1Char(' '))));
        if (file.isEmpty()) { return; }
        // The writer's file, outside any package: read once, turned upright (a phone photo), no larger than 1600 px.
        QImageReader reader(file);
        reader.setAutoTransform(true);
        QImage image = reader.read();
        if (image.isNull()) {
            hint->setText(tr("That image could not be read."));
            return;
        }
        if (std::max(image.width(), image.height()) > KeepModel::kMaxCover) {
            image = image.scaled(KeepModel::kMaxCover, KeepModel::kMaxCover, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        preview->setImage(image);
        hint->setText(tr("Drag to choose what the Folio shows."));
        use->setEnabled(true);
    });
    if (dialog.exec() == QDialog::Accepted && !preview->image.isNull()) {
        model->commitCover(id, preview->image, preview->focus);
    }
}

}   // namespace KeepArtworkMenu
