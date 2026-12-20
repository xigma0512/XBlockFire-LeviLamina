#pragma once

namespace xbf::game {

// WeaponTypes.d.ts: GunReloadStateEnum = values of the native player enum property `player:state.reload`.
// (PendingReleaseFire / ReloadSession of the .d.ts are stale; the real ones live in GunRuntimeState.h.)
namespace GunReloadState {
inline constexpr const char* Idle      = "idle";
inline constexpr const char* PreReload = "pre_reload";
inline constexpr const char* Reloading = "reloading";
inline constexpr const char* Success   = "success";
inline constexpr const char* Fail      = "fail";
} // namespace GunReloadState

// BulletCombat.d.ts
enum class BulletHitPartType { Head, Body, Legs };
enum class DamageDistanceType { Near, Medium, Far };

struct IDamageTable {
    int head = 0;
    int body = 0;
    int legs = 0;

    [[nodiscard]] int at(BulletHitPartType part) const {
        switch (part) {
        case BulletHitPartType::Head: return head;
        case BulletHitPartType::Body: return body;
        default: return legs;
        }
    }
};

} // namespace xbf::game
