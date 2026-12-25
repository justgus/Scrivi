#pragma once

#include <QObject>
#include <QPoint>
#include <QUrl>
#include <functional>

#include "ScriviBridge.hpp"

class QPlainTextEdit;
class QWidget;

// ✅ SP-290 Q5 (T-0885): the links of a readable reader (the Arcade's Reader, the Hall's), as the Mac's (SP-273 Q11): the pointing
// hand over one; a click without a drag follows it — outside (`http`, `https`, `mailto` only) to the default browser, inside
// (`#name`) scrolls to its target. A broken inside link does nothing; no Back.
// The view shows `text.md` (source positions); `reader` is its drawn text, and must outlive this object.
class ReaderLinks : public QObject
{
    Q_OBJECT
public:
    ReaderLinks(QPlainTextEdit* view, const ScriviBridge::ReaderText* reader, std::function<void(int source)> scrollTo,
                QObject* parent);

    // The index in the reader's links under viewport point `at`, or -1.
    [[nodiscard]] int linkAt(const QPoint& at) const;
    // Follows link `index`; false when it goes nowhere (an unknown scheme, a broken inside link).
    bool follow(int index);

    // Where an outside link goes. Tests replace it, so a browser is never opened.
    static std::function<bool(const QUrl&)>& openExternal();
    // An outside link followed: `http`, `https` and `mailto` only (also the PDF Reader's); false for any other scheme.
    static bool openOutside(const QUrl& url);

signals:
    void followed(const QString& target);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    QPlainTextEdit* view_;
    QWidget* viewport_;
    const ScriviBridge::ReaderText* reader_;
    std::function<void(int)> scrollTo_;
    QPoint pressAt_;
};
