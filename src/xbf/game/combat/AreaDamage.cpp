#include "xbf/game/combat/AreaDamage.h"

#include "xbf/api/Actors.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game {

namespace {
constexpr const char* PLAYER_HURT_SOUND_ID = "game.player.hurt";
}

void applyAreaDamage(
    Player&                 player,
    double                  damage,
    std::optional<PlayerId> attacker,
    std::string const&      weapon
) {
    if (InvincibilitySystem::isInvincible(player)) return;
    if (auto* source = attacker ? findPlayer(*attacker) : nullptr) {
        combatRules().countDamage(*source, player, damage);
        if (MemberManager::getPlayerTeam(*source) != MemberManager::getPlayerTeam(player)) gameEvents::playerHurt().emit({player, *source, false});
    }
    double current = currentHealth(player);
    if (current - damage > 0) {
        setHealth(player, (float)(current - damage));
    } else {
        std::optional<ActorId> attackerId;
        if (attacker) attackerId = *attacker;
        gameEvents::playerDied().emit(PlayerDiedEvent{idOf(player), attackerId, false, weapon});
    }

    xbf::applyDamage(player, 0.001f);
    Sound::playOwn(PLAYER_HURT_SOUND_ID, player);
}

} // namespace xbf::game
