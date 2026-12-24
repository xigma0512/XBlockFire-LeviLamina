#pragma once

#include "xbf/api/Items.h"

#include <map>
#include <string>
#include <vector>

namespace fake {

// What an ItemStack of the tests holds instead of an engine item.
struct ItemData {
    std::string                        type;
    int                                amount = 0;
    ItemLockMode                       lock   = ItemLockMode::None;
    bool                               keepOnDeath = false;
    std::string                        name;
    std::vector<std::string>           lore;
    std::map<std::string, std::string> data;
};
ItemData& dataOf(ItemStack const& item);

// Every entry prints a message and ends the program.
void const* actorVtable();

} // namespace fake
