#pragma once

#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/components/Component.h"

#include <map>
#include <memory>
#include <string>

namespace xbf::game {

// actors/Actor.ts. The abstract TS base `Actor` is named ActorBase here so it does not clash with the BDS `::Actor`
// seen from inside this namespace.
class ActorBase {
public:
    virtual ~ActorBase() = default;

    const std::string typeId;
    const std::string uuid;

    [[nodiscard]] bool hasComponent(ComponentId componentId) const { return mComponents.contains(componentId); }

    // getComponent<GunMagazineComponent>() -> pointer or nullptr (TS `getComponent(id)` returning undefined).
    template <class T>
    [[nodiscard]] T* getComponent() const {
        auto it = mComponents.find(T::kId);
        return it == mComponents.end() ? nullptr : static_cast<T*>(it->second.get());
    }

protected:
    explicit ActorBase(std::string typeId);

    template <class T>
    void setComponent(std::shared_ptr<T> component) {
        mComponents[T::kId] = std::move(component);
    }

    std::map<ComponentId, std::shared_ptr<Component>> mComponents;
};

// Actor bound to a world entity (grenades). The ActorManager registration is done by the creating factory
// (a C++ constructor cannot hand out a shared_ptr to itself).
class EntityActor : public ActorBase {
public:
    ActorId entityId;

protected:
    EntityActor(std::string typeId, ActorId entityId) : ActorBase(std::move(typeId)), entityId(entityId) {}
};

// Actor bound to an ItemStack (guns). The stack carries the `item:uuid` tag.
class ItemActor : public ActorBase {
public:
    ItemStack item;

    // Fresh actor of the same kind (new uuid, full ammo), registered with the ActorManager.
    virtual std::shared_ptr<ItemActor> clone() const = 0;

protected:
    ItemActor(std::string typeId, ItemStack item) : ActorBase(std::move(typeId)), item(std::move(item)) {}

    // setItem() + ActorManager.setActor(item, this): applies the `item` component to the stack, then tags it with the uuid.
    void finalizeItem();
};

} // namespace xbf::game
