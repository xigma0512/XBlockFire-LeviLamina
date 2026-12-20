# Porting spec: grenades, explosion, area effect, invincibility

Source root (TS): `scripts_addon/scripts/modules/combat/` (abbrev `C/`). BP = `scripts_addon/behavior_packs/xblockfire`. Packs are KEPT unchanged; only scripting moves to C++.
Tick = 1/20 s. All numbers below are exact values from the TS.

## 0. Overview and data flow

1. A player holds a grenade item (`xblockfire:<x>_item`, tags `xblockfire:grenade` + `xblockfire:<name>`), uses it (hold = "pull", release = "throw"). **The throw is done entirely in BP/client animation controller + player.json, NOT in script** (section 9.3). Script never spawns grenades, never consumes the item, never handles itemUse for grenades.
2. When a grenade entity spawns (`xblockfire:flashbang|smoke_grenade|fragmentation|incendiary_grenade`), script (`GrenadeSystem`) sees the spawn, reads native entity property `grenade:type` and builds a handler (actor + components + handler). The handler plays a throw sound and (except incendiary) schedules `execute()` after `executeDelay` ticks.
3. The entity is a vanilla projectile (snowball runtime id). Script hooks `projectileHitBlock` (`GrenadeBounce`) and implements bouncing by teleporting + re-`shoot`ing the projectile with a mirrored, damped velocity.
4. `execute()`: type-specific effect (flash fade / explosion damage / smoke particles / fire area), then base `execute()` plays the explode sound and removes the entity 3 ticks later.

## 1. Enums / constants

`GrenadeTypeEnum` (C/weapon/WeaponEnum.ts): Flashbang=0, SmokeGrenade=1, Fragmentation=2, IncendiaryGrenade=3. This is the value of entity native int property `grenade:type`.

Entity native properties (BP, int, client_sync):
- `grenade:throwing_type`: 0 = overhand (set by event `set_overhand`), 1 = underhand/sneak (event `set_underhand`). Declared range [0,2], default 0.
- `grenade:type`: flashbang range [0,1] default 0; smoke [1,2] default 1; fragmentation [2,3] default 2; incendiary [3,4] default 3.

Player native property used: `player:can_use_item` (bool; only in animation controller conditions; set by game phases, not by this scope).
Player dynamic property read: `player:is_alive` (bool). `MemberManager.getPlayers({is_alive:true})` = all online players whose dynamic prop `player:is_alive` equals `true` (undefined is excluded).

## 2. Actors/components (C/weapon/actors/entity/grenade/*.ts, components/GrenadeComponent.ts)

Actor = wrapper holding the Entity and a map of named components (`projectile_rebound`, `grenade`). In C++ a plain struct per grenade is enough: `{bounceFactor, executeDelay, throwingSound, explodeSound, bounceSound}`. (`ActorManager.setActor(entity, actor)` is also called in the EntityActor ctor; registry is outside this scope.)

Per type (tt = native prop `grenade:throwing_type`, read ONCE at actor construction i.e. at the spawn event):

| Type | actor id | bounceFactor | executeDelay (ticks) | throwing_sound | explode_sound | bounce_sound |
|---|---|---|---|---|---|---|
| Flashbang | `flashbang` | tt==0 ? 0.6 : 0.2 | tt==0 ? 40 : 20 | xblockfire.throwing_flash | xblockfire.flash_explode | xblockfire.flash_bounce |
| Fragmentation | `fragmentation` | tt==0 ? 0.6 : 0.2 | tt==0 ? 40 : 20 | xblockfire.throwing_frag | xblockfire.frag_explode | xblockfire.frag_bounce |
| IncendiaryGrenade | `incendiary_grenade` | tt==0 ? 0.6 : 0.2 | 0 (unused; handler never schedules a timeout) | xblockfire.throwing_inc | xblockfire.inc_explode | xblockfire.inc_bounce |
| SmokeGrenade | `smoke_grenade` | tt==0 ? 0.6 : 0.2 | tt==0 ? 70 : 40 | xblockfire.throwing_smoke | xblockfire.smoke_explode | xblockfire.smoke_bounce |

