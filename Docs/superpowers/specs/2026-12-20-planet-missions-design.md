# Planet missions (third person): design

Date: 2026-12-20. Status: approved approach ("a mix, run with it"); first mission = the Vault of Records.

## Intent

Give Aetheria a second way to play between leaps: the Captain on foot, in third person, on the surfaces of the
worlds in the star chart. The aim is the AAA feel the user asked for: a game that is more than a strategy screen.
Ground missions are a **mix**: mostly exploration and investigation, with short fights.

The first deliverable is **one complete mission**, at the **Vault of Records** (Act VII, node `VaultOfRecords`),
built as a reusable kit so later worlds (Ashfall Verge, Glass Sea, Cinder Archive surface) are mostly new levels and
data, not new code.

## Goals

- The player controls the Captain directly: WASD + mouse, over-the-shoulder camera, sprint, jump.
- Exploration: glowing points of interest the Captain scans (E); each scan adds an entry to a mission log.
- Short fights: a sidearm, cover by geometry (no cover-snap system), hit reactions and deaths from the Mannequins
  animation set; a few enemies per encounter.
- One player choice on the ground, advised by crew over the comm, never auto-resolved.
- The mission begins and ends in the existing campaign flow and changes campaign state the rest of the game can read.
- AAA look: Lumen, the Cinder Archive's ash-and-glass palette, cinematic post-process, Fab assets for dressing.

## Length and optional content [added 2026-12-20]

The user asked for longer missions with side content. The Vault of Records mission gets **optional side areas**
off the main descent: 2–3 sealed alcoves or ledges reached by short detours (a jump route, a lattice crawl, a
locked door opened by a scanned code), each holding an extra record, a small encounter or a lore find. Optional
objectives show in the log as "Optional". Target length with side areas: 20–30 minutes; the main path alone stays
10–15. Side quests, random rescue missions, relationships and companions are designed separately
(`2026-12-20-side-quests-companions-design.md`) and build on this kit; the kit must leave room for them
(a mission can be data-driven: its beats, scan targets, encounters and outcomes described by the level + a row).

## Non-goals (this design)

- Other worlds' missions (the kit must allow them; they are later work).
- Inventory, loot, levelling, multiple weapons, melee, grenades, vehicles, co-op.
- Outpost One and base building (a separate design).
- A bespoke Captain model. A stand-in is used until a coat-and-collar model is found (see Assets).
- A cover-snap system, ragdoll physics or dismemberment.

## Anti-goals (would make it a failure even if it works)

- Ground missions that change canon: the Listener's first message is still revealed by the existing Records council
  revelation (`Revelation_*` sequences); the mission retrieves the record, it does not reveal or decide it.
- Auto-resolved choices, or crew deciding for the player.
- A difficulty wall: a story player who is not a shooter player must be able to finish.
- Warm colours on the fleet's own gear (canon rule). The Captain's kit and HUD are cool cyan/white.

## Where it sits in the story

Today, arriving at `VaultOfRecords` (only reachable past the Pyre Gate) plays `VaultOfRecords_Arrival`
("The Vault of Records: the Archive core. It opens only past the Pyre Gate."), then the `Records` council, whose
revelations end on the Listener's first message: "It is a question."

New flow at that node:

1. `VaultOfRecords_Arrival` plays as today.
2. A new short sequence, `VaultOfRecords_Landing` (Vex/Lyra, formal naval register), proposes going down in person:
   the core record can be read from orbit (as today), but the lattice holds older records that only a landing party
   can reach, and the core reads cleaner on site. The player is **asked**: *Go down* or *Pull back* (the crew advise;
   the player decides). [My call, from the builder check: this keeps *Pull back* consistent with the `Records`
   council, which assumes the record is accessible.]
   - *Pull back* → the `Records` council runs exactly as today (the mission is optional; nothing is lost but its
     log entries and flag).
   - *Go down* → travel to the surface level.
3. The mission (below).
4. Extraction → back to `L_Command`; a debrief line (`VaultOfRecords_Debrief_Fought` / `_Quiet`) plays, then the
   `Records` council runs exactly as today.

Campaign state written by the mission (on the game instance, saved like the rest):
- Flag `VaultDescended` (went down), `VaultRouteFought` or `VaultRouteQuiet` (the route taken).
- A list of scanned record IDs (`SurfaceLog`), shown in the mission log and available to later dialogue.

## The mission: the Vault of Records

Setting: the polar shaft of the Cinder Archive. Glass lattice walls line the shaft (canon, BRIDGE_SPEC/WORLD_BIBLE).
Palette: ash `#2A2624` / `#4E4640` / `#8C8078`, glass `#9CC4D0`, cold white shaft light.

Beats (about 10–15 minutes):

1. **Landing.** The shuttle sets down on a ledge at the top of the shaft. Short on-foot tutorial prompts: move, look,
   sprint, jump, scan.
2. **Descent.** A spiral of ledges and lattice walkways down the shaft. 3–4 scannable records (Severant inscriptions,
   a dead survey drone, a lattice node). Each scan: a short comm line + a log entry.
3. **The fork.** A sealed gallery guarded by Archive sentries. Vex and Lyra each give advice (fight through: faster,
   loud; the maintenance lattice: longer, quiet, more records). The player picks by walking one way. This is the
   ground choice.
   - **Fight route:** one encounter of 3–4 sentries in the gallery, cover from pillars and lattice.
   - **Quiet route:** a longer traversal through the maintenance lattice, 2 extra records, one patrolling sentry that
     can be avoided or fought.
   - The route is **the path walked**, not whether the Captain fired: a lattice door seals behind the Captain a few
     metres into either branch, so the choice locks then (`VaultRouteFought` or `VaultRouteQuiet`). Fighting the
     patrol on the quiet route does not change the route. [My call, from the builder check.]
