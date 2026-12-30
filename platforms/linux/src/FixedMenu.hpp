#pragma once

#include <QAction>
#include <QMenu>
#include <QStringList>

// The destination menu lists every command of its place, on every platform (`ScriviCore/tests/fixtures/destination_menus.txt`):
// one that does not apply to what is chosen is grey, never absent. A cover's own menu, at the cover, shows only what applies.
namespace FixedMenu {

/// Adds `from`'s commands to `menu`, as `names` lists them; one that `from` lacks is added grey. "-" is a line; "a|b" either name
/// (the first is shown grey); ">a" opens a submenu. `from` belongs to `menu`.
inline void add(QMenu* menu, const QMenu* from, const QStringList& names)
{
    for (const QString& entry : names) {
        if (entry == QLatin1String("-")) { menu->addSeparator(); continue; }
        const bool sub = entry.startsWith(QLatin1Char('>'));
        const QStringList either = entry.mid(sub ? 1 : 0).split(QLatin1Char('|'));
        QAction* found = nullptr;
        for (QAction* a : from->actions()) {
            if (found == nullptr && !a->isSeparator() && either.contains(a->text())) { found = a; }
        }
        if (found != nullptr) { menu->addAction(found); }
        else if (sub) { menu->addMenu(either.first())->setEnabled(false); }
        else { menu->addAction(either.first())->setEnabled(false); }
    }
}

} // namespace FixedMenu
