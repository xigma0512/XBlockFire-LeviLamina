#pragma once

#include <array>
#include <optional>
#include <string>

namespace xbf::game {

// modules/core/GameModeEnum.ts (order = command enum order: BombPlant, Deathmatch).
enum class GameModeEnum { BombPlant, Deathmatch };

inline constexpr std::array<GameModeEnum, 2> kAllGameModes = {GameModeEnum::BombPlant, GameModeEnum::Deathmatch};

inline char const* toString(GameModeEnum mode) {
    switch (mode) {
    case GameModeEnum::BombPlant: return "BombPlant";
    case GameModeEnum::Deathmatch: return "Deathmatch";
    }
    return "BombPlant";
}

inline std::optional<GameModeEnum> parseGameMode(std::string const& s) {
    for (auto m : kAllGameModes)
        if (s == toString(m)) return m;
    return std::nullopt;
}

} // namespace xbf::game
