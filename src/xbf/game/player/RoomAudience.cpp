#include "xbf/game/player/RoomAudience.h"

#include "xbf/api/Actors.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::RoomAudience {

std::vector<Player*> of(RoomId room, int dimension) {
    auto players = MemberManager::getPlayers(room);
    std::erase_if(players, [dimension](Player* player) { return dimensionOf(*player) != dimension; });
    return players;
}

void particle(RoomId room, int dimension, std::string const& id, Vec3 const& at, MolangFloats const& vars) {
    spawnParticleInWorld(of(room, dimension), id, at, vars);
}

void sound(RoomId room, int dimension, std::string const& id, Vec3 const& at, float volume, float pitch) {
    playSoundFor(of(room, dimension), id, at, volume, pitch);
}

} // namespace xbf::game::RoomAudience
