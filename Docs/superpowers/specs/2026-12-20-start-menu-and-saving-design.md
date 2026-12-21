# Start menu and saving — design

Approved 2026-12-20 ("yes include saving, run with it"). Branch `start-menu-saving`.

## Intent

The game should open the way a finished game does: a striking title screen that sets the tone, then the
Captain's Commission. Today it boots straight into L_Command on the Commission screen and nothing survives
quitting. A start menu without Continue is half-hollow, so saving is part of this work.

## Goals

- A title screen the game opens on, with New Game, Continue, Settings, Quit.
- Saving and loading one campaign, so Continue resumes it.
- Settings for graphics and audio that apply at once and persist.
- AAA presentation: the bridge-era palette, a slow cinematic camera, the fleet, the Arch Wake nebula.

## Non-goals

- Multiple save slots, manual save/load screens, cloud saves.
- Saving mid-battle or mid-dialogue. A load always lands on the star map at the saved node.
- Key rebinding, accessibility suite, localisation.
- New hull models for canon ships (the fleet keeps its own meshes). Fab music or ambience may replace the
  generated `M_*`/`A_*` audio on the title only if a free track fits the tone.
- The other queued sub-projects (in-game pause menu restyle, cutscenes, planet missions, base building).

## Anti-goals

- A Continue that loses or corrupts progress, or silently loads a different state than was saved.
- Saving in the middle of a choice: a council or the Commission must never be skippable by quit-and-reload.
- Warm colours on the fleet, or menu chrome that clashes with the existing cyan-on-dark UI.

## Constraints

- C++ only in the `Aetheria` module; BP/WBP assets stay thin children (CLAUDE.md).
- All campaign state already lives as UPROPERTYs on `UAetheriaGameInstance` (Campaign and Act VII categories).
- MapsToCook must gain the new map; GameDefaultMap moves to it. The editor startup map may stay L_Command.
- Code changes are batched so the editor restarts at most once (user request, 2026-12-20). New UPROPERTYs,
  new classes and new UFUNCTIONs need an editor-closed rebuild; function bodies can go through Live Coding.
- Fab: free assets install freely; paid ones need the user's yes with the price.

## Approaches

1. **Title map + generic save (chosen).** A small `L_Title` map with a cinematic camera, a `UAetheriaTitleMenu`
   widget, and a `UAetheriaSaveGame` that stores the game instance's `SaveGame`-tagged properties as bytes
   (`FObjectAndNameAsStringProxyArchive`, `ArIsSaveGame`). New fields are saved by adding the `SaveGame`
   specifier; nothing has to be listed twice. Cost: a new map to dress and cook.
2. Menu overlaid on L_Command before the Commission. No new map, but the bridge is already busy with per-node
   scenery and the crew, and menu state would tangle with the command controller's screen flow.
3. Hand-written save struct mirroring every field. Explicit, but every future field must be added in two places,
   and a missed one silently drops progress (anti-goal).

## Design

