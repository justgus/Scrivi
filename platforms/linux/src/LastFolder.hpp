#pragma once

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>

// Where a file dialog opens: the folder it was last used in, also after Inkwyn was quit; before that, the folder any dialog was
// last used in; before that, home (SP-314 live pass, L2). Each dialog has its own `key`.
// ⛔ Not for a dialog that starts beside something the writer has open (Export Manuscript…, Export Timeline…): those start there.
namespace LastFolder {

/// True while a file dialog is up. The Keep's, Hall's, Arcade's and Trunk's backgrounds draw no frames then: the system's dialog
/// repaints on this thread only when Inkwyn is idle, and a large window's frames leave it no idle time (SP-315 E1).
inline bool dialogUp() { return qobject_cast<QFileDialog*>(QApplication::activeModalWidget()) != nullptr; }

inline QString start(const QString& key, const QString& otherwise = {})
{
    const QSettings s;
    const QString any = otherwise.isEmpty() ? s.value(QStringLiteral("lastFolder/any")).toString() : otherwise;
    for (const QString& f : {s.value(QStringLiteral("lastFolder/") + key).toString(), any}) {
        if (!f.isEmpty() && QFileInfo(f).isDir()) { return f; }
    }
    return QDir::homePath();
}

inline void keep(const QString& key, const QString& folder)
{
    QSettings s;
    s.setValue(QStringLiteral("lastFolder/") + key, folder);
    s.setValue(QStringLiteral("lastFolder/any"), folder);
}

/// Keeps the folder that holds `chosen`, and returns `chosen` (empty: cancelled, nothing kept).
inline QString keepParent(const QString& key, const QString& chosen)
{
    if (!chosen.isEmpty()) { keep(key, QFileInfo(chosen).absolutePath()); }
    return chosen;
}

inline QString openFile(QWidget* parent, const QString& key, const QString& title, const QString& filter = {})
{
    return keepParent(key, QFileDialog::getOpenFileName(parent, title, start(key), filter));
}

inline QString saveFile(QWidget* parent, const QString& key, const QString& title, const QString& name, const QString& filter)
{
    return keepParent(key, QFileDialog::getSaveFileName(parent, title, QDir(start(key)).filePath(name), filter));
}

/// A folder that is itself the thing chosen (a Scrivener project, a folder of works): the next time shows it among its neighbours.
inline QString openFolder(QWidget* parent, const QString& key, const QString& title)
{
    return keepParent(key, QFileDialog::getExistingDirectory(parent, title, start(key),
                                                             QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks));
}

/// A folder to put something in: the next time opens in it.
inline QString placeIn(QWidget* parent, const QString& key, const QString& title, const QString& otherwise = {})
{
    const QString f = QFileDialog::getExistingDirectory(parent, title, start(key, otherwise),
                                                        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (!f.isEmpty()) { keep(key, f); }
    return f;
}

} // namespace LastFolder
