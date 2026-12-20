#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// actors/entity/grenade/{Flashbang,Fragmentation,IncendiaryGrenade,SmokeGrenade}.ts, one class each in the original.
// `throwingType` = native entity property grenade:throwing_type (0 = overhand, 1 = underhand). Components are
// derived from it; setThrowingType() rebuilds them (the throwing type is re-read lazily one tick after spawn).
class GrenadeEntityActor : public EntityActor {
public:
    void setThrowingType(int throwingType) { applyThrowingType(throwingType); }

protected:
    GrenadeEntityActor(std::string typeId, ActorId entityId) : EntityActor(std::move(typeId), entityId) {}
    virtual void applyThrowingType(int throwingType) = 0;
};

class Flashbang : public GrenadeEntityActor {
public:
    Flashbang(ActorId entityId, int throwingType);

private:
    void applyThrowingType(int throwingType) override;
};

class Fragmentation : public GrenadeEntityActor {
public:
    Fragmentation(ActorId entityId, int throwingType);

private:
    void applyThrowingType(int throwingType) override;
};

class IncendiaryGrenade : public GrenadeEntityActor {
public:
    IncendiaryGrenade(ActorId entityId, int throwingType);

private:
    void applyThrowingType(int throwingType) override;
};

class SmokeGrenade : public GrenadeEntityActor {
public:
    SmokeGrenade(ActorId entityId, int throwingType);

private:
    void applyThrowingType(int throwingType) override;
};

} // namespace xbf::game
