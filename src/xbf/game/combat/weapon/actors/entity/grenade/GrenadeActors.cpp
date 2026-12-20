#include "xbf/game/combat/weapon/actors/entity/grenade/GrenadeActors.h"

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/components/GrenadeComponent.h"
#include "xbf/game/combat/weapon/components/ProjectileReboundComponent.h"

namespace xbf::game {

Flashbang::Flashbang(ActorId entityId, int throwingType) : GrenadeEntityActor("flashbang", entityId) {
    applyThrowingType(throwingType);
}

void Flashbang::applyThrowingType(int throwingType) {
    setComponent(std::make_shared<ProjectileReboundComponent>(throwingType == 0 ? 0.6 : 0.2));
    setComponent(std::make_shared<GrenadeComponent>(GrenadeComponentData{
        .grenadeTypeId  = GrenadeTypeEnum::Flashbang,
        .executeDelay   = throwingType == 0 ? 40 : 20,
        .throwing_sound = "xblockfire.throwing_flash",
        .explode_sound  = "xblockfire.flash_explode",
        .bounce_sound   = "xblockfire.flash_bounce",
    }));
}

Fragmentation::Fragmentation(ActorId entityId, int throwingType) : GrenadeEntityActor("fragmentation", entityId) {
    applyThrowingType(throwingType);
}

void Fragmentation::applyThrowingType(int throwingType) {
    setComponent(std::make_shared<ProjectileReboundComponent>(throwingType == 0 ? 0.6 : 0.2));
    setComponent(std::make_shared<GrenadeComponent>(GrenadeComponentData{
        .grenadeTypeId  = GrenadeTypeEnum::Fragmentation,
        .executeDelay   = throwingType == 0 ? 40 : 20,
        .throwing_sound = "xblockfire.throwing_frag",
        .explode_sound  = "xblockfire.frag_explode",
        .bounce_sound   = "xblockfire.frag_bounce",
    }));
}

IncendiaryGrenade::IncendiaryGrenade(ActorId entityId, int throwingType)
: GrenadeEntityActor("incendiary_grenade", entityId) {
    applyThrowingType(throwingType);
}

void IncendiaryGrenade::applyThrowingType(int throwingType) {
    setComponent(std::make_shared<ProjectileReboundComponent>(throwingType == 0 ? 0.6 : 0.2));
    setComponent(std::make_shared<GrenadeComponent>(GrenadeComponentData{
        .grenadeTypeId  = GrenadeTypeEnum::IncendiaryGrenade,
        .executeDelay   = 0,
        .throwing_sound = "xblockfire.throwing_inc",
        .explode_sound  = "xblockfire.inc_explode",
        .bounce_sound   = "xblockfire.inc_bounce",
    }));
}

SmokeGrenade::SmokeGrenade(ActorId entityId, int throwingType) : GrenadeEntityActor("smoke_grenade", entityId) {
    applyThrowingType(throwingType);
}

void SmokeGrenade::applyThrowingType(int throwingType) {
    setComponent(std::make_shared<ProjectileReboundComponent>(throwingType == 0 ? 0.6 : 0.2));
    // Original quirk kept: the smoke grenade stores GrenadeTypeEnum.Flashbang (field never read).
    setComponent(std::make_shared<GrenadeComponent>(GrenadeComponentData{
        .grenadeTypeId  = GrenadeTypeEnum::Flashbang,
        .executeDelay   = throwingType == 0 ? 70 : 40,
        .throwing_sound = "xblockfire.throwing_smoke",
        .explode_sound  = "xblockfire.smoke_explode",
        .bounce_sound   = "xblockfire.smoke_bounce",
    }));
}

} // namespace xbf::game
