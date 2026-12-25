#pragma once

class Player;

// What the bots buy, with the points and rules of everybody else.
namespace xbf::game::BotShopping {

// For one round: a gun that goes with those of the team, grenades and armor.
void buyForRound(Player& bot);
// Deathmatch: any gun. The grenades are free there.
void chooseGun(Player& bot);

} // namespace xbf::game::BotShopping