4. **The core.** Both routes meet at the Vault core. A single interaction retrieves the record (no reveal here: the
   comm line says the record must be read aboard).
5. **Extraction.** A short final encounter (2 sentries) on the way back to the shuttle, or none on the quiet route
   if the patrol was avoided; board the shuttle → back to the bridge.

### Enemies

**Archive sentries** [NEW; approved by the user 2026-12-20]: Severant automated defences that still guard the
Archive. Glass-and-ash constructs with a hostile red-violet core glow. They hold position or patrol, take cover,
fire slow, visible bolts (dodgeable), have a short telegraph before firing. Few in number; each fight is short.
(Canon has the Severants holding the Archive; automated guardians avoid putting Severant people in the Captain's
sights before the Records council.)

### Failure

The Captain has health that regenerates out of combat. When downed: a short fade, restart at the last checkpoint
(landing, fork, core) with full health. No game over, no lost progress beyond the checkpoint.

## Controls

Enhanced Input, a new `IMC_Surface` with `IA_Move`, `IA_Look`, `IA_Jump`, `IA_Sprint`, `IA_Scan` (E), `IA_Fire`
(LMB), `IA_Aim` (RMB, tighter camera), `IA_Interact` (E on interactables; scan and interact share E, the nearest
target wins), `IA_Log` (Tab, mission log), `IA_Pause` (Esc, the existing settings menu). Mouse and keyboard;
gamepad is not required (no other screen supports it).

## HUD

Minimal, cool cyan/white: a thin health arc, the current objective line, a scan prompt when a target is in range,
a crosshair while aiming, comm subtitles with the speaker's name, and the mission log on Tab.

## Approaches considered

1. **C++ kit in the game module, thin Blueprint children (chosen).** Character, controller, game mode, scan
   component, sentry, mission flow and HUD in `Source/Aetheria`; `BP_*`/`WBP_*` children hold meshes, animations,
   sounds. Matches how the ships, combat and command layer were built (CLAUDE.md: the MCP Blueprint tools cannot
   make enum-typed variables, so logic lives in C++), and is testable with automation tests.
2. **Adapt the `AIvsAISystem` pack's FPS character and AI.** Fastest start, but it is first-person, Blueprint-only,
   and its AI and HUD would need rewriting to fit the look, the comm/dialogue system and campaign state.
3. **Lyra-style modular gameplay (GAS, gameplay abilities).** Most scalable for many weapons and abilities, but far
   heavier than one sidearm and a scanner; YAGNI for this scope.

## The how, as decided

- **Kit** (C++, `Source/Aetheria`): `AAetheriaCaptainCharacter` (third-person movement, camera boom, aim, sprint,
  health/regen, sidearm fire, scan/interact), `AAetheriaSurfaceController`, `AAetheriaSurfaceGameMode`,
  `UAetheriaScanTargetComponent` (record ID, title, comm line), `AAetheriaArchiveSentry` + a simple C++ AI
  controller (hold/patrol, see, telegraph, fire, take cover at authored points), `AAetheriaMissionDirector`
  (beats, checkpoints, objectives, route choice, extraction, writes campaign state), `UAetheriaSurfaceHUD`.
  The existing `AAetheriaCharacter` (top-down template) is not reused.
- **Level**: `L_Surface_VaultOfRecords` in `/Game/Aetheria/Maps`, added to MapsToCook.
- **Campaign hand-off**: the game instance carries `PendingSurfaceMission` (like `PendingBattle`); the command
  controller travels to the surface level and, on return, plays the debrief and runs the `Records` council. New
  narrative rows go in `BuildData/Narrative/*.json` and are loaded with `load_narrative_tables`.
- **Saving**: no saving on the surface. One new save point: the game autosaves when the landing question is shown
  (`NextScreen` = the landing question), so quitting mid-mission and continuing returns to that question, not to
  the Pyre Gate before the leap. [My call, from the builder check.] The star-map autosave rule is otherwise
  unchanged.
- **Assets**:
  - Fab: Claude installs free Fab listings through the editor's Fab tools (as for the visual upgrade); anything
    paid goes to the user with its price first. The look must hold with on-disk assets alone if no Fab asset fits.
  - Captain stand-in: the Mannequin (`SKM_Manny`) with dark naval-coat colours, using the Mannequins pistol/rifle,
    hit-react and death animations. A coat-and-collar model is searched on Fab (free first; anything paid comes to
    the user with its price).
  - Sentries: `SciFiSoldier02` (same skeleton family) retargeted from its UE4 skeleton to Manny's (IK Retargeter) and re-materialed as glass/ash with a red-violet core, or a Fab
    robot/construct if a better free one exists.
  - Vault: `scifi_kitbash` structural pieces re-materialed to ash and glass, plus Fab rock/cliff and glass assets;
    Lumen, volumetric fog in the shaft, the cinematic post-process from the battle map.
- **Restarts**: all new headers land together so the editor restarts once (Claude does it); the rest goes in with
  Live Coding.
- **Tests**: automation tests for the mission flow (beats, route choice, checkpoints, campaign flags), scanning
  (log entries, no duplicates), health/damage/regen, sentry fire telegraph, and the game-instance hand-off.

## Left to the builder

Exact level layout and encounter placement within the beats; tuning numbers (health, damage, regen delay, sentry
fire rate, camera boom length); which Fab assets dress the vault; comm line wording within the formal naval
register; the HUD's exact layout within the style above.
