#include "xbf/api/Output.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Server.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/NetworkIdentifierWithSubId.h"
#include "mc/network/PacketSender.h"
#include "mc/deps/minecraft_camera/CameraShakeAction.h"
#include "mc/deps/minecraft_camera/CameraShakeType.h"
#include "mc/network/packet/BossEventPacket.h"
#include "mc/network/packet/CameraShakePacket.h"
#include "mc/network/packet/CameraShakePacketPayload.h"
#include "mc/network/packet/ClientboundCloseFormPacket.h"
#include "mc/network/packet/MovePlayerPacket.h"
#include "mc/network/packet/PlaySoundPacket.h"
#include "mc/network/packet/RemoveObjectivePacket.h"
#include "mc/network/packet/SetActorDataPacket.h"
#include "mc/network/packet/SetDisplayObjectivePacket.h"
#include "mc/network/packet/SetScorePacket.h"
#include "mc/network/packet/SetTitlePacket.h"
#include "mc/network/packet/SpawnParticleEffectPacket.h"
#include "mc/network/packet/StopSoundPacket.h"
#include "mc/util/MolangScriptArg.h"
#include "mc/util/MolangVariableMap.h"
#include "mc/world/actor/ActorDataIDs.h"
#include "mc/world/actor/DataItem.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/Level.h"

#include <cmath>
#include <format>
#include <memory>

namespace xbf {

void sendMessage(Player& player, std::string const& text) { player.sendMessage(text); }

namespace {
std::shared_ptr<SetTitlePacket> newTitlePacket() {
    return std::static_pointer_cast<SetTitlePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetTitle));
}

void sendTitlePart(Player& player, SetTitlePacketPayload::TitleType type, std::string const& text) {
    auto pkt        = newTitlePacket();
    pkt->mType      = type;
    pkt->mTitleText = text;
    pkt->sendTo(player);
}
} // namespace

void setActionBar(Player& player, std::string const& text) {
    sendTitlePart(player, SetTitlePacketPayload::TitleType::Actionbar, text);
}

void setTitle(Player& player, std::string const& title, std::string const& subtitle, int fadeIn, int stay, int fadeOut) {
    auto times          = newTitlePacket();
    times->mType        = SetTitlePacketPayload::TitleType::Times;
    times->mFadeInTime  = fadeIn;
    times->mStayTime    = stay;
    times->mFadeOutTime = fadeOut;
    times->sendTo(player);
    sendTitlePart(player, SetTitlePacketPayload::TitleType::Subtitle, subtitle);
    sendTitlePart(player, SetTitlePacketPayload::TitleType::Title, title);
}

void setSubtitle(Player& player, std::string const& subtitle) {
    sendTitlePart(player, SetTitlePacketPayload::TitleType::Subtitle, subtitle);
}

namespace {
void sendBossEvent(Player& player, BossEventUpdateType type, std::string const& text) {
    auto pkt = std::static_pointer_cast<BossEventPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::BossEvent));
    pkt->mBossID        = player.getOrCreateUniqueID(); // an entity the client always has: its own player
    pkt->mEventType     = type;
    pkt->mHealthPercent = 1.0f;
    pkt->mName->mUnredactedString = text;
    pkt->sendTo(player);
}
} // namespace

void setBossBarText(Player& player, std::string const& text) {
    // Remove + Add instead of a name update: right even if the client dropped the bar in the meantime.
    sendBossEvent(player, BossEventUpdateType::Remove, "");
    if (!text.empty()) sendBossEvent(player, BossEventUpdateType::Add, text);
}

void changeBossBarText(Player& player, std::string const& text) { sendBossEvent(player, BossEventUpdateType::UpdateName, text); }

