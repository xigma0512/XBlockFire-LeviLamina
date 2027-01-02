#include "xbf/game/ui/form/admin/AdminPage.h"

#include "xbf/game/util/Lang.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <cstddef>

namespace xbf::game::AdminPage {

namespace {
// ---- must match tools/rp/gen_shop_form.py ----
constexpr char const* TITLE_MARKER       = "§s§h§o§p§1§r";
constexpr char const* TITLE_MARKER_LISTS = "§3§r"; // after it
} // namespace

void show(Player& player, Page const& page) {
    ll::form::SimpleForm form{
        cat(TITLE_MARKER, page.lists ? TITLE_MARKER_LISTS : "", page.title.empty() ? L::translate("admin.title") : page.title),
        page.result
    };
    std::vector<std::function<void(Player&)>> clicks;
    for (auto const& card : page.cards) {
        form.appendButton(cardText((char)card.place, card.state, card.name, card.detail, card.nameColor, FC::Gray));
        clicks.push_back(card.onClick);
    }
    for (auto const& [place, text] : page.headings)
        form.appendButton(cat("xt", std::string(1, (char)place), "H:", text));
    form.sendTo(player, [clicks = std::move(clicks), busy = page.onBusy](Player& p, int selection, ll::form::FormCancelReason reason) {
        if (selection < 0 && reason == ModalFormCancelReason::UserBusy && busy) busy(p);
        if (selection >= 0 && (std::size_t)selection < clicks.size() && clicks[(std::size_t)selection])
            clicks[(std::size_t)selection](p);
    });
}

} // namespace xbf::game::AdminPage
