#pragma once

#include "xbf/api/Server.h"

namespace xbf {

// Tells when the client of a player who was teleported far away has got the world around the new position: first the
// server must have sent every chunk within `radius` chunks, then the client must answer a packet sent after them.
class ChunkLoading {
public:
    explicit ChunkLoading(int radius) : mRadius(radius) {}

    // Call every tick until it returns true. Always true for simulated players.
    [[nodiscard]] bool finished(Player& player);

    static void forget(Player const& player); // call when the player leaves
    static void forgetAll();

private:
    enum class Stage { Sending, Confirming, Done };

    [[nodiscard]] bool allSent(Player& player) const;

    int           mRadius;
    Stage         mStage    = Stage::Sending;
    std::uint64_t mAnswered = 0; // answers of this player when the packet was sent
};

} // namespace xbf