void setPlayerList(Player& player, std::vector<ListRow> const& rows) {
    constexpr char const*  OBJECTIVE = "xblockfire_list"; // only the clients know it
    constexpr std::int64_t FIRST_ID  = 1'000'000'000;     // clear of the ids that the server's scoreboard gives out
    auto remove = std::static_pointer_cast<RemoveObjectivePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::RemoveObjective));
    remove->mObjectiveName = OBJECTIVE;
    remove->sendTo(player);
    if (rows.empty()) return;

    auto show = std::static_pointer_cast<SetDisplayObjectivePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetDisplayObjective));
    show->mDisplaySlotName      = "list";
    show->mObjectiveName        = OBJECTIVE;
    show->mObjectiveDisplayName = OBJECTIVE;
    show->mCriteriaName         = "dummy";
    show->mSortOrder            = ObjectiveSortOrder::Descending;
    show->sendTo(player);

    auto scores = std::static_pointer_cast<SetScorePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetScore));
    int  score  = (int)rows.size();
    for (auto const& row : rows) {
        ChangeFakePlayerScore entry;
        entry.mScoreboardId->mRawID       = FIRST_ID + row.id;
        entry.mScoreboardId->mIdentityDef = nullptr;
        entry.mObjectiveName              = OBJECTIVE;
        entry.mScoreValue                 = score--;
        entry.mFakePlayerName             = row.text;
        scores->mScoreInfo->push_back(entry);
    }
    scores->sendTo(player);
}

void setVariantFor(Player& viewer, Player& target, int variant) {
    auto pkt = std::static_pointer_cast<SetActorDataPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetActorData));
    pkt->mId = target.getRuntimeID();
    pkt->mPackedItems->emplace_back(DataItem::create(ActorDataIDs::Variant, variant));
    pkt->sendTo(viewer);
}

namespace {
// One call for all: the packet is encoded once.
void sendToAll(std::vector<Player*> const& players, Packet& packet) {
    std::vector<NetworkIdentifierWithSubId> clients;
    clients.reserve(players.size());
    for (auto* p : players) clients.push_back({p->getNetworkIdentifier(), p->getClientSubId()});
    level()->getPacketSender()->sendToClients(clients, packet);
}

std::shared_ptr<PlaySoundPacket> makeSound(std::string const& id, Vec3 const& pos, float volume, float pitch) {
    auto pkt   = std::static_pointer_cast<PlaySoundPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::PlaySound));
    pkt->mName = id;
    // Network position is stored as block-pos * 8.
    pkt->mPos       = BlockPos{(int)std::floor(pos.x * 8.0f), (int)std::floor(pos.y * 8.0f), (int)std::floor(pos.z * 8.0f)};
    pkt->mVolume    = volume;
    pkt->mPitch     = pitch;
    pkt->mLoopCount = 0;
    pkt->mBypassListenerRangeCheck = false;
    return pkt;
}
} // namespace

void playSound(Player& player, std::string const& id, SoundOptions const& options) {
    Vec3 pos = options.location ? *options.location : player.getHeadPos();
    makeSound(id, pos, options.volume, options.pitch)->sendTo(player);
}

void playSoundFor(std::vector<Player*> const& players, std::string const& id, Vec3 const& location, float volume, float pitch) {
    if (!players.empty()) sendToAll(players, *makeSound(id, location, volume, pitch));
}

void playSoundAt(int dimId, std::string const& id, Vec3 const& location, float volume, float pitch) {
    playSoundFor(playersInDimension(dimId), id, location, volume, pitch);
}

void stopSound(Player& player, std::string const& id) {
    auto  base            = MinecraftPackets::createPacket(MinecraftPacketIds::StopSound);
    auto& pkt             = static_cast<StopSoundPacket&>(*base);
    pkt.mName             = id;
    pkt.mStopAll          = false;
    pkt.mStopMusicLegacy  = false;
    pkt.sendTo(player);
}

namespace {
// MolangVariableMap's default constructor is not exported by BDS. An empty map is two empty
// std::vectors + false, which is all-zero bytes with MSVC's release STL, so copy from a zeroed image.
MolangVariableMap const& emptyMolangMap() {
    alignas(MolangVariableMap) static unsigned char storage[sizeof(MolangVariableMap)] = {};
    return *reinterpret_cast<MolangVariableMap const*>(storage);
}

std::shared_ptr<SpawnParticleEffectPacket>
makeParticle(int dimId, std::string const& id, Vec3 const& pos, MolangFloats const& vars) {
    auto pkt = std::static_pointer_cast<SpawnParticleEffectPacket>(
        MinecraftPackets::createPacket(MinecraftPacketIds::SpawnParticleEffect)
    );
    pkt->mVanillaDimensionId = (uchar)dimId;
    pkt->mActorId            = ActorUniqueID{};
    pkt->mActorId->rawID     = -1;
    pkt->mPos                = pos;
    pkt->mEffectName         = id;
    if (!vars.empty()) {
        pkt->mMolangVariables->emplace(emptyMolangMap());
        for (auto const& [name, value] : vars)
            (*pkt->mMolangVariables)->setMolangVariable(HashedString(name), MolangScriptArg(value));
    }
    return pkt;
}
} // namespace

