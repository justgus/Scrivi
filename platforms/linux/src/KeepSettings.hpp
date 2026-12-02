#pragma once

class KeepModel;
class QTabWidget;

// EP-066 S5a (SP-258, T-0760): Edit ▸ Settings…'s General tab (At startup, Q8) and Keep tab (Q7) — the Mac's
// GeneralSettingsView and KeepSettingsView; the Weave group SP-259 (T-0765). Both are this device's, kept in keep-preferences.json by the Keep's model;
// each change shows at once. Tabs in the Mac's order: General, Pen Names, Keep.
namespace KeepSettings {

void addTabs(QTabWidget* tabs, KeepModel* keep);

}   // namespace KeepSettings
