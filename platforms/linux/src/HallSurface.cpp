#include "HallSurface.hpp"

#include "AsyncCall.hpp"
#include "ScriviBridge.hpp"

#include <QContextMenuEvent>
#include <QDateTime>
#include <QImage>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QTabBar>
#include <QTextOption>
#include <QVBoxLayout>

namespace {

constexpr int kCoverW = 120, kCoverH = 180;   // 2:3, a book's proportion

// Q8: the menu key (Shift+F10) opens the current cover's menu where it is, as a right-click opens the one under the pointer.
class HallGrid : public QListWidget
{
public:
    explicit HallGrid(HallSurface* hall) : QListWidget(hall), hall_(hall) {}

protected:
    void contextMenuEvent(QContextMenuEvent* e) override
    {
        const bool mouse = e->reason() == QContextMenuEvent::Mouse;
        QListWidgetItem* item = mouse ? itemAt(e->pos()) : currentItem();   // a mouse event's pos is the viewport's
        if (item == nullptr) { return; }
        setCurrentItem(item);
        const QPoint at = mouse ? e->globalPos() : viewport()->mapToGlobal(visualItemRect(item).center());
        hall_->showMenuFor(item->data(Qt::UserRole).toString(), at);
    }

private:
    HallSurface* hall_;
};

// Q3: the edition's artwork, cut to the cover; else a title card — title, subtitle, byline.
QPixmap cover(const QVariantMap& e, const QPalette& palette)
{
    QPixmap px(kCoverW, kCoverH);
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    px.fill(dark ? QColor::fromRgbF(0.30, 0.30, 0.30) : QColor::fromRgbF(0.985, 0.972, 0.945));
    QPainter g(&px);
    g.setRenderHint(QPainter::Antialiasing);
    const QString artPath = e.value(QStringLiteral("artworkPath")).toString();
    const QImage art = artPath.isEmpty() ? QImage() : QImage(artPath);
    if (!art.isNull()) {
        const QImage s = art.scaled(px.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        g.drawImage(0, 0, s, (s.width() - kCoverW) / 2, (s.height() - kCoverH) / 2, kCoverW, kCoverH);
    } else {
        g.setPen(palette.color(QPalette::WindowText));
        QFont f = g.font();
        f.setPointSizeF(f.pointSizeF() * 1.15);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        QTextOption centred(Qt::AlignHCenter | Qt::AlignTop);
        centred.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        g.drawText(QRectF(10, 22, kCoverW - 20, 80), HallSurface::titleOf(e), centred);
        f.setWeight(QFont::Normal);
        f.setPointSizeF(f.pointSizeF() / 1.3);
        f.setItalic(true);
        g.setFont(f);
        g.drawText(QRectF(10, 100, kCoverW - 20, 34), e.value(QStringLiteral("subtitle")).toString(), centred);
        f.setItalic(false);
        g.setFont(f);
        const QStringList by = HallSurface::authorNames(e);
        if (!by.isEmpty()) { g.drawText(QRectF(10, 136, kCoverW - 20, 36), HallSurface::joinNames(by), centred); }
    }
    QColor edge = palette.color(QPalette::WindowText);
    edge.setAlphaF(0.35);
    g.setPen(QPen(edge, 1));
    g.setBrush(Qt::NoBrush);
    g.drawRect(QRectF(0.5, 0.5, kCoverW - 1, kCoverH - 1));
    return px;
}

} // namespace

HallSurface::HallSurface(QString appSupportRoot, QWidget* parent) : QWidget(parent), root_(std::move(appSupportRoot))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 64, 16, 72);   // clear of the destination menu above and Tell a Story below
    tabBar_ = new QTabBar(this);
    tabBar_->setObjectName(QStringLiteral("hallTabs"));
    tabBar_->setAccessibleName(tr("Pen names"));
    tabBar_->setExpanding(false);
    tabBar_->setDocumentMode(true);
    layout->addWidget(tabBar_, 0, Qt::AlignHCenter);
    grid_ = new HallGrid(this);
    grid_->setObjectName(QStringLiteral("hallGrid"));
    grid_->setAccessibleName(tr("Editions"));
    grid_->setViewMode(QListView::IconMode);
    grid_->setIconSize(QSize(kCoverW, kCoverH));
    grid_->setGridSize(QSize(kCoverW + 40, kCoverH + 64));
    grid_->setResizeMode(QListView::Adjust);
    grid_->setMovement(QListView::Static);   // read-only until S3 (Q3)
    grid_->setWordWrap(true);
    grid_->setUniformItemSizes(true);
    grid_->setSelectionMode(QAbstractItemView::SingleSelection);
    grid_->setFrameShape(QFrame::NoFrame);
    layout->addWidget(grid_, 1);

    connect(tabBar_, &QTabBar::currentChanged, this, [this](int i) {
        if (rebuilding_ || i < 0) { return; }
        shownTab_ = tabBar_->tabData(i).toString();
        rebuildGrid();
        // The tab last shown is the arrangement's (hall.json, this device): written off the UI thread, nothing waits on it.
        AsyncCall::run<int>(this, [root = root_, tab = shownTab_] {
            ScriviBridge b;
            b.hallApply(root, {{QStringLiteral("op"), QStringLiteral("showTab")}, {QStringLiteral("tab"), tab}});
            return 0;
        }, {}, {}, 0);
    });
    connect(grid_, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {   // double-click or Return
        const QVariantMap e = editions_.value(item->data(Qt::UserRole).toString());
        if (e.value(QStringLiteral("textFormat")).toString() == QLatin1String("markdown")) {
            emit readRequested(e.value(QStringLiteral("editionID")).toString());
        }
    });
    confirmCollapse = [this](const QString& message) {
        QMessageBox box(QMessageBox::Question, tr("Remove Duplicate Editions"), QString(), QMessageBox::Cancel, this);
        box.setText(duplicates_.size() == 1 ? tr("Remove a duplicate edition?")
                                            : tr("Remove %1 duplicate editions?").arg(duplicates_.size()));
        box.setInformativeText(message);
        box.addButton(tr("Remove"), QMessageBox::DestructiveRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        return box.buttonRole(box.clickedButton()) == QMessageBox::DestructiveRole;
    };
}