void spawnParticle(int dimId, std::string const& id, Vec3 const& pos, MolangFloats const& vars) {
    spawnParticleFor(playersInDimension(dimId), id, pos, vars);
}

void spawnParticleFor(
    std::vector<Player*> const& players,
    std::string const&          id,
    Vec3 const&                 pos,
    MolangFloats const&         vars
) {
    if (players.empty()) return;
    sendToAll(players, *makeParticle((int)players.front()->getDimensionId(), id, pos, vars));
}

void cameraShake(Player& player, float intensity, float seconds, bool rotational) {
    // Sent directly (was a "camerashake add" command): no command parsing and no player selector per shot.
    auto pkt = std::static_pointer_cast<CameraShakePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::CameraShake));
    pkt->mIntensity   = intensity;
    pkt->mSeconds     = seconds;
    pkt->mShakeType   = rotational ? CameraShakeType::Rotational : CameraShakeType::Positional;
    pkt->mShakeAction = CameraShakeAction::Add;
    pkt->sendTo(player);
}

void cameraFade(Player& player, float fadeIn, float hold, float fadeOut, float r, float g, float b) {
    runCommand(std::format(
        "camera {} fade time {} {} {} color {} {} {}",
        target(player),
        fadeIn,
        hold,
        fadeOut,
        (int)std::lround(r * 255.0f),
        (int)std::lround(g * 255.0f),
        (int)std::lround(b * 255.0f)
    ));
}

void cameraFov(Player& player, float degrees, float easeTime) {
    runCommand(std::format("camera {} fov_set {} {} linear", target(player), degrees, easeTime));
}

void clearCameraFov(Player& player) { runCommand(std::format("camera {} fov_clear", target(player))); }

void setCameraPreset(Player& player, std::string const& preset) {
    runCommand(std::format("camera {} set {}", target(player), preset));
}

void hideHudElements(Player& player, std::vector<std::string> const& elements) {
    for (auto const& e : elements) runCommand(std::format("hud {} hide {}", target(player), e));
}

void showHudElement(Player& player, std::string const& element) {
    runCommand(std::format("hud {} reset {}", target(player), element));
}

void closeAllForms(Player& player) {
    // ClientboundCloseFormPacket is registered as packet id ClientboundCloseScreen (310).
    auto pkt = MinecraftPackets::createPacket(MinecraftPacketIds::ClientboundCloseScreen);
    if (pkt) pkt->sendTo(player);
}

void movePlayerView(Player& player, Vec3 const& pos, Vec2 const& rot) {
    using PositionMode = PlayerPositionModeComponent::PositionMode;
    auto pkt = std::static_pointer_cast<MovePlayerPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::MovePlayer));
    // Teleport: with Normal the client walks there, and its own physics get in the way.
    static_cast<MovePlayerPacketPayload&>(*pkt) = MovePlayerPacketPayload(player, PositionMode::Teleport, 0, 1);
    Vec3 at = pos;
    at.y += player.getPosition().y - location(player).y; // the packet counts from the eyes
    pkt->mPos      = at;
    pkt->mRot      = rot;
    pkt->mYHeadRot = rot.y;
    pkt->sendTo(player);
}

void setBodyShown(Player& viewer, Player& target, bool shown) {
    constexpr ushort SCALE = 38; // "Reserved" in ActorDataIDs
    auto pkt = std::static_pointer_cast<SetActorDataPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetActorData));
    pkt->mId = target.getRuntimeID();
    pkt->mPackedItems->emplace_back(DataItem::create(SCALE, shown ? 1.0f : 0.01f));
    // The name would be as large as ever.
    pkt->mPackedItems->emplace_back(DataItem::create(ActorDataIDs::Name, shown ? std::string(target.getNameTag()) : std::string()));
    pkt->sendTo(viewer);
}

} // namespace xbf
