#pragma once

#include "xbf/api/Actors.h"
#include "xbf/api/HeldBlocks.h"
#include "xbf/api/HitchLog.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"

#include "mc/world/actor/player/Player.h"

#include <any>
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Stands in for src/xbf/api at link time, so that the real code of game/ runs without a server. A Player& or Actor& that
// game/ gets is a fake::Actor underneath: only the functions of xbf/api may be used on it.
//
// What is different from the server, apart from there being no clients:
//  - the world is the ground (everything below `ground`), the boxes in `walls` and the block types in `blocks`
//  - nothing moves by itself: no gravity, no projectiles. A test moves them and calls hitBlock(). Only simulated players
//    walk where game/ sends them, straight on, also through walls. They slow down before the place as in the engine, but
//    start and turn at once
//  - the 10 ms steps run at the start of the tick (config preciseTiming = false), not in between
//  - properties and attributes change at once, not at the end of the tick
//  - vanilla does not act on its own: no regeneration, no item use that ends because the item in the hand has changed, no
//    behavior pack
//  - ping, chunk loading and permissions are whatever the test says
namespace fake {

struct Particle {
    std::string       id;
    Vec3              at;
    xbf::MolangFloats vars;
};

struct Form; // FakeForm.h

struct Actor {
    void const* vtable; // first, as in the engine; calling a virtual function ends the program with a message

    xbf::ActorId id;
    std::string  type = "minecraft:player";
    bool         removed = false; // gone from the world; the object is freed at the end of the tick
    bool         freed   = false; // whoever still uses it holds a pointer across ticks: the program ends with a message

    Vec3               pos{0, 0, 0}, velocity{0, 0, 0};
    Vec2               rot{0, 0}; // pitch, yaw
    std::optional<Vec2> nextRot;  // sent by the client, applied by the next tick
    float              health = 20, maxHealth = 20, speed = 0.1f;
    std::set<std::string>                     tags;
    std::map<std::string, xbf::PropertyValue> props;
    std::optional<ItemStack>                  dropped; // minecraft:item
    std::optional<xbf::PlayerId>              owner;   // of a projectile

    // ---- players only ----
    std::string        name, xuid;
    std::string        nameTag; // above the head, the name until the plugin changes it
    bool               op = false; // an admin
    bool               simulated = false, sneaking = false, onGround = true;
    bool               deathScreen = false;
    bool               mapLoaded   = true;
    std::optional<int> ping        = 30;
    xbf::GameMode      mode        = xbf::GameMode::Adventure;
    int                xp          = 0;
    float              food        = 20;

    std::array<ItemStack, 36> inventory;
    std::array<ItemStack, 4>  armor;
    ItemStack                 cursor; // not in one of the slots
    int                       slot = 0;
    std::optional<ItemStack>  inUse;
    std::optional<Vec3>       walksTo; // simulated players
    double                    pace = 1;

    std::map<std::string, bool> permissions; // as sent; missing = allowed
    std::vector<std::string>    messages, sounds, stoppedSounds;
    struct Told {
        std::string name;
        int         value;
        std::int64_t ms; // of the 100 Hz clock
    };
    std::vector<Told>           toldNow; // setPropertyNow(), so far
    int                         shakes = 0; // of the camera, so far
    float                       shake  = 0; // the last one
    std::string                 actionBar, title, subtitle, bossBar;
    int                         titlesSent = 0, subtitlesSent = 0; // so far: titles with their subtitle, subtitles alone
    std::vector<std::string>    list;          // setPlayerList()
    int                         listsSent = 0;
    std::vector<std::string>    sidebar;
    std::map<std::int64_t, std::string> sidebarTexts; // of every id so far: the client keeps the first one
    std::string                 sidebarTitle;
    std::string                 sidebarError; // what the plugin did wrong
    int                         sidebarsSent = 0;
    std::vector<Particle>       particles; // spawnParticleFor() with this player
    std::map<xbf::PlayerId, int> variants;       // query.variant of the others on this client, without the zeros
    int                         formsClosed = 0;
    std::shared_ptr<Form>       form; // the last one, also when it was closed since: the client may still answer
    int                         inventoriesSent = 0; // whole ones: each ends what the client does with the item in hand
    bool                        hovering = false;
    struct Fade {
        float in, hold, out; // seconds
        bool  white;         // or black
    };
    std::vector<Fade>                   fades;     // cameraFade, so far
    std::optional<std::array<float, 2>> white;     // while the screen is white: hold, fade out of the last one
    double                              fadeEnds = 0; // steady ms
    std::optional<float>        fov;               // a command: does not reach the dead
    Vec3                        viewPos{0, 0, 0};  // where the client is: the last teleport or movePlayerView()
    std::set<xbf::ActorId>      hiddenBodies;      // whom this player does not see