Notes: SmokeGrenade actor stores `grenadeTypeId: GrenadeTypeEnum.Flashbang` in its GrenadeComponent (copy-paste bug; the field is never read anywhere, ignore). `GrenadeComponent` fields: grenadeTypeId, executeDelay, throwing_sound?, explode_sound?, bounce_sound?. `ProjectileReboundComponent`: bounceFactor.
Sound ids exist in resource pack `sounds/sound_definitions.json`. Player hurt sound id is vanilla `game.player.hurt`.

## 3. GrenadeSystem / Registry (C/weapon/systems/grenade/GrenadeSystem.ts, GrenadeRegistry.ts)

- State: `Map<Entity, GrenadeHandler>`. API: getHandler / setHandler / removeHandler.
- Subscribes `world.afterEvents.entitySpawn` (payload `ev.entity`). Logic: return if `!entity.isValid`; if entity has component `type_family` and `hasTypeFamily('grenade')` (BP family list `["projectile","grenade"]`), read native prop `grenade:type` -> `createGrenadeHandler(type, entity)` = `new Handler(new Actor(entity))`; table: Flashbang->FlashbangHandler/Flashbang, SmokeGrenade->SmokeGrenadeHandler/SmokeGrenade, Fragmentation->FragmentationHandler/Fragmentation, IncendiaryGrenade->IncendiaryGrenadeHandler/IncendiaryGrenade. Store into the map.
- Entities without `type_family` or non-grenade family are ignored.
- Map entries are removed only in `GrenadeHandler.execute()` 3 ticks after explosion. Grenades that never execute (incendiary that never lands on an Up face; BP-timer despawn) LEAK an entry. In C++ key by actor unique id and clean up on removal/despawn.
- TIMING UNCERTAINTY: handler construction reads `grenade:throwing_type` at the entitySpawn event. In BP the thrower's `spawn_entity` component fires `spawn_event` (set_overhand/set_underhand) right after spawn; if the script event fires before the event sets the property, the value read is the default 0 (overhand) even for sneak throws. Intended behavior: sneak -> underhand -> bounce 0.2, shorter fuse. Recommended: read the property lazily (e.g. 1 tick after spawn) in C++, or verify on the original which value is seen.

## 4. Handlers (C/weapon/systems/grenade/handlers/*.ts)

### 4.1 GrenadeHandler (base)
- Constructor stores actor then calls `spawn()`: if actor has `grenade` component and `throwing_sound` -> `dimension.playSound(throwing_sound, entity.location, {volume: 3})`.
- `execute()` (base, called at the END of each subclass execute via super): if has grenade component: play `explode_sound` at entity location with `{volume: 5}`; then `system.runTimeout(() => { GrenadeSystem.removeHandler(entity); entity.remove(); }, 3)` (entity lingers 3 more ticks; remove may throw if the BP timer already despawned it).

### 4.2 FlashbangHandler
- Ctor: `system.runTimeout(() => this.execute(), executeDelay)` (40 overhand / 20 underhand).
- `execute()`: for EVERY alive player (`MemberManager.getPlayers({is_alive:true})`, all teams including thrower, NO distance limit):
  1. Obstacle test: `eye = player.getHeadLocation() + (0, 0.1, 0)`; `connect = grenadeLocation - eye`; `magnitude = |connect|`; `raycast = player.dimension.getBlockFromRay(eye, normalize(connect), {maxDistance: magnitude, includeLiquidBlocks: false})`. If `raycast !== undefined` (any non-liquid block hit) the player is NOT blinded.
  2. Otherwise: `connect2 = grenadeLocation - player.getHeadLocation()` (no +0.1); `deg = calculateFacingAngleDegrees(player.getViewDirection(), connect2)`; first matching row (inclusive both ends: `deg >= min && deg <= max`):
     - [0, 50] -> duration 1.8, fadeOut 4.5
     - [50, 75] -> duration 1.0, fadeOut 3.7 (exactly 50 matches first row)
     - [75, 135] -> duration 0.75, fadeOut 2.5
     - otherwise (>135) -> duration 0.1, fadeOut 1
  3. `player.camera.fade({fadeColor:{red:1, green:0.95, blue:0.95}, fadeTime:{fadeInTime:0.1, holdTime:duration, fadeOutTime:fadeOut}})` (seconds). Command equivalent: `/camera <p> fade time 0.1 <hold> <fadeOut> color 255 242 242`.
  Then `super.execute()`.
