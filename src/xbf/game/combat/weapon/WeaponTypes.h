#pragma once

namespace xbf::game {

// Values of the native player enum property `player:state.reload`.
namespace GunReloadState {
inline constexpr const char* Idle      = "idle";
inline constexpr const char* Reloading = "reloading";
inline constexpr const char* Success   = "success";
inline constexpr const char* Fail      = "fail";
} // namespace GunReloadState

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
