#include "xbf/api/Server.h"

#include "xbf/api/Mod.h"

#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/server/ServerLevel.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/ServerCommandOrigin.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/dimension/Dimension.h"

#include <format>

namespace xbf {

ll::io::Logger& logger() { return self().getLogger(); }

Level* level() {
    auto lv = ll::service::getLevel();
    return lv ? lv.as_ptr() : nullptr;
}

PlayerId    idOf(Player const& player) { return player.getOrCreateUniqueID().rawID; }
ActorId     actorIdOf(Actor const& actor) { return actor.getOrCreateUniqueID().rawID; }
std::string nameOf(Player const& player) { return player.getRealName(); }

bool isOperator(Player& player) { return player.getCommandPermissionLevel() >= CommandPermissionLevel::GameDirectors; }

std::string xuidOf(Player const& player) { return player.getXuid(); }

bool onMobile(Player const& player) {
    BuildPlatform platform = player.mBuildPlatform;
    return platform == BuildPlatform::Google || platform == BuildPlatform::IOS || platform == BuildPlatform::Amazon;
}

std::optional<int> pingOf(Player const& player) {
    if (player.isSimulatedPlayer()) return std::nullopt;
    auto status = player.getNetworkStatus();
    if (!status) return std::nullopt;
    // Over NetherNet the average can stay 0 (LegacyScriptEngine issue 408).
    auto average = status->mAveragePing->count();
    return (int)(average > 0 ? average : status->mCurrentPing->count());
}

std::string connectionInfo(Player const& player) {
    auto status = player.getNetworkStatus();
    if (!status) return "no connection";
    return std::format(
        "ping {} ms, average {} ms{}", status->mCurrentPing->count(), status->mAveragePing->count(), status->mUsingRelays ? ", relayed" : ""
    );
}

Player* findPlayer(PlayerId id) {
    auto* lv = level();
    if (!lv) return nullptr;
    ActorUniqueID uid;
    uid.rawID = id;
    return lv->getPlayer(uid);
}

Player* findPlayerByName(std::string const& name) {
    for (auto* p : allPlayers()) {
        if (p->getRealName() == name) return p;
    }
    return nullptr;
}

Actor* findActor(ActorId id) {
    auto* lv = level();
    if (!lv) return nullptr;
    ActorUniqueID uid;
    uid.rawID = id;
    return lv->fetchEntity(uid, false);
}

std::vector<Player*> allPlayers() {
    std::vector<Player*> out;
    auto*                lv = level();
    if (!lv) return out;
    lv->forEachPlayer([&](Player& p) {
        out.push_back(&p);
        return true;
    });
    return out;
}

std::vector<Player*> playersInDimension(int dimId) {
    std::vector<Player*> out;
    for (auto* p : allPlayers()) {
        if ((int)p->getDimensionId() == dimId) out.push_back(p);
    }
    return out;
}

BlockSource* blockSource(int dimId) {
    auto* lv = level();
    if (!lv) return nullptr;
    auto dim = lv->getDimension(DimensionType{dimId}).lock();
    if (!dim) return nullptr;
    return &dim->getBlockSourceFromMainChunkSource();
}

std::string blockTypeAt(int dimId, BlockPos const& pos) {
    auto* bs = blockSource(dimId);
    return bs ? bs->getBlock(pos).getTypeName() : std::string();
}

bool runCommand(std::string const& command) {
    auto* lv = level();
    if (!lv) return false;
    ServerCommandOrigin origin("xblockfire", *static_cast<ServerLevel*>(lv), CommandPermissionLevel::Internal, DimensionType{0});
    auto out = ll::command::CommandRegistrar::getServerInstance().executeCommand(command, origin);
    return out.mSuccessCount > 0;
}

void setImmediateRespawn(bool on) { runCommand(on ? "gamerule doimmediaterespawn true" : "gamerule doimmediaterespawn false"); }

std::string target(Player const& player) {
    std::string name = player.getRealName();
    std::string escaped;
    for (char c : name) {
        if (c == '"' || c == '\\') escaped.push_back('\\');
        escaped.push_back(c);
    }
    return "\"" + escaped + "\"";
}

Vec3 defaultSpawnLocation() {
    auto* lv = level();
    if (!lv) return Vec3{0, 64, 0};
    BlockPos pos = lv->getDefaultSpawn();
    if (pos.y > 32000 || pos.y < -1000) pos = lv->getSharedSpawnPos();
    if (pos.y > 32000 || pos.y < -1000) pos.y = 64;
    return Vec3{(float)pos.x + 0.5f, (float)pos.y, (float)pos.z + 0.5f};
}

} // namespace xbf
