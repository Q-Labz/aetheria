# Epic, fast-paced space battles — design

## Intent

The space battles should feel like a big-budget space game in motion: fast, loud, full of light, with moments
worth watching, while staying the game they are — a fleet commander's battle with a tactical pause. The player
asked for both ways of playing: commanding from above, and dropping in to fly and fire the Crystal Dreadnought
themselves.

## Goals

1. **Both views in one battle.** The command view (today's strategy view) and a **helm view** behind the Crystal
   Dreadnought, switchable at any moment.
2. **Fast pace.** Ships move and fire two to three times faster than today; a typical battle lasts two to four
   minutes, not eight.
3. **More happening.** Missiles and point defence, enemy reinforcement waves mid-battle.
4. **Cinematic moments.** A short close camera when the Prismatic Beam fires or a capital ship dies.
5. **Updated graphics.** Volumetric nebulae, planet backdrops, big explosions with shockwaves, shield-hit flares,
   engine trails, smoke on damaged ships, camera shake, a tuned post-process.
6. **More battlefields.** Four arenas instead of one: the Lantern Drift (refreshed), an asteroid field, a planet's
   edge and a derelict graveyard. Each story battle is fought in the arena that fits its star.

## Non-goals

- New ship classes, new story battles, multiplayer.
- Vertical (3D) manoeuvring: every ship stays on the combat plane, so the command view, formations and AI keep
  working unchanged.
- A free-flying fighter: the helm is the Dreadnought's, a capital ship.

## Anti-goals (a failure even if it works)

- **Losing the commander's game.** The battle still opens paused, orders first; the pause still works; the beam can
  still be queued while paused and fired on resume. Choices are never made for the player.
- **Unreadable battles.** Effects must never hide which ships are whose or where the Dreadnought is. Player ships
  keep cool colours (cyan/white); warm fire and orange explosions are for enemy ships only.
- **Frame-rate collapse.** Target 60 fps at 1080p with ~30 ships, waves included.
- **Cinematic cuts that fight the player:** never while paused, never more than one in 10 s, skippable with any
  key, and can be switched off.

## Approaches considered

| | Approach | Trade-off |
|---|---|---|
| A | Commander only, faster and more cinematic | Smallest change, keeps every rule; no hands-on flying |
| B | Fly the Dreadnought only (third-person flight) | Most visceral; replaces the strategy view and the pause-first rule the canon relies on |
| **C** | **Both: command from above, take the helm at will** | **Chosen by the player.** Keeps the commander's game and adds the hands-on one; the biggest build of the three short of B |

## The design

### 1. Command view (unchanged controls)

Everything in today's command view stays: select, right-click to move or attack, groups 1–3, Q to aim the beam,
E for the Chrono surge, Space to pause, WASD/wheel for the camera. The battle opens paused here.

### 2. Helm view — "Take the helm" [F]

- **F** switches between command view and helm view (also a HUD button). The camera blends in about half a
  second to a chase view behind and above the Dreadnought.
- **Controls:** W/S throttle (stop, cruise, full), A/D turn, mouse aims a crosshair on the combat plane, **left
  mouse** fires the Dreadnought's lances at the crosshair (fast bolts), **Q** fires the Prismatic Beam straight at
  the crosshair (no aim mode needed) when charged, **E** the Chrono surge, **1–3** still select groups for the
  command view.
- While at the helm, the Dreadnought follows the player's throttle and turn, not its issued orders; every other ship
  keeps its orders and its own AI.
- **Space (pause) always returns to the command view**: orders are given from above, and on resume the player is
  back where they paused from (helm or command).
- The HUD in helm view: crosshair, throttle, hull/shield, beam and surge readiness, the comms log; the group cards
  and selection boxes hide.

### 3. Fast pace

- Speeds and fire rates are a tuning pass on the ship classes: movement ×2.5, turning ×2, weapon intervals about
  halved, bolt speeds raised so tracers read; ranges scaled so ships still close to fight. Damage tuned so a
  typical battle ends in two to four minutes.
- **Missiles.** Enemy capital ships (Tithe cruisers, Severant and Threshold capitals) fire homing missile salvos
  every few seconds; missiles hit hard. The Dreadnought and the Phantom squadrons carry **point defence** that
  shoots down missiles in a short radius at a steady rate, with a visible tracer and pop. The Dreadnought at the
  helm fires its point defence automatically.
- **Reinforcement waves.** A battle group can arrive after a delay (a new `ArriveAfterSeconds` on the battle group;
  0 = present at the start). A wave warps in with a flash and a comms line from the crew. Existing battles get
  one wave where their story supports it (the builder's call, kept in the battle data).

### 4. Cinematic moments

When the Prismatic Beam fires, or a capital ship (cruiser class and above, either side) is destroyed, the camera
cuts to a close orbit of the event for about 2.5 s with time slowed to about a third, then returns to the view
the player was in. Rules: never while paused; at most one every 10 s; any key skips; an "Cinematic cameras" On/Off
toggle in the settings menu (saved with the other settings).

### 5. Graphics

All from packs already installed (Nebula_VDB, Animated_Nebulas_Starter_Pack, Fire_EXP_Vol01_Free,
ShockwaveDistortion, NiagaraExamples, FreeStylizedLaserBeamVFX, scifi_kitbash) and the project's own fleet meshes;
free Fab store assets may be added; anything paid goes to the player with its price first.

- Volumetric nebula and a planet or star backdrop per arena.
- Explosions sized by ship class; capital-ship deaths add a shockwave distortion ring and debris.
- A shield-hit flare where the shield absorbs a hit; hull hits spark.
- Engine trails on every ship; smoke and small fires on ships below 40 % hull.
- Camera shake scaled by distance to explosions and heavy hits (gentler in command view).
- Post-process per arena: exposure, bloom, a light colour grade.
- Player-ship effects in cyan/white; warm effects for enemies only.

### 6. Battlefields

Four arena levels, each a valid combat level (the same tagged spawn points the combat manager uses):

- **L_Combat_LanternDrift** — refreshed: the nebula becomes volumetric, lanterns kept.
- **L_Combat_AsteroidField** — drifting rocks above and below the plane, a few large ones on it at the edges.
- **L_Combat_PlanetEdge** — a huge planet and its ring filling one side of the sky.
- **L_Combat_Graveyard** — wrecks of old fleets (the project's own ship meshes as hulks) around the battle.

A battle row gets an **Arena** (soft level reference; empty = the Lantern Drift). The builder assigns every story
battle an arena that fits its star and writes the choice into the battle data.

## Constraints

- C++ only in the `Aetheria` module; editor Python only for asset and level setup; the plugin stays Python-only.
- Canon fixed: names, ship classes, the 214 ships, abilities; comms lines in the formal naval-briefing register.
- Existing checks must still hold: `validate_combat_level()` on each arena, `validate_fleet()`, all automation
  tests, and the phase-6 check (opens paused; Q + click while paused queues the beam; Space fires it).
- Header changes batched so the editor restarts as few times as possible (the builder restarts it).

## Calls made after the builder check (marked as the designer's calls)

- **Waves and winning.** Waves are enemy-side only (the fleet's 214 ships are fixed; no late allied arrivals). A
  battle is not won while a wave is still due: if the field is cleared early, the next wave arrives at once
  rather than the player waiting. A wave's hull counts toward `WithdrawAtHullPct` only once it has arrived. A wave
  may be the objective group; hold battles still end on their timer.
- **The helm's guns.** The "lances" are the Dreadnought's existing main weapon. At the helm it stops firing on its
  own and fires at the crosshair while left mouse is held, at its normal rate; point defence stays automatic. Back
  in command view it fires on its own again. The helm is a different way to fight, not a stronger one.
- **Choosing the arena.** A star carries its arena (a new `Arena` on the star-node data, checked by
  `validate_star_chart`); a battle row's `Arena` overrides it when set; with neither, the Lantern Drift. So an
  ambush is fought in the arena of the star where it springs, and fixed story battles can name theirs.
- **Fab assets.** As agreed earlier in the project: free Fab assets are added and installed by the builder; paid
  ones go to the player with their price first. Every arena must still look right with only the installed packs.

## Left to the builder

Exact tuning numbers; which battles get waves and which arena; effect asset choices within the packs; the HUD
layout of the helm view within the existing HUD's style; the helm's camera offsets and blend; test names.