- `calculateFacingAngleDegrees(view, connect)` (FlashbangBlind.ts): flatten both to XZ (y=0); `denom = |view|*|connect|`; if `denom <= 0` return 180; `cos = clamp(dot(view,connect)/denom, -1, 1)`; return `acos(cos)*180/PI`. Pitch ignored; grenade directly above/below the player gives 180.
- Only effect besides camera fade is the base explode sound. No damage/status effect.

### 4.3 FragmentationHandler
- Ctor schedules `execute()` after executeDelay (40 / 20).
- `execute()`: `ExplosionSystem.explode({dimension: entity.dimension, location: entity.location, radius: 5.5, maxDamage: 30, minDamage: 5, source: entity, soundId: 'FRAG_EXPLODE', particleType: 'minecraft:huge_explosion_emitter', particleCount: 3, obstacleBlocked: true})`; then super.execute. `sourcePlayer` NOT passed -> lethal frag hits emit `playerDied` with attacker undefined (no killer credit). `soundId 'FRAG_EXPLODE'` is not a defined sound (real id `xblockfire.frag_explode`) so that call is silent; the audible one is the base-class sound at volume 5. Port may skip the bogus soundId.

### 4.4 SmokeGrenadeHandler
- Ctor schedules `execute()` after executeDelay (70 overhand / 40 underhand).
- `execute()`: capture `dimension` and `location` (entity location now; NOT updated later). `id = system.runInterval(fn)` default interval 1 tick (first run next tick): each tick, inside try/catch, 2x `dimension.spawnParticle('minecraft:huge_explosion_emitter', location)` (Vector3 location, no molang vars). `system.runTimeout(() => system.clearRun(id), 300)` (15 s, so ~300 ticks of emission). Then super.execute. Smoke is purely particles; no script gameplay effect. Emitter outlives the entity.

