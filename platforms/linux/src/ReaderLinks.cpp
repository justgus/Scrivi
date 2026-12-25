#include "ReaderLinks.hpp"

#include <QDesktopServices>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QTimer>

ReaderLinks::ReaderLinks(QPlainTextEdit* view, const ScriviBridge::ReaderText* reader, std::function<void(int)> scrollTo,
                         QObject* parent)
    : QObject(parent), view_(view), viewport_(view->viewport()), reader_(reader), scrollTo_(std::move(scrollTo))
{
    view_->viewport()->setMouseTracking(true);
    view_->viewport()->installEventFilter(this);
}

std::function<bool(const QUrl&)>& ReaderLinks::openExternal()
{
    static std::function<bool(const QUrl&)> open = [](const QUrl& url) { return QDesktopServices::openUrl(url); };
    return open;
}

int ReaderLinks::linkAt(const QPoint& at) const
{
    const QTextCursor c = view_->cursorForPosition(at);
    // Link syntax is drawn with no width, so the caret nearest the point may sit on either side of it: the character under the
    // point is the drawn one before the caret when the point is left of it, else the drawn one after.
    if (view_->cursorRect(c).center().x() > at.x()) {
        const int d = reader_->drawnAt(c.position(), true);
        return d > 0 ? reader_->linkAt(d - 1) : -1;
    }
    return reader_->linkAt(reader_->drawnAt(c.position(), false));
}

bool ReaderLinks::follow(int index)
{
    if (index < 0 || index >= reader_->links.size()) { return false; }
    const QString target = reader_->links.at(index).target;
    if (target.startsWith(QLatin1Char('#'))) {
        const int drawn = reader_->targetOf(target.mid(1));
        if (drawn < 0) { return false; }   // a broken inside link does nothing
        scrollTo_(reader_->sourceAt(drawn, false));
        emit followed(target);
        return true;
    }
    if (!openOutside(QUrl(target))) { return false; }
    emit followed(target);
    return true;
}

bool ReaderLinks::openOutside(const QUrl& url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("mailto")) { return false; }
    openExternal()(url);
    return true;
}

bool ReaderLinks::eventFilter(QObject* o, QEvent* e)
{
    if (o != viewport_) {   // never through `view_`: the viewport still sends events while its view is being destroyed
        return QObject::eventFilter(o, e);
    }
    if (e->type() == QEvent::MouseMove) {
        const auto* m = static_cast<QMouseEvent*>(e);
        if (m->buttons() == Qt::NoButton) {
            view_->viewport()->setCursor(linkAt(m->position().toPoint()) >= 0 ? Qt::PointingHandCursor : Qt::IBeamCursor);
        }
    } else if (e->type() == QEvent::MouseButtonPress) {
        pressAt_ = static_cast<QMouseEvent*>(e)->position().toPoint();
    } else if (e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(e)->button() == Qt::LeftButton) {
        const QPoint at = static_cast<QMouseEvent*>(e)->position().toPoint();
        if ((at - pressAt_).manhattanLength() < 4) {   // a click, not a drag: a drag selects
            const int index = linkAt(at);
            if (index >= 0) {
                QPointer<ReaderLinks> self(this);
                QTimer::singleShot(0, this, [self, index] { if (!self.isNull()) { self->follow(index); } });   // after the view's click
            }
        }
    }
    return QObject::eventFilter(o, e);
}
