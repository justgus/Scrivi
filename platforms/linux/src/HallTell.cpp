#include "HallTell.hpp"

#include "AsyncCall.hpp"
#include "HallSurface.hpp"
#include "KeepModel.hpp"

#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
QStringList namedAuthors(const QVariantMap& summary)
{
    QStringList out;
    for (const QVariant& a : summary.value(QStringLiteral("authors")).toList()) {
        const QVariantMap m = a.toMap();
        const QString n = m.value(QStringLiteral("displayName")).toString().trimmed();
        if (!m.value(QStringLiteral("unnamed")).toBool() && !n.isEmpty()) { out.append(n); }   // never an unnamed author
    }
    return out;
}
QString titleOf(const QVariantMap& summary)
{
    const QString t = summary.value(QStringLiteral("title")).toString().trimmed();
    return t.isEmpty() ? QObject::tr("Untitled") : t;
}
} // namespace

TellDialog::TellDialog(ScriviBridge* source, QString appSupportRoot, QString projectPath, QWidget* parent)
    : QDialog(parent), handle_(WorkerBridge::handleFor(source)), root_(std::move(appSupportRoot)), path_(std::move(projectPath))
{
    setWindowTitle(tr("Tell this Story"));
    setMinimumWidth(420);
    auto* layout = new QVBoxLayout(this);
    auto* heading = new QLabel(tr("Tell this Story"), this);
    QFont h = heading->font();
    h.setPointSizeF(h.pointSizeF() * 1.4);
    h.setWeight(QFont::DemiBold);
    heading->setFont(h);
    layout->addWidget(heading);
    body_ = new QLabel(tr("Reading the work…"), this);
    body_->setObjectName(QStringLiteral("tellBody"));
    body_->setWordWrap(true);
    body_->setTextFormat(Qt::PlainText);
    layout->addWidget(body_);
    failure_ = new QLabel(this);
    failure_->setWordWrap(true);
    failure_->setStyleSheet(QStringLiteral("color: #c0392b"));
    failure_->hide();
    layout->addWidget(failure_);
    buttons_ = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    tell_ = buttons_->addButton(tr("Tell"), QDialogButtonBox::AcceptRole);
    tell_->setDefault(true);
    tell_->setEnabled(false);
    layout->addWidget(buttons_);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);   // Cancel writes nothing
    connect(tell_, &QPushButton::clicked, this, &TellDialog::tellNow);

    // The project, read without opening it: its summary, and its subtitle from the settings.
    AsyncCall::run<QVariantMap>(this, [hd = handle_, path = path_] {
        WorkerBridge b(hd);
        QVariantMap s = b->getProjectSummary(path);
        if (b->lastCallFailed() || s.isEmpty()) { return QVariantMap{}; }
        s.insert(QStringLiteral("subtitle"),
                 b->getProjectSettings(path).value(QStringLiteral("document")).toMap().value(QStringLiteral("subtitle")));
        return s;
    }, [this](QVariantMap s) {
        if (s.isEmpty()) {
            body_->hide();
            failure_->setText(tr("This work cannot be told: it could not be read."));
            failure_->show();
            return;
        }
        summary_ = s;
        const QStringList named = namedAuthors(s);
        QStringList lines{titleOf(s)};
        const QString subtitle = s.value(QStringLiteral("subtitle")).toString().trimmed();
        if (!subtitle.isEmpty()) { lines.append(subtitle); }
        lines.append(tr("%1 words").arg(QLocale().toString(s.value(QStringLiteral("wordCount")).toLongLong())));
        lines.append(named.isEmpty() ? tr("No author is credited.") : tr("By %1").arg(HallSurface::joinNames(named)));
        lines.append(tr("It will join: %1").arg(joins(named)));
        lines.append(QString());
        lines.append(tr("The text and artwork are preserved as they are now. Later changes to the work never change it."));
        body_->setText(lines.join(QLatin1Char('\n')));
        tell_->setEnabled(true);
    }, [this] {
        body_->hide();
        failure_->setText(tr("This work cannot be told: it is taking too long to read. It may be on a slow or unreachable drive."));
        failure_->show();
    }, AsyncCall::kDefaultTimeoutMs);
}

