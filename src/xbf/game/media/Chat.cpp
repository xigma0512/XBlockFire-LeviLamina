#include "xbf/game/media/Chat.h"

#include "xbf/api/Output.h"
#include "xbf/game/util/FormatCode.h"

namespace xbf::game::Chat {

void announce(std::string const& message, Targets const& target) {
    auto text = cat(FC::Bold, FC::Gray, "> ", message);
    for (auto* p : target.resolve()) sendMessage(*p, text);
}

} // namespace xbf::game::Chat
