#include "xbf/game/core/c4/states/Planted.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/explosion/ExplosionSystem.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/c4/HoldToUse.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/bombplant/C4Planted.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/RoomAudience.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <memory>
#include <string>

namespace xbf::game {

namespace {

constexpr double      DEFUSE_RANGE          = 1.5;
constexpr double      DEFUSE_MAX_RANGE      = 3; // once begun: with a high ping the player stops late
constexpr int         DEFUSING_TIME         = 6 * 20;
constexpr const char* C4_BEEP_SOUND_ID      = "xblockfire.c4_beep";
constexpr const char* C4_EXPLOSION_SOUND_ID = "xblockfire.c4_explosion";
constexpr const char* C4_DEFUSED_SOUND_ID   = "xblockfire.c4_defused";
constexpr const char* C4_DEFUSING_SOUND_ID  = "xblockfire.defusing";

bool isLivingDefender(Player& player) {
    return MemberManager::isFighting(player) && MemberManager::getPlayerTeam(player) == TeamEnum::Defender;
}

bool canDefuse(Actor* c4Entity, Player& player, double range) {
    return c4Entity && isLivingDefender(player) && dimensionOf(*c4Entity) == dimensionOf(player)
        && xbf::math::distance(location(player), location(*c4Entity)) <= range;
}

} // namespace

void C4PlantedState::on_entry() {
    // Only the message: the use itself is never cancelled (HoldToUse.h).
    mItemUseSub = events::itemUse().subscribe([this](events::ItemUse& ev) {
        if (&Rooms::of(ev.player) != &room()) return;
        if (typeOf(ev.item) != ItemIds::Defuser || prop::isShownItem(ev.item) || canDefuse(c4(), ev.player, DEFUSE_RANGE)) return;
        char const* reason = isLivingDefender(ev.player) ? "c4.defuse.no_range" : "c4.defuse.not_defender";
        gameEvents::playerHint().emit({ev.player, cat(FC::Red, L::translate(reason)), 40});
    });

    Actor* entity = spawnEntity(mDimension, EntityIds::PlantedC4, mPosition);
    if (entity) mEntity = actorIdOf(*entity);
    else xbf::logger().error("C4: failed to spawn {}", EntityIds::PlantedC4);

    if (room().phases().getPhase().phaseId() == BombPlantPhaseEnum::Action) {
        room().phases().updatePhase(std::make_unique<C4PlantedPhase>());
    }
}

void C4PlantedState::on_running() {
    if (updateDefusing()) return;

    Actor* entity = c4();
    Vec3   loc    = entity ? location(*entity) : mPosition;

    int beepInterval = 3;
    if (mCurrentTick > mFullTime / 2.0) beepInterval = 20;
    else if (mCurrentTick > mFullTime / 3.0) beepInterval = 10;
    else if (mCurrentTick > mFullTime / 6.0) beepInterval = 5;

    // Defenders do not see the C4 through walls, so it is easier to locate: a red flash with each beep (faster as
    // the timer runs down) and a steady column of smoke. Both are depth tested, not visible through walls.
    Vec3 top = xbf::math::add(loc, Vec3{0, 0.3f, 0});
    if (mCurrentTick % beepInterval == 0) {
        RoomAudience::sound(room().id(), mDimension, C4_BEEP_SOUND_ID, top, 5);
        RoomAudience::particle(room().id(), mDimension, "xblockfire:c4_blink", top);
    }
    if (mCurrentTick % 3 == 0) RoomAudience::particle(room().id(), mDimension, "xblockfire:c4_smoke", top);

    mCurrentTick--;
    if (mCurrentTick <= 0) {
        RoomAudience::sound(room().id(), mDimension, C4_EXPLOSION_SOUND_ID, loc, 3);

        ExplosionSystemOptions options;
        options.dimension     = mDimension;
        options.location      = loc;
        options.radius        = 20;
        options.maxDamage     = 999;
        options.minDamage     = 40;
        options.weapon        = "c4";
        options.particleCount = 6;
        options.obstacleBlocked = false;
        options.room          = room().id();
        ExplosionSystem::explode(options);

        // Not when the match is already over: its result stays on the screen.
        if (room().phases().getPhase().phaseId() == BombPlantPhaseEnum::C4Planted)
            gameEvents::roundDecided().emit({room().id(), TeamEnum::Attacker, RoundEndReason::Exploded});
        room().c4().updateState(std::make_unique<C4IdleState>());
    }
}

void C4PlantedState::on_exit() {
    if (mItemUseSub) events::itemUse().unsubscribe(mItemUseSub);
    mItemUseSub = 0;

    if (mDefuser) HoldToUse::stop(*mDefuser);
    mDefuser.reset();

    if (mEntity) {
        if (auto* entity = findActor(*mEntity)) {
            if (isValid(entity)) removeEntity(*entity);
        }
    }
}

std::optional<C4Work> C4PlantedState::work() const {
    if (!mDefuser) return std::nullopt;
    return C4Work{*mDefuser, mDefuseTicksLeft, DEFUSING_TIME};
}

Actor* C4PlantedState::c4() const {
    Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
    return entity && isValid(entity) ? entity : nullptr; // killed or unloaded
}

bool C4PlantedState::updateDefusing() {
    for (auto* player : room().players({.team = TeamEnum::Defender})) {
        PlayerId id = idOf(*player);
        if (mDefuser == id || !HoldToUse::isHolding(*player, ItemIds::Defuser)) continue;
        if (!canDefuse(c4(), *player, DEFUSE_RANGE)) continue;
        if (mDefuser) { // takes over when the other one stops
            gameEvents::playerHint().emit({*player, cat(FC::Yellow, L::translate("c4.defuse.busy")), 2});
            continue;
        }
        mDefuser         = id;
        mDefuseTicksLeft = DEFUSING_TIME;
        HoldToUse::start(*player);
        RoomAudience::sound(room().id(), dimensionOf(*player), C4_DEFUSING_SOUND_ID, location(*player), 5);
    }
    if (!mDefuser) return false;

    auto* player  = findPlayer(*mDefuser);
    bool  holding = player && HoldToUse::isHolding(*player, ItemIds::Defuser);
    if (holding && canDefuse(c4(), *player, DEFUSE_MAX_RANGE)) {
        if (--mDefuseTicksLeft > 0) return false;
        completeDefusing(*player);
        return true;
    }
    if (holding && isLivingDefender(*player))
        gameEvents::playerHint().emit({*player, cat(FC::Red, L::translate("c4.defuse.interrupted")), 40});
    HoldToUse::stop(*mDefuser);
    mDefuser.reset();
    return false;
}

void C4PlantedState::completeDefusing(Player& player) {
    // Not when the round has just been decided: then the C4 is only removed.
    if (room().phases().getPhase().phaseId() == BombPlantPhaseEnum::C4Planted && !room().phases().isPhaseTransitioning()) {
        room().stats().addDefuse(player);
        gameEvents::c4Defused().emit(player);
        endRound(room(), {room().id(), TeamEnum::Defender, RoundEndReason::Defused});
    }
    room().c4().updateState(std::make_unique<C4IdleState>());
    Sound::playTo(C4_DEFUSED_SOUND_ID, room().players());
}

} // namespace xbf::game