    operator Player&() { return *reinterpret_cast<Player*>(this); }
    Player& player() { return *this; }
};

struct World {
    std::vector<std::unique_ptr<Actor>>                 actors; // also those that are gone
    double                                              ground = 86; // of map 0
    std::vector<AABB>                                   walls;
    bool                                                loaded = true; // areChunksLoaded()
    double                                              loadedToX = 1e9; // and only west of it
    std::map<std::array<int, 3>, std::string>           blocks; // for blockTypeAt(); no shape
    std::vector<BlockPos>                               heldBlocks; // HeldBlocks::hold()
    Vec3                                                spawn{0, 86, 0};
    bool                                                immediateRespawn = false; // only noted: a test calls respawn()
    std::map<std::string, std::string>                  gameRules; // those that were set; only noted
    std::vector<std::string>                            commands;  // runCommand(); only noted
    std::map<std::string, std::function<void(void*)>>   configs; // file name -> changes the config
    std::map<std::string, std::any>                     data;    // file name -> what was saved
    bool                                                diskFull = false; // saveConfigFile() fails
    std::vector<Particle>                               particles; // every one so far
    std::vector<std::string>                            log; // "E ...", "W ...", "I ..."
    std::vector<xbf::Hitch>                             hitches; // Performance::recentHitches()
};
World& world();

// Forgets everything, like a new server process.
void reset();

// dataDir(): real files, deleted by reset().
std::filesystem::path const& dataFolder();

template <class T>
void setConfig(char const* file, std::function<void(T&)> change) {
    world().configs[file] = [change = std::move(change)](void* config) { change(*static_cast<T*>(config)); };
}

// What the configs of all tests start with, before setConfig(). reset() does not forget it.
std::map<std::string, std::function<void(void*)>>& baseConfigs();

template <class T>
void setBaseConfig(char const* file, std::function<void(T&)> change) {
    baseConfigs()[file] = [change = std::move(change)](void* config) { change(*static_cast<T*>(config)); };
}

// ---- the plugin ----
void enable();
void disable();

void ticks(int count = 1);

// ---- players: what their clients do ----
Actor& of(::Actor const& actor);
Actor& join(std::string const& name); // with the same name again: the same XUID, another id
void   leave(Actor& player);
void   select(Actor& player, int slot);
void   use(Actor& player);     // begins to use the item in the hand; without one the client says nothing
void   useOn(Actor& player);   // the use button on a block or an actor that has nothing to do with the item
void   release(Actor& player); // and ends it
void   click(Actor& player);   // both
void   drop(Actor& player);    // drop key
void   jump(Actor& player);    // the client says so; the test sets `onGround` and moves the player
bool   attack(Actor& player, ::Actor& target); // left click on something
void   leftClick(Actor& player);               // on nothing, or on a block
void   pickUp(Actor& player, ::Actor& itemEntity);
bool   chat(Actor& player, std::string const& text); // false = cancelled
void   respawn(Actor& player);
// The client looks at this point: authInput now, viewDirection() from the next tick on, as in the level.
void aimAt(Actor& player, Vec3 const& target);

// ---- the x-ray (GameStubs.cpp): who may see whom. Without distance, walls and packets, which are the engine's part ----
// The mark of a target behind a wall, see TeamXray.h. 0 = not shown.
int         xrayMark(Player& viewer, Player& target);
std::size_t xrayExtras(Player& viewer); // how many other things, i.e. the C4
// Whether something else than a wall counts as one between the two points, i.e. smoke.
bool        xrayHidden(Player& viewer, Vec3 const& from, Vec3 const& to);

// ---- the world ----
// Damage with a source; the death comes with it.
void hurt(Actor& victim, ::Actor* attacker, float amount);
// A projectile touches a block. False = left to vanilla.
bool hitBlock(::Actor& projectile, xbf::BlockHit const& hit);

[[nodiscard]] std::vector<Actor*> ofType(std::string const& type);
[[nodiscard]] bool                heard(Actor const& player, std::string const& sound);
[[nodiscard]] int                 countItems(Actor& player, std::string const& type); // inventory and cursor
// Lines of the log that contain this text.
[[nodiscard]] int logged(std::string const& text);

} // namespace fake
