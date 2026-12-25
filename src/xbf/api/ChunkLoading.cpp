#include "xbf/api/ChunkLoading.h"

#include "ll/api/memory/Hook.h"
#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/network/packet/NetworkStackLatencyPacket.h"
#include "mc/server/ChunkPositionAndDimension.h"
#include "mc/server/NetworkChunkPublisher.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/ChunkPos.h"
#include "mc/world/level/chunk/ChunkState.h"
#include "mc/world/level/chunk/ChunkViewSource.h"
#include "mc/world/level/chunk/LevelChunk.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <unordered_map>

namespace xbf {

namespace {
// Latency packets the clients have answered, by connection. Only connections that finished() has asked once.
std::unordered_map<NetworkIdentifier, std::uint64_t> gAnswers;

std::uint64_t answersOf(Player const& player) {
    auto it = gAnswers.find(player.getNetworkIdentifier());
    return it == gAnswers.end() ? 0 : it->second;
}
} // namespace

void ChunkLoading::forget(Player const& player) {
    // Split-screen players share the connection, which lasts until the first one leaves.
    if (player.getClientSubId() == SubClientId::PrimaryClient) gAnswers.erase(player.getNetworkIdentifier());
}

void ChunkLoading::forgetAll() { gAnswers.clear(); }

bool ChunkLoading::allSent(Player& player) const {
    auto const& publisher = player.mChunkPublisherView;
    if (!publisher || !publisher->mSource) return false;

    // The view follows the player some ticks after the teleport.
    Vec3            pos    = player.getPosition();
    BlockPos const& centre = publisher->mLastChunkUpdatePosition;
    if (std::hypot((double)pos.x - centre.x, (double)pos.z - centre.z) > 32) return false;

    int  x = (int)std::floor(pos.x / 16), z = (int)std::floor(pos.z / 16);
    int  radius = std::min(mRadius, (int)publisher->mLastChunkUpdateRadius / 16 - 2);
    auto inside = [&](int cx, int cz) { return (cx - x) * (cx - x) + (cz - z) * (cz - z) <= radius * radius; };

    for (auto const& [queued, chunk] : *publisher->mQueuedChunks) {
        if (inside(queued.mPos->x, queued.mPos->z)) return false;
    }
    for (int cx = x - radius; cx <= x + radius; ++cx) {
        for (int cz = z - radius; cz <= z + radius; ++cz) {
            if (!inside(cx, cz)) continue;
            auto chunk = publisher->mSource->getExistingChunk(ChunkPos{cx, cz});
            if (!chunk || chunk->mLoadState->load() != ChunkState::Loaded) return false;
        }
    }
    return true;
}

bool ChunkLoading::finished(Player& player) {
    if (player.isSimulatedPlayer()) return true;
    if (mStage == Stage::Sending && allSent(player)) {
        auto packet = std::static_pointer_cast<NetworkStackLatencyPacket>(
            MinecraftPackets::createPacket(MinecraftPacketIds::Ping)
        );
        packet->mCreateTime = std::chrono::steady_clock::now();
        packet->mFromServer = true;
        mAnswered           = gAnswers[player.getNetworkIdentifier()];
        packet->sendTo(player);
        mStage = Stage::Confirming;
    } else if (mStage == Stage::Confirming && answersOf(player) != mAnswered) {
        mStage = Stage::Done;
    }
    return mStage == Stage::Done;
}

} // namespace xbf

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfLatencyAnswerHook,
    HookPriority::Normal,
    ServerNetworkHandler,
    static_cast<void (ServerNetworkHandler::*)(NetworkIdentifier const&, NetworkStackLatencyPacket const&)>(
        &ServerNetworkHandler::$handle
    ),
    void,
    NetworkIdentifier const&         source,
    NetworkStackLatencyPacket const& packet
) {
    if (auto it = xbf::gAnswers.find(source); it != xbf::gAnswers.end()) ++it->second;
    origin(source, packet);
}
