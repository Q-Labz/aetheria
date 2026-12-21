# Start Menu and Saving Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The game opens on a cinematic title screen with New Game, Continue, Settings and Quit, backed by one autosaved campaign slot and persistent graphics/audio settings.

**Architecture:** Every header lands in Task 1 with stub bodies and failing tests, so the editor restarts exactly once; every later C++ change is a function body applied through Live Coding with the editor open. The save stores the game instance's `SaveGame`-tagged properties as bytes; the title is a small map with its own game mode, controller and two C++ widgets with thin WBP children.

**Tech Stack:** UE 5.9 C++ (`Source/Aetheria`), UMG, USaveGame, UGameUserSettings, SoundMix/SoundClass, unreal-mcp tools, Fab.

**Spec:** `Docs/superpowers/specs/2026-12-20-start-menu-and-saving-design.md`

## Global Constraints

- C++ only in `Source/Aetheria`; BP/WBP assets are thin children; compile each BP after editing (CLAUDE.md).
- One editor restart for this whole plan (Task 1). After it, only function bodies change (Live Coding: `LiveCodingToolset.LiveCodingToolset.CompileLiveCoding`). A new UPROPERTY/UFUNCTION/class after Task 1 is a plan defect: rule and batch it, never restart silently.
- Ask the user to close/open Unreal; never switch git branches while Unreal has the project's files open.
- Save slot `"Campaign"`, user index 0; settings slot `"Settings"`. `UAetheriaSaveGame::CurrentVersion = 1`.
- Never saved: `Category="Data"` properties, `LastReport`, `NextScreen`, `PendingBattle`, `PendingBattleCouncil`.
- Autosave only when the star map is shown with nothing pending. Never mid-choice.
- Load never half-applies: read into a temporary object, validate, then reset and copy.
- Palette: panels `AetheriaUI::PanelBackground`, accent `AetheriaUI::Cyan` (#38E1FF), text `AetheriaUI::TextColor`. No warm colours.
- Copy: title "AETHERIA", subtitle "BEYOND THE ARCH"; buttons "NEW GAME", "CONTINUE", "SETTINGS", "QUIT"; overwrite prompt "Begin a new command? Your current campaign will be replaced once you reach the star map."; unreadable save "This save could not be read."
- Fab: free assets freely (Sci-Fi UI Sound Effects Pack, Hove Audio, is being installed); paid need the user's yes with the price; commit only referenced files.
- Commits by path with a message file; attribution `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. A save made, then the game updated with a new campaign field: the old save loads, the new field keeps its default.
2. Continue pressed with a save whose node no longer exists in the act's chart: lands on the star map at the act's start node, not a blank map.
3. Volume sliders at 0: sound is silent but the next boot restores 0, not the default.
4. Quitting PIE mid-council then Continue: resumes at the last idle star map, the council still unheld.
5. Two rapid clicks on NEW GAME / CONTINUE: one level load, no double reset.

---

### Task 1: Every header, stubs, failing tests — the one restart

**Files:**
- Create: `Source/Aetheria/AetheriaSaveGame.h/.cpp`, `Source/Aetheria/AetheriaTitle.h/.cpp`, `Source/Aetheria/Tests/AetheriaSaveTest.cpp`
- Modify: `Source/Aetheria/AetheriaGameInstance.h/.cpp`, `Source/Aetheria/AetheriaCommandController.h/.cpp`, `Source/Aetheria/Aetheria.Build.cs` (only if a module is missing)

**Interfaces (Produces):**
- `UAetheriaSaveGame : USaveGame` — `static constexpr int32 CurrentVersion = 1;` UPROPERTYs `int32 Version`, `FString CaptainName`, `int32 CurrentAct`, `FName CurrentNode`, `FDateTime SavedAt`, `TArray<uint8> CampaignBytes`.
- `UAetheriaSettingsSave : USaveGame` — `float Master = 1, Music = 0.8, Effects = 1`.
- `UENUM(BlueprintType) enum class E_Volume : uint8 { Master, Music, Effects };` (in `AetheriaSaveGame.h`).
- `UAetheriaGameInstance` (all `BlueprintCallable`/`BlueprintPure`, Category "Save"):
  - `bool SerializeCampaign(TArray<uint8>& Out) const;`
  - `bool DeserializeCampaign(const TArray<uint8>& In, int32 Version);` — false and untouched on bad bytes or `Version > CurrentVersion`
  - `bool SaveCampaign();` `bool LoadCampaign();` `bool HasSave() const;` `void DeleteSave();`
  - `UAetheriaSaveGame* PeekSave() const;` — the slot's summary, or null if absent/unreadable
  - `float GetVolume(E_Volume Which) const;` `void SetVolume(E_Volume Which, float Value);` `void ApplyAudioSettings();`
  - Add `SaveGame` to every Campaign/Act VII UPROPERTY except those listed in Global Constraints.
- `AAetheriaCommandController`: `void AutosaveIfIdle();` (called last in `ShowStarMap`), `bool IsIdleForSave() const;`
- `AetheriaTitle.h`: `AAetheriaTitleGameMode : AGameModeBase`, `AAetheriaTitleController : APlayerController` (UI-only, cursor shown, plays `A_Bridge_Hum`, shows `UAetheriaTitleMenu` from `TSoftClassPtr` `/Game/Aetheria/UI/WBP_TitleMenu.WBP_TitleMenu_C`), `AAetheriaCameraDrift : AActor` (CineCamera child; `FVector OrbitCentre`, `float Radius = 6000`, `float Height = 900`, `float DegreesPerSecond = 1.5`; becomes view target on BeginPlay), `UAetheriaTitleMenu : UAetheriaCommandWidget` (handlers `HandleNewGame`, `HandleContinue`, `HandleSettings`, `HandleQuit`, `HandleConfirmNew`, `HandleCancelNew`; `BindWidgetOptional` buttons `NewGameButton`, `ContinueButton`, `SettingsButton`, `QuitButton`, `ConfirmButton`, `CancelButton`, texts `SaveSummaryText`, `MessageText`; `bool bLeaving`), `UAetheriaSettingsMenu : UAetheriaCommandWidget` (combo `QualityBox`, `ResolutionBox`, `WindowModeBox`, check `VSyncBox`, sliders `MasterSlider`, `MusicSlider`, `EffectsSlider`, `BackButton`; handlers per control; `FOnSettingsClosed OnClosed`).
- Every function body is a stub returning false/0/null/doing nothing, except trivial accessors the tests do not exercise.

- [ ] **Step 1: Write `Tests/AetheriaSaveTest.cpp`**

```cpp
// Aetheria.Save.RoundTrip: set CaptainName "Test Captain", Instability 61, PhantomShipsActive 180,
// CurrentNode "EmberRelay", ChartedRoutes {"R1","R2"}, StoryFlags {"Council_C1"}, CrewLoyalty[JaxMercer]=73,
// States {"Archive":"Open"}, CurrentAct 7, SeverantStanding 5, PendingShipments 1 entry, LastReport "x".
// SerializeCampaign -> true; ResetCampaign(); DeserializeCampaign(bytes, CurrentVersion) -> true;
// every field above equals what was set, except LastReport, which is empty (not saved).
// Aetheria.Save.RejectsBadData: DeserializeCampaign({1,2,3}, 1) -> false; Instability still 61.
//   DeserializeCampaign(goodBytes, CurrentVersion + 1) -> false; Instability still 61.
// Aetheria.Save.Slot: DeleteSave(); HasSave() false; SaveCampaign() true; HasSave() true;
//   PeekSave()->CaptainName == "Test Captain", ->CurrentAct == 7; DeleteSave(); HasSave() false.
//   Uses slot "Campaign" — the test saves and restores any existing slot bytes around itself.
// Aetheria.Save.Volume: SetVolume(Music, 0.0); GetVolume(Music) == 0.0; SetVolume(Effects, 1.7) clamps to 1.0.
```

Each test constructs a `NewObject<UAetheriaGameInstance>()` (no world needed) and loads data-table defaults only if a field under test requires them.

- [ ] **Step 2: Write the headers and stub bodies listed in Interfaces; add `SaveGame` specifiers**

- [ ] **Step 3: Ask the user to close Unreal; rebuild**

Run: `D:\UE_5.9\Engine\Build\BatchFiles\Build.bat AetheriaEditor Win64 Development "-Project=D:\UE_5.8\Aetheria 5.9\Aetheria.uproject" -WaitMutex -NoHotReload`
Expected: `Result: Succeeded`, no `error`/`warning C` lines.

- [ ] **Step 4: User reopens Unreal; run the new tests (RED)**

Run: `AutomationTestToolset.DiscoverTests`, then `RunTestsByFilter {"filterExpression":"StartsWith:Aetheria.Save."}`
Expected: 4 tests, all Fail (stubs). Existing `StartsWith:Aetheria.` others still pass.

- [ ] **Step 5: Commit** `Save/title scaffolding: headers, stubs, failing tests`

### Task 2: Save system bodies (Live Coding)

**Interfaces:** Consumes Task 1. Produces working `SerializeCampaign`/`DeserializeCampaign`/`SaveCampaign`/`LoadCampaign`/`HasSave`/`DeleteSave`/`PeekSave`, `AutosaveIfIdle`, `IsIdleForSave`.

- [ ] **Step 1: Implement serialization** — `FMemoryWriter` + `FObjectAndNameAsStringProxyArchive(Ar, true)` with `ArIsSaveGame = true`, `Serialize(this)`-style over the GI's properties (`GetClass()->SerializeTaggedProperties` or `Serialize` with the proxy). Deserialize into a temporary `NewObject<UAetheriaGameInstance>(GetTransientPackage())`; on success `ResetCampaign()` then copy each `CPF_SaveGame` property with `FProperty::CopyCompleteValue_InContainer`. Unknown/missing fields keep defaults (Review Focus 1).
- [ ] **Step 2: Implement slot functions** with `UGameplayStatics::SaveGameToSlot/LoadGameFromSlot/DoesSaveGameExist/DeleteGameInSlot`; `SavedAt = FDateTime::Now()`.
- [ ] **Step 3: `IsIdleForSave`** = `PendingNextCouncil`, `PendingStartBattle`, `PendingAftermath`, `GI->PendingBattle` all `NAME_None`; `AutosaveIfIdle` calls `GI->SaveCampaign()` when idle. `LoadCampaign` with a `CurrentNode` absent from the act's DT_StarNodes sets it to the chart's start node (Review Focus 2) — add `Aetheria.Save.UnknownNode` assertions to the RoundTrip test body.
- [ ] **Step 4: Live Coding compile; run `StartsWith:Aetheria.`** Expected: all pass (Save.* 4/4 plus existing 4).
- [ ] **Step 5: Commit** `Saving: one campaign slot, autosave on an idle star map`

### Task 3: Settings and audio classes

**Files:** Create assets `/Game/Aetheria/Audio/Mix/SC_Master`, `SC_Music`, `SC_Effects` (Music and Effects children of Master), `SCM_Aetheria`. Modify `AetheriaGameInstance.cpp` (volume bodies), `AetheriaTitle.cpp` (`UAetheriaSettingsMenu` bodies).

- [ ] **Step 1: Create the sound classes and mix** (editor tools); assign `M_*` and `A_*` to `SC_Music`, `S_*` and the Fab UI sounds used to `SC_Effects`. Save.
- [ ] **Step 2: Volume bodies** — `SetVolume` clamps 0..1, stores in `UAetheriaSettingsSave` slot "Settings", calls `ApplyAudioSettings`; `ApplyAudioSettings` = `SetSoundMixClassOverride(SCM_Aetheria, SC_x, volume, 1, 0)` for each + `PushSoundMixModifier`. Called from GI `Init` too (Review Focus 3).
- [ ] **Step 3: `UAetheriaSettingsMenu` bodies** — options filled from `UGameUserSettings` (`GetOverallScalabilityLevel`, `GetScreenResolution`, `GetFullscreenMode`, `IsVSyncEnabled`, `UKismetSystemLibrary::GetSupportedFullscreenResolutions`); each change calls the setter then `ApplySettings(false)`; quality labels Low/Medium/High/Epic = 0..3. `BuildDefaultLayout` uses `AetheriaUI` helpers.
- [ ] **Step 4: Live Coding; run `StartsWith:Aetheria.`** Expected all pass.
- [ ] **Step 5: Commit** `Settings: graphics through GameUserSettings, three volume sliders`

### Task 4: Title menu and flow

**Files:** Modify `AetheriaTitle.cpp`. Create `/Game/Aetheria/UI/WBP_TitleMenu` (child of `UAetheriaTitleMenu`), `/Game/Aetheria/UI/WBP_SettingsMenu`, `/Game/Aetheria/Core/BP_TitleGameMode` (child, `PlayerControllerClass` = `AAetheriaTitleController`, no pawn).

- [ ] **Step 1: `UAetheriaTitleMenu` bodies** — `BuildDefaultLayout`: left-aligned column, title 64 pt cool white, subtitle 18 pt Cyan with letter spacing, buttons 18 pt; confirm panel hidden. `NativeConstruct`: `ContinueButton` enabled only if `PeekSave()` succeeds; `SaveSummaryText` = "<Captain> · Act <N> · <Node display name>"; if a save exists but `PeekSave()` is null, `MessageText` = unreadable copy. Hover/press sounds from the Fab pack via `AetheriaAudio::PlayUI` (add the two names it uses to Global Constraints when the pack lands).
- [ ] **Step 2: Flow** — New Game (save present → confirm panel; else proceed): `ResetCampaign()`, `NextScreen = "NewGame"`, `OpenLevel("L_Command")`. Continue: `LoadCampaign()` → `NextScreen = "StarMap"`, `OpenLevel`; on false show the unreadable message. Quit: `UKismetSystemLibrary::QuitGame`. `bLeaving` blocks repeat clicks (Review Focus 5). Keyboard: focus `NewGameButton` (or Continue when enabled) on construct; arrows move focus.
- [ ] **Step 3: Live Coding; create the WBP children and BP_TitleGameMode; compile each.** Expected: compile results `[]`.
- [ ] **Step 4: Commit** `Title menu: New Game, Continue, Settings, Quit`

### Task 5: L_Title map and project config

**Files:** Create `/Game/Aetheria/Maps/L_Title`. Modify `Config/DefaultEngine.ini` (`GameDefaultMap`), `Config/DefaultGame.ini` (`+MapsToCook` L_Title).

- [ ] **Step 1: Build the map** — World Settings GameMode = `BP_TitleGameMode`; sky sphere with `MI_ArchWake_Nebula`; `SM_CrystalDreadnought` at origin; 4–6 `SM_PhantomCruiser`/`SM_CorsairGunship` escorts (x5 scale pattern from L_Command); `AAetheriaCameraDrift` orbiting the Dreadnought; directional light + skylight, Lumen; PostProcessVolume (Infinite Extent) copied from L_Command's grade; optional Fab ambient VFX (Niagara Examples / Nebula_VDB) if it reads well. Save.
- [ ] **Step 2: Config** — `GameDefaultMap=/Game/Aetheria/Maps/L_Title.L_Title`; add `+MapsToCook=(FilePath="/Game/Aetheria/Maps/L_Title")`. `EditorStartupMap` unchanged.
- [ ] **Step 3: PIE on L_Title, screenshot** — title, menu and drift visible; send to the user.
- [ ] **Step 4: Commit** map, config and only the referenced Fab files.

### Task 6: End-to-end, checks, review, PR

- [ ] **Step 1: PIE run** from L_Title: New Game → Commission → `advance` to the star map (autosave) → stop PIE → PIE again → CONTINUE enabled with the summary → Continue lands on the star map at the same node, same Phantom count and flags (`set_campaign_values` readback). Then New Game → confirm → Commission; stop; Continue still loads the old campaign (Review Focus 4 path: kept until first autosave).
- [ ] **Step 2: Checks** — `StartsWith:Aetheria.` all pass; `validate_narrative`, `validate_star_chart`, `validate_fleet` return `[]`.
- [ ] **Step 3: Final whole-branch review** by a fresh reviewer on the most capable model with this plan's Review Focus; fix Critical/Important with a test watched failing first (Live Coding only).
- [ ] **Step 4: Push `start-menu-saving`, open a PR into `act-viii-iron-tithe`; merge only on the user's OK.**
