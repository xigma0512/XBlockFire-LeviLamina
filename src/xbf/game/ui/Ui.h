#pragma once

namespace xbf::game::Ui {

// ui/index.ts: imports the shop listener, lobby menu listener and weapon HUD views
// (BombPlantShop / DeathmatchShop have no side effects; GunFireCooldownView is initialised with the combat module).
void init();
void shutdown();

} // namespace xbf::game::Ui