QString TellDialog::joins(const QStringList& named)
{
    QStringList pens;
    for (const QString& n : named) {
        if (!n.trimmed().isEmpty()) { pens.append(n.trimmed()); }
    }
    return pens.isEmpty() ? tr("Uncredited") : HallSurface::joinNames(pens);
}

QString TellDialog::message() const
{
    return failure_->isVisible() ? failure_->text() : body_->text();
}

void TellDialog::tellNow()
{
    tell_->setEnabled(false);
    failure_->hide();
    // ⛔ No timeout: once the Tell is under way, giving up would not stop it (as the write queue, [SP-196]).
    AsyncCall::run<QVariantMap>(this, [hd = handle_, root = root_, path = path_] {
        WorkerBridge b(hd);
        QVariantMap r = b->bibliographyTell(root, path);
        r.insert(QStringLiteral("failed"), b->lastCallFailed());
        return r;
    }, [this](QVariantMap r) {
        if (r.value(QStringLiteral("failed")).toBool()) {
            failure_->setText(tr("It was not told: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
            failure_->show();
            tell_->setEnabled(true);
            return;
        }
        const bool unchanged = r.value(QStringLiteral("unchanged")).toBool();
        const QString title = QStringLiteral("“%1”").arg(titleOf(summary_));
        finish(unchanged ? tr("Nothing in %1 has changed since it was last told, so no new edition was made.").arg(title)   // T-0777
                         : tr("%1 was told. It is in the Hall.").arg(title));
        emit told(unchanged, r.value(QStringLiteral("edition")).toMap().value(QStringLiteral("editionID")).toString());
    }, {}, 0);
}

void TellDialog::finish(const QString& words)
{
    body_->setText(words);
    body_->show();
    buttons_->clear();
    QPushButton* done = buttons_->addButton(QDialogButtonBox::Ok);
    done->setText(tr("Done"));
    done->setDefault(true);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    done->setFocus();
}

KeepWorkChooser::KeepWorkChooser(KeepModel* keep, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Tell a Story"));
    setMinimumSize(420, 360);
    auto* layout = new QVBoxLayout(this);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("tellChooser"));
    list_->setAccessibleName(tr("Works in the Keep"));
    layout->addWidget(list_, 1);
    QStringList ids;
    for (const KeepModel::Work& w : keep->surfaceWorks()) { ids.append(w.projectID); }
    ids += keep->shelf();
    for (const QString& id : ids) {
        const KeepModel::Work w = keep->work(id);
        const KeepModel::Card card = keep->card(id);
        const bool ready = card.state == KeepModel::CardState::Ready && !w.lastPath.isEmpty();
        const QStringList named = namedAuthors(card.summary);
        const QString text = (ready ? titleOf(card.summary) : QFileInfo(w.lastPath).completeBaseName()) +
                             (named.isEmpty() ? QString() : QLatin1Char('\n') + HallSurface::joinNames(named));
        auto* item = new QListWidgetItem(text, list_);
        item->setData(Qt::UserRole, w.lastPath);
        if (!ready) { item->setFlags(item->flags() & ~Qt::ItemIsEnabled); }   // a work the Keep cannot reach cannot be told
    }
    if (ids.isEmpty()) {
        auto* item = new QListWidgetItem(tr("There are no works in the Keep."), list_);
        item->setFlags(Qt::NoItemFlags);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    QPushButton* choose = buttons->addButton(tr("Tell…"), QDialogButtonBox::AcceptRole);
    choose->setDefault(true);
    layout->addWidget(buttons);
    const auto pick = [this] {
        QListWidgetItem* it = list_->currentItem();
        if (it == nullptr || !(it->flags() & Qt::ItemIsEnabled)) { return; }
        chosen_ = it->data(Qt::UserRole).toString();
        accept();
    };
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(choose, &QPushButton::clicked, this, pick);
    connect(list_, &QListWidget::itemActivated, this, pick);
    for (int i = 0; i < list_->count(); ++i) {
        if (list_->item(i)->flags() & Qt::ItemIsEnabled) { list_->setCurrentRow(i); break; }
    }
}
