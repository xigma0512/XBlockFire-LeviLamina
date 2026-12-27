#include "xbf/api/Forms.h"

#include "ll/api/form/FormBase.h"

#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components/ActorUniqueIDComponent.h"
#include "mc/entity/components/UserEntityIdentifierComponent.h"
#include "mc/world/actor/player/Player.h"

#include <cstddef>
#include <limits>
#include <memory>

// Declared by LeviLamina, but defined nowhere. Parts of UserEntityIdentifierComponent.
NetherNet::NetworkID::NetworkID() = default;
MinecraftAccountPermissions::MinecraftAccountPermissions() : mUnk17e31c{} {}
PlayerAuthenticationInfo::PlayerAuthenticationInfo() : IsHost(false), IsLocal(false) {}

namespace xbf {

void prepareForms() {
    // LeviLamina sends forms to a Player only. There is none yet, and a simulated one would join for every mod. All it
    // asks of the player is the id and the connection, and both are components: an entity with these two in a registry
    // of its own is enough. The Player around it is empty memory, and the packet goes to a connection nobody has.
    // Checked with 26.60.14, check again after an update: FormImplBase.h, FormHandler.cpp, Player.cpp.
    entt::basic_registry<EntityId> components;
    EntityId                       entity = components.create();
    // Any id nobody has, except -1: for that one BDS would ask the level for a new id.
    components.emplace<ActorUniqueIDComponent>(entity).mActorUniqueID = ActorUniqueID{std::numeric_limits<int64>::min()};
    components.emplace<UserEntityIdentifierComponent>(entity).mNetworkId = NetworkIdentifier::INVALID_ID();

    struct Context { // EntityContext has no constructor
        EntityRegistry*                 registry; // only for references that outlive the call
        entt::basic_registry<EntityId>* components;
        EntityId                        entity;
    };
    static_assert(sizeof(Context) == sizeof(EntityContext));

    struct alignas(Player) Memory {
        std::byte bytes[sizeof(Player)];
    };
    auto  memory = std::make_unique<Memory>();
    auto& nobody = reinterpret_cast<Player&>(*memory);
    std::construct_at(reinterpret_cast<Context*>(&nobody.getEntityContext()), nullptr, &components, entity);

    // An update of a form that was never sent: LeviLamina does not keep it.
    ll::form::Form::sendRawUpdate(nobody, "{}", {});
}

} // namespace xbf
