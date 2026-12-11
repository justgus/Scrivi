#include "HallSurface.hpp"

#include "AsyncCall.hpp"
#include "ScriviBridge.hpp"

#include <QContextMenuEvent>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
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

// Q3: the edition's artwork (read and scaled off the UI thread by `load`), cut to the cover; else a title card.
QPixmap cover(const QVariantMap& e, const QPalette& palette, const QImage& s)
{
    QPixmap px(kCoverW, kCoverH);
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    px.fill(dark ? QColor::fromRgbF(0.30, 0.30, 0.30) : QColor::fromRgbF(0.985, 0.972, 0.945));
    QPainter g(&px);
    g.setRenderHint(QPainter::Antialiasing);
    if (!s.isNull()) {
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
    // SP-277 live pass step 8: the folder may have gone while the app was away — asked again when it comes forward.
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) { recheckFolder(); }
    });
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
    // SP-277 R7: the chosen folder is not there — the Hall says so, and where it looks.
    unavailable_ = new QWidget(this);
    unavailable_->setObjectName(QStringLiteral("hallUnavailable"));
    auto* u = new QVBoxLayout(unavailable_);
    auto* title = new QLabel(tr("The Hall's folder is not available"), unavailable_);
    QFont big = title->font();
    big.setPointSizeF(big.pointSizeF() * 1.4);
    big.setBold(true);
    title->setFont(big);
    unavailablePath_ = new QLabel(unavailable_);
    unavailablePath_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* why = new QLabel(tr("Connect the drive or share it is on, or choose another folder in Settings ▸ Hall. Nothing is told "
                              "or changed until it is back."), unavailable_);
    why->setWordWrap(true);
    auto* again = new QPushButton(tr("Try Again"), unavailable_);
    connect(again, &QPushButton::clicked, this, &HallSurface::load);
    u->addStretch();
    for (QWidget* x : {static_cast<QWidget*>(title), static_cast<QWidget*>(unavailablePath_), static_cast<QWidget*>(why)}) {
        u->addWidget(x, 0, Qt::AlignHCenter);
    }
    u->addWidget(again, 0, Qt::AlignHCenter);
    u->addStretch();
    unavailable_->hide();
    layout->addWidget(unavailable_, 1);
    askFolder = [this] { askWhere(); };
    confirmCopy = [this](int n) {
        QMessageBox box(QMessageBox::Question, tr("Copy Your Editions?"), QString(), QMessageBox::NoButton, this);
        box.setText(n == 1 ? tr("This device has an edition the folder does not. Copy it in?")
                           : tr("This device has %1 editions the folder does not. Copy them in?").arg(n));
        box.setInformativeText(tr("They stay on this device too."));
        box.addButton(tr("Not Now"), QMessageBox::RejectRole);
        QPushButton* copy = box.addButton(tr("Copy"), QMessageBox::AcceptRole);
        box.setDefaultButton(copy);
        box.exec();
        return box.clickedButton() == copy;
    };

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
        r.insert(QStringLiteral("folder"), b.hallFolderGet(root));   // SP-277: where the Hall is kept, first
        r.insert(QStringLiteral("editions"), b.bibliographyListEditions(root).value(QStringLiteral("editions")));
        const bool listFailed = b.lastCallFailed();
        r.insert(QStringLiteral("duplicates"), b.bibliographyFindDuplicateEditions(root).value(QStringLiteral("duplicates")));
        const QVariantMap hall = b.hallGet(root);
        r.insert(QStringLiteral("hall"), hall);
        r.insert(QStringLiteral("failed"), listFailed || b.lastCallFailed());
        r.insert(QStringLiteral("unavailable"), hall.value(QStringLiteral("errorDetail")).toString() == QLatin1String("hallFolderUnavailable"));
        // SP-277 live pass step 8: the covers too — on a shared folder that stops answering, a read waits here, not in the window.
        QVariantMap art;
        for (const QVariant& v : r.value(QStringLiteral("editions")).toList()) {
            const QVariantMap e = v.toMap();
            const QString path = e.value(QStringLiteral("artworkPath")).toString();
            const QImage image = path.isEmpty() ? QImage() : QImage(path);
            if (!image.isNull()) {
                art.insert(e.value(QStringLiteral("editionID")).toString(),
                           image.scaled(QSize(kCoverW, kCoverH), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            }
        }
        r.insert(QStringLiteral("art"), art);
        return r;
    }, [this](QVariantMap r) {
        loading_ = false;
        folder_ = r.value(QStringLiteral("folder")).toMap();
        if (r.value(QStringLiteral("unavailable")).toBool()) {   // R7: shown as where it is, not as an error
            folder_.insert(QStringLiteral("available"), false);
            r.insert(QStringLiteral("editions"), QVariantList{});
            r.insert(QStringLiteral("duplicates"), QVariantList{});
            r.insert(QStringLiteral("hall"), QVariantMap{});
            apply(r);
        } else if (!r.value(QStringLiteral("failed")).toBool()) {
            apply(r);
        }
        if (again_) { again_ = false; load(); }
        // R2, Q7: every device, once.
        if (!folder_.isEmpty() && !folder_.value(QStringLiteral("asked")).toBool() && !asking_ && askFolder) {
            asking_ = true;
            askFolder();
            asking_ = false;
        }
    }, [this] { loading_ = false; folderGone(); }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::apply(const QVariantMap& r)
{
    editions_.clear();
    for (const QVariant& v : r.value(QStringLiteral("editions")).toList()) {
        const QVariantMap e = v.toMap();
        editions_.insert(e.value(QStringLiteral("editionID")).toString(), e);
    }
    duplicates_ = r.value(QStringLiteral("duplicates")).toList();
    art_ = r.value(QStringLiteral("art")).toMap();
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
    unavailablePath_->setText(folder_.value(QStringLiteral("folder")).toString());
    unavailable_->setVisible(isUnavailable());
    grid_->setVisible(!isUnavailable());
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
                auto* it = new QListWidgetItem(QIcon(cover(e, palette(), art_.value(id).value<QImage>())), titleOf(e) + QLatin1Char('\n') + toldDate(e), grid_);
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
// ===== SP-277 (T-0843): the Hall's folder =====================================================================

// Live pass step 8: reads the Hall again only when the folder's answer changed. Off the UI thread: a hung share waits there.
void HallSurface::recheckFolder()
{
    if (folder_.value(QStringLiteral("folder")).toString().isEmpty() || loading_) { return; }
    AsyncCall::run<QVariantMap>(this, [root = root_] { return ScriviBridge().hallFolderGet(root); }, [this](QVariantMap f) {
        if (f.contains(QStringLiteral("available")) && f.value(QStringLiteral("available")).toBool() == isUnavailable()) { load(); }
    }, [this] { folderGone(); }, AsyncCall::kDefaultTimeoutMs);
}

// Live pass step 8: a share whose server has gone does not fail, it waits — 5 s without an answer is "not available" (R7).
// The 5 s is AsyncCall's kDefaultTimeoutMs, the same deadline the Mac gives the folder (HallModel.folderDeadline).
// shortcut: the waiting call keeps its pool thread until the kernel gives up; enough of them and later calls queue (and time
// out here too) — move file work to its own threads if a hung share must leave the rest of the app untouched.
void HallSurface::folderGone()
{
    if (folder_.value(QStringLiteral("folder")).toString().isEmpty() || isUnavailable()) { return; }
    folder_.insert(QStringLiteral("available"), false);
    apply(QVariantMap{});
}

void HallSurface::askWhere()
{
    for (;;) {
        QMessageBox box(QMessageBox::Question, tr("The Hall"), QString(), QMessageBox::NoButton, this);
        box.setText(tr("Where should the Hall keep your editions?"));
        box.setInformativeText(tr("On this device, or in a folder you choose. Point Inkwyn on your other computers and devices at "
                                  "the same shared folder, and they share one Hall. You can change this later in Settings ▸ Hall."));
        QPushButton* device = box.addButton(tr("Keep Editions on This Device"), QMessageBox::RejectRole);
        QPushButton* choose = box.addButton(tr("Choose a Folder…"), QMessageBox::AcceptRole);
        box.setDefaultButton(choose);
        box.setEscapeButton(device);
        box.exec();
        if (box.clickedButton() != choose) { chooseFolder(QString()); return; }
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose a Folder for the Hall"));
        if (!dir.isEmpty()) { chooseFolder(dir); return; }
    }
}

void HallSurface::whenAsked(const std::function<void()>& then)
{
    if (folder_.value(QStringLiteral("asked")).toBool()) { then(); return; }
    AsyncCall::run<QVariantMap>(this, [root = root_] { return ScriviBridge().hallFolderGet(root); }, [this, then](QVariantMap f) {
        folder_ = f;
        if (!f.value(QStringLiteral("asked")).toBool() && askFolder) { askFolder(); }
        then();
    }, [then] { then(); }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::chooseFolder(const QString& path)
{
    AsyncCall::run<QVariantMap>(this, [root = root_, path] { return ScriviBridge().hallFolderSet(root, path); }, [this](QVariantMap r) {
        if (r.contains(QStringLiteral("errorMessage"))) {
            QMessageBox::warning(this, tr("The Hall"), tr("That folder cannot be used: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
            return;
        }
        folder_ = r;
        shownTab_.clear();
        emit folderChanged();
        const int n = r.value(QStringLiteral("editionsToCopy")).toInt();
        if (n > 0 && confirmCopy && confirmCopy(n)) {
            // R4, Q6: a long copy is waited for — it is the writer's own request, and nothing is removed if it stops.
            AsyncCall::run<int>(this, [root = root_] { ScriviBridge().hallFolderCopyIn(root); return 0; },
                                [this](int) { load(); }, [this] { load(); }, AsyncCall::kProjectOpenTimeoutMs);
            return;
        }
        load();
    }, [this] {
        QMessageBox::warning(this, tr("The Hall"), tr("That folder did not answer. Nothing was changed."));
    }, AsyncCall::kDefaultTimeoutMs);
}

QWidget* HallSurface::settingsPane(QWidget* parent)
{
    auto* pane = new QWidget(parent);
    auto* layout = new QVBoxLayout(pane);
    auto* heading = new QLabel(tr("Editions folder"), pane);
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);
    auto* where = new QLabel(pane);
    where->setObjectName(QStringLiteral("hallFolderPath"));
    where->setTextInteractionFlags(Qt::TextSelectableByMouse);
    where->setWordWrap(true);
    auto* change = new QPushButton(tr("Change…"), pane);
    auto* device = new QPushButton(tr("Use This Device"), pane);
    auto* row = new QHBoxLayout;
    row->addWidget(change);
    row->addWidget(device);
    row->addStretch();
    auto* note = new QLabel(tr("Point Inkwyn on each of your computers and devices at one shared folder to share one Hall. If two "
                               "of them change the pen names or the arrangement at the same moment, the last change is kept."), pane);
    note->setWordWrap(true);
    layout->addWidget(heading);
    layout->addWidget(where);
    layout->addLayout(row);
    layout->addWidget(note);
    layout->addStretch();
    const auto show = [this, where, device] {
        const QString f = folder_.value(QStringLiteral("folder")).toString();
        where->setText((f.isEmpty() ? tr("Kept on this device") : tr("Kept in %1").arg(f)) +
                       (isUnavailable() ? tr(" — not available") : QString()));
        device->setEnabled(!f.isEmpty());
    };
    show();
    connect(this, &HallSurface::loaded, where, show);
    connect(this, &HallSurface::folderChanged, where, show);
    connect(change, &QPushButton::clicked, pane, [this, pane] {
        const QString dir = QFileDialog::getExistingDirectory(pane, tr("Choose a Folder for the Hall"));
        if (!dir.isEmpty()) { chooseFolder(dir); }
    });
    connect(device, &QPushButton::clicked, pane, [this] { chooseFolder(QString()); });
    load();   // the folder as it is now
    return pane;
}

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
