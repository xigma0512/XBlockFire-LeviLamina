#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/ui/form/common/CardText.h"
#include "xbf/game/util/FormatCode.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

// One page of the admin menu in the layout of the resource pack: tabs on the left, the page next to them.
namespace xbf::game::AdminPage {

// ---- must match tools/rp/gen_shop_form.py ----
// From top to bottom; what a page does not use takes no room.
enum class Place : char {
    Tab     = 'N',
    Score   = 'Q', // only a text, of two lines
    Wide    = 'W', // one below the other, over the whole width
    Column1 = 'M', // three columns
    Column2 = 'G',
    Column3 = 'K',
    Left    = 'L', // two columns
    Right   = 'R',
    // Three columns of single lines, which can be scrolled. Only on a page with `lists`, below one wide card.
    List1 = 'I',
    List2 = 'J',
    List3 = 'U',
};

struct Card {
    Place                        place;
    std::string                  name;
    std::function<void(Player&)> onClick; // none: CardState::Heading, in the lists
    std::string                  detail;  // second line
    CardState                    state     = CardState::Available;
    char const*                  nameColor = FC::White;
};

struct Page {
    std::vector<Card> cards;
    // Of the columns, and Place::Score. Columns next to each other need one each, which may be empty, or none.
    std::vector<std::pair<Place, std::string>> headings;
    std::string                                result; // of what was done last, or a note; next to the title
    bool                                       lists = false;
    std::string                                title;  // empty: that of the admin menu
    std::function<void(Player&)>               onBusy; // the client had another screen open and did not show the page
};

void show(Player& player, Page const& page);

} // namespace xbf::game::AdminPage