### Title screen (`L_Title`)
- New map `/Game/Aetheria/Maps/L_Title`: the Arch Wake nebula sky sphere (`MI_ArchWake_Nebula`), the Crystal
  Dreadnought and a handful of Phantom/Corsair escorts, a CineCamera on a slow looping drift (Level Sequence
  or a simple C++ rotating rig — builder's call), the post-process grade from L_Command.
- `AAetheriaTitleGameMode` + `AAetheriaTitleController` (UI-only input, mouse shown). Plays `A_Bridge_Hum`
  under the menu.
- `UAetheriaTitleMenu` (WBP_TitleMenu child): title "AETHERIA" with "BEYOND THE ARCH" beneath, cool white;
  buttons NEW GAME, CONTINUE, SETTINGS, QUIT, mouse and keyboard (arrow keys + Enter) navigable, with the Fab
  Sci-Fi UI Sound Effects Pack on hover and press. Gamepad is not required (no other screen supports it).
  CONTINUE is disabled when no save exists, and shows the save's summary (Captain name, act, node) when one does.
- NEW GAME with a save present asks for confirmation ("Begin a new command? The current campaign will be
  overwritten.") before discarding it.

### Flow
- New Game: `ResetCampaign()`, `NextScreen = NewGame`, open L_Command (Commission as today).
- Continue: load the save into the game instance, `NextScreen = StarMap`, open L_Command.
- Quit: quit the game.
- An in-game way back to the title is out of scope; Quit from the title is the only exit it adds.

### Saving
- `UAetheriaSaveGame : USaveGame` holds `int32 Version`, a summary (`CaptainName`, `CurrentAct`, `CurrentNode`,
  `FDateTime SavedAt`) and `TArray<uint8> CampaignBytes`.
- Every campaign UPROPERTY on `UAetheriaGameInstance` gains the `SaveGame` specifier. Data-table references
  (`Category="Data"`) and transient UI state (`LastReport`, `NextScreen`) do not.
- `UAetheriaGameInstance::SaveCampaign()` / `LoadCampaign()` / `HasSave()` / `DeleteSave()`; one slot,
  `"Campaign"`, user index 0.
- **One autosave point (builder-check ruling, my call):** whenever the star map is shown with nothing pending
  on the command controller (no queued council, no pending battle). Loading lands on the star map, and the
  controller's star-map path does not re-run a node's arrival flow, so saving right after a leap, a battle or
  a council would skip that node's sequence, battle or follow-up council on reload. The idle star map is the
  only state that restores exactly. This still covers "after each battle or council outcome" and "when an act
  starts": each of those returns to the star map once resolved.
- The slice-end screen is never saved; the save stays at the last idle star map, so Continue replays the final
  node. An act's end moves straight into the next act's star map, which is saved as normal.
- `PendingBattle` / `PendingBattleCouncil` are not saved (always None at the save point). `LastReport` and
  `NextScreen` are not saved; Continue sets `NextScreen = StarMap`.
- New Game keeps the old save until the first autosave of the new campaign, so quitting during the Commission
  leaves the old campaign reachable. The overwrite warning says the old campaign is replaced "once you reach the
  star map".
- Load reads the bytes into a temporary `UAetheriaGameInstance` object, checks them, and only then resets the
  live game instance and copies the `SaveGame` fields across. A save whose `Version` is newer than the game's,
  or that fails to read, is reported on the title ("This save could not be read.") and CONTINUE stays off; the
  live game instance is never touched.

### Settings
- `UAetheriaSettingsMenu` (WBP_SettingsMenu child), opened from the title: overall quality (Low/Medium/High/Epic),
  resolution, window mode, VSync, and Master / Music / Effects volume.
- Graphics through `UGameUserSettings` (applies and persists itself). Volumes through a project sound mix and
  three sound classes, created by this work (the project has none); the `M_*`, `A_*` and `S_*` sounds are assigned to Music, Ambience-as-Music and Effects
  respectively (builder may split Ambience out). Volumes persist in the save's settings (or a small separate
  `USaveGame` slot `"Settings"`, builder's call) and apply on boot.

### Look (AAA bar)
- Menu chrome matches the existing UI: dark translucent panels, cyan accent `#38E1FF`, white text, thin rules.
- Use any Fab assets that fit (user, 2026-12-20: "use any fab assets available"): the packs already in the
  project (Animated Nebulas, Nebula_VDB, Niagara Examples, Fire/EXP, Shockwave, Stylized Laser Beam,
  scifi_kitbash) and any free Fab listing — sci-fi UI kits, fonts, menu sounds, ambient VFX for the title scene.
  Paid listings are named with their price and wait for the user's yes. Commit only the referenced files.
- Subtle motion: title fade-in, button hover glow, camera drift. No warm colours.

## Checks
- Automation tests: save/load round-trip restores every `SaveGame` field (sets, maps, arrays included); a
  corrupt or newer-version save is rejected without touching the game instance; `HasSave` tracks
  save/delete.
- Existing `Aetheria.*` tests, `validate_narrative`, `validate_star_chart`, `validate_fleet` stay clean.
- PIE from L_Title: New Game reaches the Commission; play to the star map; quit PIE; Continue lands on the
  star map at the same node with the same Phantom count and flags.
- Packaging note: `L_Title` added to MapsToCook; GameDefaultMap = L_Title.

## Left to the builder
- Camera rig technique, exact autosave call sites, sound class split, settings persistence slot, widget layout
  details within the look above.
