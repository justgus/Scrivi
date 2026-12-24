#pragma once

#include <QLayout>

#include <algorithm>

// Tags, and the Trunk's criteria, wrap like Apple's `FlowLayout`; Qt ships none (only an example), so this is the minimum of one.
class FlowLayout : public QLayout
{
public:
    explicit FlowLayout(QWidget* parent) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override { while (QLayoutItem* item = takeAt(0)) { delete item; } }
    void addItem(QLayoutItem* item) override { items_.append(item); }
    int count() const override { return int(items_.size()); }
    QLayoutItem* itemAt(int i) const override { return items_.value(i); }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < items_.size()) ? items_.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize size;
        for (const QLayoutItem* item : items_) { size = size.expandedTo(item->minimumSize()); }
        return size;
    }
    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        arrange(rect, true);
    }

private:
    int arrange(const QRect& rect, bool apply) const
    {
        constexpr int kGap = 6;
        int x = rect.x();
        int y = rect.y();
        int line = 0;
        for (QLayoutItem* item : items_) {
            const QSize hint = item->sizeHint();
            if (x + hint.width() > rect.right() && line > 0) {
                x = rect.x();
                y += line + kGap;
                line = 0;
            }
            if (apply) { item->setGeometry(QRect(QPoint(x, y), hint)); }
            x += hint.width() + kGap;
            line = std::max(line, hint.height());
        }
        return y + line - rect.y();
    }
    QList<QLayoutItem*> items_;
};
