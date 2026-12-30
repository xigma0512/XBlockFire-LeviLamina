#pragma once

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"

#include <optional>
#include <string>

namespace xbf::game::prop {

// Typed wrappers over the platform layer. Names must match the entity JSON.
inline constexpr const char* kItemUuid       = "item:uuid";
inline constexpr const char* kIsHoldingGun   = "player:is_holding_gun";
inline constexpr const char* kIsMoving       = "player:is_moving";
inline constexpr const char* kStateReload    = "player:state.reload";
inline constexpr const char* kShotSeq        = "player:shot_seq"; // changes (mod 16) with every shot or knife swing, drives their animations
inline constexpr const char* kRaiseSeq       = "player:raise_seq"; // changes with every raise of a gun, see GunRaiseSystem.cpp
inline constexpr const char* kInspectSeq     = "player:inspect_seq"; // changes (mod 4) when the weapon in hand is to be inspected
inline constexpr const char* kFlashGlow      = "player:flash_glow"; // see FlashGlow.h
inline constexpr const char* kCanUseItem     = "player:can_use_item";
inline constexpr const char* kItemRaised     = "player:item_raised"; // see ItemRaise.h
inline constexpr const char* kView           = "player:view"; // see TeammateView.h
inline constexpr const char* kGrenadeThrowingType = "grenade:throwing_type";
inline constexpr const char* kGrenadeSpin         = "grenade:spin"; // how fast it turns: 4 in flight (the default), 0 at rest

// Alive in the current round; nullopt when never set (joined during a match).
std::optional<bool> isAlive(Player const& player);
void                setAlive(Player const& player, bool alive);

// 'item:uuid' lives on the ItemStack.
std::optional<std::string> itemUuid(ItemStack const& item);
void                       setItemUuid(ItemStack& item, std::string const& uuid);

// A picture of what somebody else holds, in the hand of the dead who watch them (TeammateView.h): it does nothing.
bool isShownItem(ItemStack const& item);
void markShownItem(ItemStack& item);

// ---- native (data-driven) entity properties; thin aliases of the platform getters/setters ----
inline std::optional<std::string> nativeString(Actor const& actor, char const* name) { return getPropertyString(actor, name); }
inline std::optional<int>         nativeInt(Actor const& actor, char const* name) { return getPropertyInt(actor, name); }
inline std::optional<bool>        nativeBool(Actor const& actor, char const* name) { return getPropertyBool(actor, name); }
inline bool setNative(Actor& actor, char const* name, PropertyValue const& value) { return setProperty(actor, name, value); }

} // namespace xbf::game::prop