### 4.5 IncendiaryGrenadeHandler
- Ctor: nothing scheduled. State `hasTriggered=false`.
- `trigger()` (called ONLY from GrenadeBounce on a hit of the block's **Up** face): if triggered return; set flag; `AreaEffectSystem.createFireArea({dimension: entity.dimension, origin: entity.location, duration: 140, radius: 3, damageInterval: 10, damagePerTick: 5})` (no sourcePlayer); then super.execute (sound `xblockfire.inc_explode` vol 5, remove after 3 ticks).
- If the grenade never lands on an Up face within the BP lifetime (5 s) it despawns without effect.

## 5. GrenadeBounce (C/weapon/systems/grenade/GrenadeBounce.ts)

Subscribes `world.afterEvents.projectileHitBlock` (payload: `projectile`, `hitVector` = projectile velocity at impact, `getBlockHit()` -> `{block, face, faceLocation}`).
State: `WeakMap<Entity, number> bounces`.

Steps:
1. Return if `!projectile.isValid`, no `type_family` component, family lacks `grenade`, or `GrenadeSystem.getHandler(projectile)` undefined.
2. If no bounce entry set to 1. `count = bounces.get(projectile)` (1 on first hit). `face` in {Down, Up, West, East, North, South}.
3. If handler is IncendiaryGrenadeHandler and face == 'Up': `handler.trigger(); return;` (no teleport/bounce).
4. `projectile.teleport(block.location + faceLocation + teleportOffset[face])` with `offsetValue = 0.1` and partial vectors (missing axes = 0): Up {y: 1.1}; Down {y: -0.1}; South {z: 1.1}; North {z: -0.1}; East {x: 1.1}; West {x: -0.1}.
   AMBIGUITY for the porter: the TS adds `block.location` and `faceLocation` (faceLocation is a position relative to the block corner), and adds +1.1 on positive faces. Intent: place the grenade ~0.1 block outside the hit surface. Implement the intent (hit point in world coordinates + 0.1 * outward face normal) and compare visually/at runtime with the original addon; if the original really adds the extra 1.0 on positive faces the grenade is placed up to 1 block off the surface (check and replicate if observed).
5. `bounces.set(projectile, count + 1)`.
6. `reboundVector = hitVector * bounceFactor^count * mirror[face]` per component; `mirror`: Down {1,-1,1}; Up {1,-1,1}; West {-1,1,1}; East {-1,1,1}; North {1,1,-1}; South {1,1,-1}. bounceFactor from the actor (0.6 / 0.2). The count is shared across faces; each successive bounce is damped by an even higher power (factor^2, factor^3...) of the already-reduced impact velocity.
7. If `|reboundVector| <= 0.01` return (no shoot, no sound). Else `projectile.getComponent('projectile').shoot(reboundVector)` (vanilla ProjectileComponent.shoot(velocity)).
8. Play `bounce_sound` (if defined): `dimension.playSound(id, projectile.location, {volume: 2})`.
- If no handler exists the vanilla projectile just sticks (BP `stick_in_ground`).

## 6. ExplosionSystem / ExplosionDamage (C/explosion/*.ts)

`calculateExplosionDamage({distance, radius, minDamage, maxDamage})`: if `radius <= 0 || distance > radius` return 0; `falloff = clamp(distance/radius, 0, 1)`; return `Math.round(maxDamage - (maxDamage - minDamage) * falloff)` (JS Math.round: halves round toward +inf). Linear from max at center to min at the edge.

`ExplosionSystem.explode(options)`; options = {dimension, location, radius, minDamage, maxDamage, source?: Entity, sourcePlayer?: Player, particleType? (default 'minecraft:huge_explosion_emitter'), particleCount? (default 1), soundId?, obstacleBlocked?, applyArmorReduction? (declared, NEVER used)}:
1. If `soundId`: `dimension.playSound(soundId, location, {})` (default volume).
2. `particleCount` times: try { `dimension.spawnParticle(particleType, location)` } catch {}.
3. For each alive player (`getPlayers({is_alive:true})`; all teams, friendly fire and the attacker included): skip if `!player.isValid`; skip if `obstacleBlocked && hasObstacle`; `distance = |location - player.location|` (FEET position); `damage = calculateExplosionDamage(...)`; skip if `damage <= 0`; `applyDamage(player, damage, options.sourcePlayer)`. The player's dimension is not compared with options.dimension.
4. `hasObstacle`: `target = player.getHeadLocation()`; `v = target - location`; `d = |v|`; if `d <= 0` false; obstacle iff `dimension.getBlockFromRay(location, normalize(v), {maxDistance: d, includeLiquidBlocks: false}) !== undefined`.
5. `applyDamage(player, damage, attacker?)` (identical in AreaEffectSystem):
   - return if `!player.hasComponent('health')`;
   - if `health.currentValue - damage > 0`: `health.setCurrentValue(health.currentValue - damage)`;
   - else (lethal): `gameEvents.emit('playerDied', {attacker, deadPlayer: player})` and HP is NOT modified;
   - then ALWAYS `player.applyDamage(0.001, {cause: EntityDamageCause.override})` and `player.playSound('game.player.hurt', {})`.
   - Player HP in BP = 40 (value 40, max 40). Armor/absorption/damage_sensor are bypassed by direct setCurrentValue.
   - `playerDied` payload `{attacker?: Player, deadPlayer: Player}`. Consumer `modules/player/PlayerDeathHandler.ts` (outside scope) dedups with a 20-tick `deathPlayers` set, sets dynamic prop `player:is_alive=false`, deaths/kills variables and death message when `attacker && attacker !== deadPlayer`. The vanilla `entityDie` handler also emits `playerDied` after 5 ticks; the dedup prevents double counting. Keep this event contract in C++ (emit once per lethal hit, consumer dedups).
- Callers: Fragmentation grenade (above) and C4 (`core/c4state/states/Planted.ts c4Explosion`): radius 20, maxDamage 999, minDamage 40, source = C4 entity, particleType huge_explosion_emitter, particleCount 6, obstacleBlocked false, no soundId (C4 plays its own sound volume 3 separately), no sourcePlayer.
- Frag summary: radius 5.5, 30 at center -> 5 at edge, requires unobstructed line from the grenade to the target's head.

## 7. AreaEffectSystem (C/area_effect/AreaEffectSystem.ts) - fire area

`createFireArea({dimension, origin, duration (ticks), radius, damageInterval (ticks), damagePerTick, sourcePlayer?})`. Used only by incendiary (duration 140, radius 3, interval 10, damage 5, no sourcePlayer).

Setup (once, synchronous):
- `maxR = ceil(radius)`, `floorY = floor(origin.y)`.
- For dx in [-maxR..maxR], dz in [-maxR..maxR]: skip if `dx*dx + dz*dz > radius*radius`. `x = floor(origin.x)+dx`, `z = floor(origin.z)+dz` (centered on origin's BLOCK column). Scan `dy` from +3 down to -3: `y = floorY + dy`; `block = dimension.getBlock({x,y,z})`; `above = block?.above()`. Candidate when `block && !block.isAir && above && above.isAir` (liquids count as non-air) and `(y+1) <= origin.y + 3 && (y+1) >= origin.y - 3`. Keep the candidate with smallest `|(y+1) - origin.y|` (strict `<`; on ties the first found = higher dy). Surface = `{x: x+0.5, y: y+1, z: z+0.5}`. At most one per column. The list is fixed afterward (not recomputed).
- Start `system.runInterval(cb, 1)`; closure vars `elapsedTicks = 0`, `nextDamageTick = 0`.

Each tick:
1. `if (elapsedTicks >= duration) { clearRun; return; }` -> runs for elapsed 0..139 (140 iterations).
2. If `elapsedTicks % 5 === 0`: for each surface: `ox = (random()-0.5)*0.8`, `oz = (random()-0.5)*0.8` (one pair per surface per burst); 10x `dimension.spawnParticle('minecraft:basic_flame_particle', {x: sx+ox, y: sy, z: sz+oz})` (same position, no try/catch).
3. If `elapsedTicks >= nextDamageTick`: `applyDamageToPlayers`; `nextDamageTick += damageInterval`. Damage at elapsed 0,10,...,130 = 14 hits x 5 HP.
4. `elapsedTicks++`.

`applyDamageToPlayers`: for each alive valid player: `dx = px - origin.x`, `dz = pz - origin.z`, `dy = py - origin.y` (player.location = feet; exact origin) -> damage if `dx*dx + dz*dz <= radius*radius && dy >= -3 && dy <= 3` with the shared `applyDamage(player, damagePerTick, sourcePlayer)` (section 6.5). No fire entity, no ignition, no line-of-sight, no team filter (includes the thrower).
- `origin` = `entity.location` at `trigger()` time (hit time, before any teleport).
- Area continues after the grenade entity is gone; nothing cancels it on round end (original has no cleanup).

## 8. InvincibilitySystem (C/InvincibilitySystem.ts)

- State: `Map<string playerName, {startTick, expireTick}>` keyed by player NAME.
- `setInvincible(player, ticks)`: `start = currentTick`, `expire = currentTick + ticks` (overwrite). Callers: deathmatch `Action.ts` (~line 183, respawn) and `PreStart.ts` (~line 53), both with 100 ticks.
- `isInvincible(player)`: no entry -> false; if `currentTick > expireTick` delete and false; else true (inclusive of expireTick). Used by `BulletSystem` raycast filter (`!isInvincible(raycast.entity)`). NOT consulted by explosions/fire (invincible players still take grenade/C4 damage).
- `getInvincibilityText(player)`: no entry -> undefined; `remaining = expire - currentTick`; if `<= 0` delete and undefined; else formatText. Used by `ui/hud/views/WeaponView.ts`.
- `update()` registered with `system.runInterval(() => update())` (every tick): for each entry: `remaining = expire - currentTick`; if `<= 0` delete, continue; find online player by name (`world.getPlayers().find(p => p.name === name)`), continue if absent (entry kept); `isHoldingGun = player.getDynamicProperty('player:is_holding_gun')`; if falsy -> `HudDriver.pushActionbar(player, formatText(...), 2, 'invincibility')` (duration 2 ticks, category 'invincibility'; pushActionbar clears the player's actionbar queue first: last one wins).
  - BUG TO NOTE: `player:is_holding_gun` is declared in player.json as a NATIVE entity property, but here read via `getDynamicProperty` (never set) -> always undefined -> actionbar always pushed. Replicate unless the HUD spec says otherwise.
- `formatText(state, remaining)`: `total = max(1, expire - start)`; `safeRemaining = clamp(remaining, 0, total)`; `elapsed = total - safeRemaining`; text = `"無敵時間\n" + progressBar(total, elapsed, 30)`.
- `progressBar(duration, current, barLength=20, filledTag='|', emptyTag='|')` (utils/others/Format.ts): if `duration <= 0 || current < 0 || current > duration` return the literal `'Invalid progress bar parameters.'`; else `filled = round((current/duration)*barLength)`, `empty = barLength - filled`; returns `FC.Green + '|'.repeat(filled) + FC.Gray + '|'.repeat(empty)` (FC = Minecraft section-sign color codes, check the FC definition in utils; likely §a and §7). Length 30; green grows as time elapses.

## 9. BP data (kept as is; the C++ plugin depends on it)

### 9.1 Entities `entities/grenades/{flashbang,fragmentation,incendiary_grenade,smoke_grenade}.json`
Same structure (format 1.16.0); ids `xblockfire:flashbang|fragmentation|incendiary_grenade|smoke_grenade`; `is_spawnable:false, is_summonable:true`; `runtime_identifier: "snowball"`.
- Properties: see section 1.
- `type_family ["projectile","grenade"]`; collision box 0.2x0.2; scale 0.25 (smoke 0.2); `physics {}`; `conditional_bandwidth_optimization` (max_optimized_distance 100, max_dropped_ticks 7, use_motion_prediction_hints true).
- `minecraft:timer {time: 5, looping: true, time_down_event: despawn}`: 5 SECONDS (100 ticks) after spawn the `despawn` event adds `minecraft:instant_despawn`. Bounds lifetime (all fuses <= 70 ticks; incendiary must land on an Up face within it).
- Component groups `overhand_throw`: `minecraft:projectile` {on_hit: stick_in_ground {shack_time 0.1}, ignored_entities ["player"], anchor 1, power 1.2, gravity 0.08, inertia 1, liquid_inertia 1, offset [0,-0.1,0]}; `underhand_throw`: same with power 0.5. Smoke additionally has `angle_offset: -20` in both and `minecraft:mark_variant` value 0 (overhand) / 1 (underhand).
- Events: `despawn`; `set_overhand` (add overhand group, set `grenade:throwing_type=0`); `set_underhand` (add underhand group, set `=1`).
- Projectile ignores players (no direct hit damage); block hits raise `projectileHitBlock`.

### 9.2 Items `items/grenades/*.json` (format 1.20.80)
ids `xblockfire:flashbang_item`, `fragmentation_item`, `incendiary_grenade_item`, `smoke_grenade_item`; menu category equipment; tags `xblockfire:grenade` + one of `xblockfire:flashbang|fragmentation|incendiary_grenade|smoke_grenade`; max_stack_size 16; icon = id (`flashbang_item` etc.); display names "Flashbang", "Fragmentation Grenade", "Incendiary Grenade", "Smoke Grenade"; `minecraft:food {can_always_eat:true}` and `use_modifiers {use_duration: 4000}` (so `q.main_hand_item_use_duration` is non-zero while held). No custom item components registered by script. Shop (other scope, ShopCatalog.ts): smoke_grenade cost 2 slot 4 max 1; flashbang cost 1 slot 5 max 2; fragmentation cost 2 slot 6 max 1; incendiary_grenade cost 3 slot 7 max 1.

### 9.3 Animation controller + throw pipeline
`animation_controllers/grenade.animation_controllers.json`: four controllers `controller.animation.player.grenade.{flashbang,smoke_grenade,fragmentation,incendiary_grenade}`, attached through `entities/player.json` `scripts.animate` (`throwing_flashbang`, `throwing_smoke_grenade`, `throwing_fragmentation`, `throwing_incendiary_grenade`). States idle/pull/throw:
- idle -> pull when `q.property('player:can_use_item') && q.main_hand_item_use_duration && q.equipped_item_all_tags('slot.weapon.mainhand', 'xblockfire:<tag>')`.
- pull -> idle if `!q.property('player:can_use_item')`, or if `!q.main_hand_item_use_duration && !q.equipped_item_all_tags(...)`; pull -> throw if `!q.main_hand_item_use_duration && q.equipped_item_all_tags(...)`.
- throw: `on_entry: ["/event entity @s event:throwing_<name>"]`, then -> idle unconditionally (`"1"`). Tags: `xblockfire:flashbang`, `xblockfire:smoke_grenade`, `xblockfire:fragmentation`, `xblockfire:incendiary_grenade`.
- player.json events `event:throwing_<name>` add component group `throwing_<name>` and `queue_command` `clear @s xblockfire:<name>_item 0 1` (consumes one item). The group holds `minecraft:spawn_entity` with two single_use entries (wait 0): `is_sneaking == false` -> spawn `xblockfire:<entity>` with `spawn_event: set_overhand`; `is_sneaking == true` -> `set_underhand`.
- C++ port needs NO throw logic; it only reacts to the spawned entity. The `player:can_use_item` native property is managed by the game phase code elsewhere.

## 10. Events and cross-module interfaces

Subscribed (script): `world.afterEvents.entitySpawn` (GrenadeSystem), `world.afterEvents.projectileHitBlock` (GrenadeBounce), `system.runInterval` per tick (Invincibility update, fire area, smoke emitter), `system.runTimeout` (fuse, removal, smoke stop). Emitted: `gameEvents.emit('playerDied', {attacker?: Player, deadPlayer: Player})` from ExplosionSystem and AreaEffectSystem (also BulletDamage elsewhere).
Imports from other scopes: `MemberManager.getPlayers({is_alive?, team?})`, `Sound.playAt(id, dim, loc, {volume?})` (= `dimension.playSound`) / `Sound.playTo(id, players, opts)` (= `player.playSound`), `HudDriver.pushActionbar(player, text, durationTicks, category)`, `progressBar`, `entity_native_property`, `ActorManager`.
Called BY others: `ExplosionSystem.explode` (C4 Planted), `InvincibilitySystem.setInvincible/isInvincible/getInvincibilityText` (deathmatch Action/PreStart, BulletSystem, WeaponView).
`combat/index.ts` only imports (for side-effect registration) InvincibilitySystem, BulletSystem, GrenadeBounce, GrenadeSystem, GunFireSystem, GunRaiseSystem, GunReloadSystem, GunWeight; in C++ all must be initialized at plugin enable.

## 11. Tricky behaviors / bugs worth preserving

1. Explosions/fire/flash affect all alive players including teammates and the thrower. Frag and incendiary pass no `sourcePlayer`, so lethal grenade hits emit `playerDied` with `attacker: undefined`.
2. Lethal damage never lowers HP to zero; it emits `playerDied` and still applies 0.001 override damage + hurt sound. Non-lethal damage sets HP directly (ignores armor).
3. Invincibility only affects bullets, not explosions/fire.
4. `soundId:'FRAG_EXPLODE'` invalid (silent); `applyArmorReduction` unused; SmokeGrenade actor has wrong enum; throwing_type may read the default at spawn.
5. Incendiary executeDelay (0) never used; triggers only on an Up-face hit, once; side hits bounce with the shared count.
6. Bounce decays by `factor^count` cumulatively; speed <= 0.01 -> no re-shoot and no bounce sound.
7. Smoke emitter outlives the entity (300 ticks, 2 particles per tick).
8. Flash: occlusion ray from eye+0.1; angle from plain head location; pitch ignored; no distance limit.
9. Fire surface cache computed once; players hit by cylinder (radius 3, +-3 Y) around the exact origin while particles use block-centered surfaces.
10. Handler map leaks for grenades that never execute; BP timer despawns at 100 ticks.
