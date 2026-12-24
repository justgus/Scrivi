#pragma once

#include <functional>

class KeepModel;
class QTabWidget;
class QVBoxLayout;
class QWidget;

// EP-066 S5a (SP-258, T-0760): Edit ▸ Settings…'s General tab (At startup, Q8) and Keep tab (Q7) — the Mac's
// GeneralSettingsView and KeepSettingsView; the Weave group SP-259 (T-0765). Both are this device's, kept in keep-preferences.json by the Keep's model;
// each change shows at once. Tabs in the Mac's order: General, Pen Names, Keep.
namespace KeepSettings {

void addTabs(QTabWidget* tabs, KeepModel* keep);

// EP-068 S4 (SP-282 Q7, Q8, T-0857): Settings ▸ Hall's own settings, below its editions folder — the Mac's HallSettingsView
// (HallTree.swift) and its keys, in this device's keep-preferences.json. Reduce Motion is the Keep's, shown here too (Q8). The
// tree's Ambient Activity (the breeze) comes in S5 with the breeze.
inline constexpr const char* kHallProminence = "scrivi.hall.tree.prominence.v1";        // subtle · normal · bold
inline constexpr const char* kHallDetail = "scrivi.hall.tree.detail.v1";                // simple · balanced · rich
inline constexpr const char* kHallHemisphere = "scrivi.hall.hemisphere.v1";             // northern · southern
inline constexpr const char* kHallWeaveActivity = "scrivi.hall.weave.activity.v1";      // still · calm · lively
inline constexpr const char* kHallWeaveDensity = "scrivi.hall.weave.density.v1";        // sparse · normal · dense
inline constexpr const char* kHallWeaveResponsiveness = "scrivi.hall.weave.responsiveness.v1";   // off · gentle · lively
inline constexpr const char* kHallRest = "scrivi.hall.rest.v1";
inline constexpr const char* kHallTreeActivity = "scrivi.hall.tree.activity.v1";       // still · calm · lively (SP-283 Q7)
void addHallSettings(QVBoxLayout* layout, KeepModel* keep, QWidget* pane);

// EP-069 S2 (SP-285 Q7, T-0867): Settings ▸ Arcade — the Mac's ArcadeSettingsView less its Sky (S7's), its keys, in this
// device's keep-preferences.json: the Weave, then `arches` (the caller's: Spacing is the arrangement's, not a preference), Rest,
// and Restore Arcade Defaults, which resets only these and calls `restoreSpacing`.
inline constexpr const char* kArcadeWeaveActivity = "scrivi.arcade.weave.activity.v1";            // still · calm · lively
inline constexpr const char* kArcadeWeaveDensity = "scrivi.arcade.weave.density.v1";              // sparse · normal · dense
inline constexpr const char* kArcadeWeaveResponsiveness = "scrivi.arcade.weave.responsiveness.v1";   // off · gentle · lively
inline constexpr const char* kArcadeRest = "scrivi.arcade.rest.v1";
// [SP-291] Q6: Settings ▸ Arcade ▸ Sky, the Mac's keys (ArcadeSkySettings), per device.
inline constexpr const char* kArcadeSkyReference = "scrivi.arcade.sky.reference.v1";        // JSON {latitude, longitude}; "" simplified
inline constexpr const char* kArcadeSkyPlace = "scrivi.arcade.sky.place.v1";                // the chosen place's name; "" coordinates
inline constexpr const char* kArcadeSkyProminence = "scrivi.arcade.sky.prominence.v1";      // subtle · normal · vivid
inline constexpr const char* kArcadeSkyIllumination = "scrivi.arcade.sky.illumination.v1";  // off · low · normal · high
inline constexpr const char* kArcadeSkyShadow = "scrivi.arcade.sky.shadow.v1";              // off · low · normal · high
inline constexpr const char* kArcadeSkyConstellations = "scrivi.arcade.sky.constellations.v1";
void addArcadeSettings(QVBoxLayout* layout, KeepModel* keep, QWidget* pane, QWidget* arches, const std::function<void()>& restoreSpacing);

// EP-070 S1 (SP-304 Q7): Settings ▸ Trunk — the Ground's half of the Mac's TrunkSettings, its keys.
inline constexpr const char* kTrunkActivity = "scrivi.trunk.ground.activity.v1";       // still · calm · lively
inline constexpr const char* kTrunkProminence = "scrivi.trunk.ground.prominence.v1";   // faint · normal · strong
inline constexpr const char* kTrunkComplexity = "scrivi.trunk.ground.complexity.v1";   // simple · balanced · rich; unset: the Keep's
inline constexpr const char* kTrunkRest = "scrivi.trunk.rest.v1";
// SP-307 Q6: Discovery's half — how much each decides what sits together, 0–100.
struct TrunkWeight { const char* key; const char* name; int fallback; };
inline constexpr TrunkWeight kTrunkWeights[] = {{"scrivi.trunk.weight.relational.v1", "Relationships", 50},
                                                {"scrivi.trunk.weight.lexical.v1", "Words", 30},
                                                {"scrivi.trunk.weight.chance.v1", "Chance", 20}};
QWidget* trunkPane(KeepModel* keep, QWidget* parent);

}   // namespace KeepSettings
