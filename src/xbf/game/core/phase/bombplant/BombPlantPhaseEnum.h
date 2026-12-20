#pragma once

namespace xbf::game::BombPlantPhaseEnum {

// modules/core/gamephase/bombplant/BombPlantPhaseEnum.ts (phase id strings)
inline constexpr const char* Idle          = "bombplant.idle";
inline constexpr const char* PreRoundStart = "bombplant.preroundstart";
inline constexpr const char* Buying        = "bombplant.buying";
inline constexpr const char* Action        = "bombplant.action";
inline constexpr const char* RoundEnd      = "bombplant.roundend";
inline constexpr const char* Gameover      = "bombplant.gameover";
inline constexpr const char* C4Planted     = "bombplant.c4planted";

} // namespace xbf::game::BombPlantPhaseEnum
