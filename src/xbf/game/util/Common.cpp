#include "xbf/game/util/Common.h"

#include <random>

namespace xbf::game {

std::string randomUUID() {
    static std::mt19937_64 rng{std::random_device{}()};
    std::string            out = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
    for (auto& c : out) {
        if (c != 'x' && c != 'y') continue;
        unsigned r = (unsigned)(rng() & 0xF);
        unsigned v = (c == 'x') ? r : ((r & 0x3) | 0x8);
        c          = "0123456789abcdef"[v];
    }
    return out;
}

} // namespace xbf::game