void HallSurface::load()
{
    if (loading_) { again_ = true; return; }   // one read at a time; a request meanwhile reads once more after
    loading_ = true;
    // The Mac's `HallModel.load`: the editions, the duplicates and the arrangement, together, off the UI thread.
    AsyncCall::run<QVariantMap>(this, [root = root_] {
        ScriviBridge b;
        QVariantMap r;
        r.insert(QStringLiteral("editions"), b.bibliographyListEditions(root).value(QStringLiteral("editions")));
        const bool listFailed = b.lastCallFailed();
        r.insert(QStringLiteral("duplicates"), b.bibliographyFindDuplicateEditions(root).value(QStringLiteral("duplicates")));
        const QVariantMap hall = b.hallGet(root);
        r.insert(QStringLiteral("hall"), hall);
        r.insert(QStringLiteral("failed"), listFailed || b.lastCallFailed());
        return r;
    }, [this](QVariantMap r) {
        loading_ = false;
        if (!r.value(QStringLiteral("failed")).toBool()) { apply(r); }
        if (again_) { again_ = false; load(); }
    }, [this] { loading_ = false; }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::apply(const QVariantMap& r)
{
    editions_.clear();
    for (const QVariant& v : r.value(QStringLiteral("editions")).toList()) {
        const QVariantMap e = v.toMap();
        editions_.insert(e.value(QStringLiteral("editionID")).toString(), e);
    }
    duplicates_ = r.value(QStringLiteral("duplicates")).toList();
    const QVariantMap hall = r.value(QStringLiteral("hall")).toMap();
    tabs_ = hall.value(QStringLiteral("tabs")).toList();
    if (shownTab_.isEmpty()) { shownTab_ = hall.value(QStringLiteral("shownTab")).toString(); }

    rebuilding_ = true;
    while (tabBar_->count() > 0) { tabBar_->removeTab(0); }
    int current = 0;
    for (const QVariant& v : tabs_) {
        const QVariantMap t = v.toMap();
        const int i = tabBar_->addTab(t.value(QStringLiteral("name")).toString());   // its pen name: the tab's AT-SPI name
        tabBar_->setTabData(i, t.value(QStringLiteral("id")));
        if (t.value(QStringLiteral("id")).toString() == shownTab_) { current = i; }
    }
    if (tabBar_->count() > 0) {
        tabBar_->setCurrentIndex(current);
        shownTab_ = tabBar_->tabData(current).toString();
    }
    rebuilding_ = false;
    tabBar_->setVisible(!editions_.isEmpty());
    rebuildGrid();
    loaded_ = true;
    emit loaded();
    offerDuplicates();
}

void HallSurface::rebuildGrid()
{
    const QString selected = grid_->currentItem() != nullptr ? grid_->currentItem()->data(Qt::UserRole).toString() : QString();
    grid_->clear();
    for (const QVariant& tv : tabs_) {
        const QVariantMap t = tv.toMap();
        if (t.value(QStringLiteral("id")).toString() != shownTab_) { continue; }
        for (const QVariant& iv : t.value(QStringLiteral("items")).toList()) {
            const QVariantMap item = iv.toMap();
            // Q3: a Group's members stand side by side, as ordinary covers, in its place (S3 draws Groups).
            const QStringList ids = item.contains(QStringLiteral("groupID"))
                                        ? item.value(QStringLiteral("members")).toStringList()
                                        : QStringList{item.value(QStringLiteral("editionID")).toString()};
            for (const QString& id : ids) {
                const QVariantMap e = editions_.value(id);
                if (e.isEmpty()) { continue; }
                auto* it = new QListWidgetItem(QIcon(cover(e, palette())), titleOf(e) + QLatin1Char('\n') + toldDate(e), grid_);
                it->setData(Qt::UserRole, id);
                it->setData(Qt::AccessibleTextRole, spokenLabel(e));
                it->setToolTip(spokenLabel(e));
                if (id == selected) { grid_->setCurrentItem(it); }
            }
        }
    }
    if (grid_->currentItem() == nullptr && grid_->count() > 0) { grid_->setCurrentRow(0); }
}

void HallSurface::showMenuFor(const QString& editionID, const QPoint& globalPos)
{
    const QVariantMap e = editions_.value(editionID);
    if (e.isEmpty()) { return; }
    QMenu menu(this);
    menu.addAction(titleOf(e))->setEnabled(false);
    QAction* read = menu.addAction(tr("Read this Work"), this, [this, editionID] { emit readRequested(editionID); });
    read->setEnabled(e.value(QStringLiteral("textFormat")).toString() == QLatin1String("markdown"));   // a PDF / ePub: S2's
    const QString project = projectOf(e);
    if (canReturn && !project.isEmpty() && canReturn(project)) {   // Q6: only when the Keep knows the work
        menu.addAction(tr("Return to Production…"), this, [this, project] { emit returnRequested(project); });
    }
    if (!duplicates_.isEmpty()) {
        menu.addSeparator();
        menu.addAction(tr("Remove Duplicate Editions…"), this, [this] { declined_.clear(); offerDuplicates(); });
    }
    menu.exec(globalPos);
}

// Q7 (T-0777): when the load finds duplicates, offer to remove them — once per set the writer has not already kept.
void HallSurface::offerDuplicates()
{
    QStringList ids;
    for (const QVariant& d : duplicates_) { ids.append(d.toMap().value(QStringLiteral("editionID")).toString()); }
    if (ids.isEmpty() || QSet<QString>(ids.begin(), ids.end()).subtract(declined_).isEmpty()) { return; }
    if (confirmCollapse && confirmCollapse(collapseMessage(duplicates_, editions_))) {
        collapse(ids);
    } else {
        for (const QString& id : ids) { declined_.insert(id); }
    }
}

void HallSurface::collapse(const QStringList& ids)
{
    AsyncCall::run<int>(this, [root = root_, ids] {
        ScriviBridge b;
        b.bibliographyCollapseDuplicateEditions(root, ids);   // the core removes only what is still a duplicate
        return 0;
    }, [this](int) { load(); }, {}, 0);
}

QString HallSurface::projectOf(const QVariantMap& e)
{
    const QString linked = e.value(QStringLiteral("workProjectID")).toString();
    return linked.isEmpty() ? e.value(QStringLiteral("source")).toMap().value(QStringLiteral("projectID")).toString() : linked;
}

QString HallSurface::titleOf(const QVariantMap& e)
{
    const QString t = e.value(QStringLiteral("displayName")).toString().trimmed();
    return t.isEmpty() ? tr("Untitled") : t;
}

QString HallSurface::toldDate(const QVariantMap& e)
{
    const QDateTime d = QDateTime::fromString(e.value(QStringLiteral("toldAt")).toString(), Qt::ISODateWithMs);
    return d.isValid() ? QLocale().toString(d.toLocalTime().date(), QStringLiteral("d MMM yyyy"))
                       : e.value(QStringLiteral("toldAt")).toString();
}

QString HallSurface::joinNames(const QStringList& n)
{
    if (n.size() <= 1) { return n.value(0); }
    return QStringList(n.mid(0, n.size() - 1)).join(QStringLiteral(", ")) + tr(" and ") + n.last();
}

QStringList HallSurface::authorNames(const QVariantMap& e)
{
    QStringList out;
    for (const QVariant& a : e.value(QStringLiteral("authors")).toList()) {
        const QString n = a.toMap().value(QStringLiteral("displayName")).toString().trimmed();
        if (!n.isEmpty()) { out.append(n); }
    }
    return out;
}

QString HallSurface::spokenLabel(const QVariantMap& e)
{
    QString s = titleOf(e);
    const int n = e.value(QStringLiteral("editionNumber")).toInt();
    if (n > 1) {   // T-0776: "2nd Edition" from the second on
        const char* suffix = (n % 100 >= 11 && n % 100 <= 13) ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
        s += tr(", %1%2 Edition").arg(n).arg(QLatin1String(suffix));
    }
    const QStringList by = authorNames(e);
    if (!by.isEmpty()) { s += tr(", by %1").arg(joinNames(by)); }
    const bool admitted = e.value(QStringLiteral("workID")).toString().startsWith(QLatin1String("admission_"));
    return s + (admitted ? tr(", admitted on %1") : tr(", told on %1")).arg(toldDate(e));
}

QString HallSurface::collapseMessage(const QVariantList& duplicates, const QHash<QString, QVariantMap>& editions)
{
    QStringList lines;
    for (const QVariant& v : duplicates) {
        const QVariantMap d = v.toMap();
        const QVariantMap e = editions.value(d.value(QStringLiteral("editionID")).toString());
        if (e.isEmpty()) { continue; }
        const QVariantMap original = editions.value(d.value(QStringLiteral("sameAs")).toString());
        lines.append(tr("“%1”, told %2").arg(titleOf(e), toldDate(e)) +
                     (original.isEmpty() ? QString() : tr(" — the same as the one told %1").arg(toldDate(original))));
    }
    return lines.join(QLatin1Char('\n')) + tr("\n\nEach is the same as an earlier edition, which stays. This cannot be undone.");
}
