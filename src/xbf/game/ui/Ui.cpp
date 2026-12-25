#include "xbf/game/ui/Ui.h"

#include "xbf/game/ui/form/lobby/LobbyMenuListener.h"
#include "xbf/game/ui/form/shop/ShopListener.h"
#include "xbf/game/ui/form/watch/TeammateList.h"
#include "xbf/game/ui/hud/views/WeaponView.h"

namespace xbf::game::Ui {

void init() {
    ShopListener::init();
    LobbyMenuListener::init();
    TeammateList::init();
    WeaponView::init();
}

void shutdown() {
    WeaponView::shutdown();
    TeammateList::shutdown();
    LobbyMenuListener::shutdown();
    ShopListener::shutdown();
}

} // namespace xbf::game::Ui
