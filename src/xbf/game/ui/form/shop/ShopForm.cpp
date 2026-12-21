#include "xbf/game/ui/form/shop/ShopForm.h"

#include "xbf/game/util/FormatCode.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::ShopForm {

namespace {

// Must match tools/rp/gen_shop_form.py.
constexpr char const* TITLE_MARKER_FULL = "§s§h§o§p§b§r";
constexpr char const* TITLE_MARKER_GUNS = "§s§h§o§p§d§r";

char groupLetter(ShopProduct const& product) {
    switch (product.category) {
    case ShopCategoryId::Primary:
        switch (product.role) {
        case GunRole::Balanced: return 'P';
        case GunRole::Near: return 'C';
        case GunRole::Far: return 'F';
        }
        return 'P';
    case ShopCategoryId::Secondary: return 'S';
    case ShopCategoryId::Throwable: return 'T';
    case ShopCategoryId::Armor: return 'A';
    }
    return 'P';
}

std::string cardText(ShopCard const& card) {
    char        state      = 'N';
    char const* nameColor  = FC::White;
    char const* priceColor = FC::Yellow;
    if (card.state == ShopCardState::Owned) { // bright card: dark text
        state      = 'O';
        nameColor  = FC::Black;
        priceColor = FC::Black;
    } else if (card.state == ShopCardState::Unavailable) {
        state      = 'X';
        nameColor  = FC::Gray;
        priceColor = FC::Red;
    }
    std::string text = std::string("xs") + groupLetter(*card.product) + state + ":" + nameColor + card.name;
    if (!card.detail.empty()) text += std::string("\n") + priceColor + card.detail;
    return text;
}

} // namespace

void show(
    Player&                                            player,
    ShopLayout                                         layout,
    std::string const&                                 title,
    std::string const&                                 header,
    std::vector<ShopCard> const&                       cards,
    std::function<void(Player&, ShopCard const* card)> onSelect
) {
    ll::form::SimpleForm form{
        std::string(layout == ShopLayout::Full ? TITLE_MARKER_FULL : TITLE_MARKER_GUNS) + title,
        header
    };
    for (auto const& card : cards) form.appendButton(cardText(card), card.product->iconPath, "path");
    form.sendTo(
        player,
        [cards, onSelect = std::move(onSelect)](Player& p, int selection, ll::form::FormCancelReason) {
            bool valid = selection >= 0 && (std::size_t)selection < cards.size();
            onSelect(p, valid ? &cards[(std::size_t)selection] : nullptr);
        }
    );
}

} // namespace xbf::game::ShopForm
