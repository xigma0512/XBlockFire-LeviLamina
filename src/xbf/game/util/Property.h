#pragma once

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"

#include <optional>
#include <string>

namespace xbf::game::prop {

// utils/Property.ts: typed wrappers over the platform layer. Names must match the entity JSON / dynamic keys.
inline constexpr const char* kItemUuid       = "item:uuid";
inline constexpr const char* kIsAlive        = "player:is_alive";
inline constexpr const char* kIsHoldingGun   = "player:is_holding_gun";
inline constexpr const char* kIsMoving       = "player:is_moving";
inline constexpr const char* kStateReload    = "player:state.reload";
inline constexpr const char* kShotSeq        = "player:shot_seq"; // +1 (mod 16) per shot, drives the fire animation
inline constexpr const char* kFlashGlow      = "player:flash_glow"; // see FlashGlow.h
inline constexpr const char* kCanUseItem     = "player:can_use_item";
inline constexpr const char* kItemRaised     = "player:item_raised"; // see ItemRaise.h
inline constexpr const char* kGrenadeThrowingType = "grenade:throwing_type";
inline constexpr const char* kGrenadeType    = "grenade:type";

// ---- entity dynamic properties ('player:is_alive' ...). Unset => std::nullopt (JS `undefined`). ----
std::optional<bool> isAlive(Player const& player);
void                setAlive(Player const& player, bool alive);
bool                isHoldingGun(Player const& player); // falsy when unset

// 'item:uuid' lives on the ItemStack.
std::optional<std::string> itemUuid(ItemStack const& item);
void                       setItemUuid(ItemStack& item, std::string const& uuid);

// ---- native (data-driven) entity properties; thin aliases of the platform getters/setters ----
inline std::optional<std::string> nativeString(Actor const& actor, char const* name) { return getPropertyString(actor, name); }
inline std::optional<int>         nativeInt(Actor const& actor, char const* name) { return getPropertyInt(actor, name); }
inline std::optional<bool>        nativeBool(Actor const& actor, char const* name) { return getPropertyBool(actor, name); }
inline bool setNative(Actor& actor, char const* name, PropertyValue const& value) { return setProperty(actor, name, value); }

} // namespace xbf::game::prop
