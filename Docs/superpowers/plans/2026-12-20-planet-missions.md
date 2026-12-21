# Planet Missions (kit + Vault of Records) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A reusable third-person ground-mission kit and the first mission on it, the Vault of Records (Act VII), with optional side areas, offered between the node's arrival sequence and its `Records` council.

**Architecture:** C++ in `Source/Aetheria` with thin `BP_*`/`WBP_*` children, like ships/combat/command. A data row (`DT_SurfaceMissions`) describes each mission; a level holds its layout; an `AAetheriaMissionDirector` in the level runs beats, checkpoints, the route choice and extraction, then writes campaign state to the game instance and travels back to `L_Command`, which plays the debrief and continues the node.

**Tech Stack:** UE 5.9 C++ (Character, Enhanced Input, AIModule, UMG), automation tests, editor Python for asset setup only, Fab via the editor's Fab tools.

**Spec:** `Docs/superpowers/specs/2026-12-20-planet-missions-design.md` (later work: `2026-12-20-side-quests-companions-design.md`, not built here).

## Global Constraints

- C++ only in the `Aetheria` module; editor Python only for asset setup, never runtime logic.
- Canon is fixed; Archive sentries are approved [NEW]; the Listener's message is revealed only by the existing `Records` council revelations.
- Crew advise; the player decides. *Go down* / *Pull back* and the route fork are player choices, never auto-resolved.
- No warm colours on the Captain's kit or HUD (cool cyan/white); sentries use a red-violet core (`#5A1030`→`#3A2A80` family).
- Narrator/AI lines: formal naval-briefing register. Narrative rows go in `BuildData/Narrative/*.json`, loaded with `AetheriaNarrativeToolset.load_narrative_tables`.
- All new headers/UPROPERTY/UFUNCTION land in Task 1 so the editor restarts once (Claude does it: check no dirty packages and no PIE, `unreal.SystemLibrary.quit_editor()`, `Build.bat`, relaunch, `DiscoverTests`). Later tasks are body-only, via Live Coding.
- No saving on the surface; one new autosave when the landing question is shown.
- Mouse and keyboard; gamepad not required.
- Free Fab assets may be installed; paid ones go to the user with the price first.

## Review Focus

1. Captain downed right after the route-lock door or at the core → respawns at the right checkpoint (fork side already locked, core not re-locked), health full, live sentries reset, dead ones stay dead. Test: `Aetheria.Surface.Director.CheckpointAfterLock` (Task 3).
2. Scanning one target twice, or Continue after a finished mission → no duplicate `SurfaceLog` entries. Test: `Aetheria.Surface.Scan.NoDuplicates` (Task 2) and the save round-trip in `Aetheria.Surface.Handoff.SaveRoundTrip` (Task 5).
3. Returning to `L_Command` after the mission → input mode, cursor and view are the command screen's (UIOnly dialogue, cursor visible), not the surface's (game-only, hidden cursor). Test: PIE check in Task 8, step 2.
4. Quitting mid-mission → Continue lands on the landing question, `VaultDescended` not set, no half-written route flag. Test: `Aetheria.Surface.Handoff.QuitMidMission` (Task 5).
5. *Pull back* → the `Records` council runs as before, no surface flags set, the offer is not shown again on a later visit. Test: `Aetheria.Surface.Handoff.PullBack` (Task 5).

---

### Task 1: Scaffolding: every header, stubs, failing tests (the one restart)

**Files:**
- Create: `Source/Aetheria/AetheriaSurfaceTypes.h`, `AetheriaHealthComponent.h/.cpp`, `AetheriaScanTargetComponent.h/.cpp`, `AetheriaSurfaceBolt.h/.cpp`, `AetheriaCaptainCharacter.h/.cpp`, `AetheriaSurfaceController.h/.cpp`, `AetheriaSurfaceGameMode.h/.cpp`, `AetheriaArchiveSentry.h/.cpp`, `AetheriaSentryAIController.h/.cpp`, `AetheriaMissionDirector.h/.cpp`, `AetheriaSurfaceHUD.h/.cpp`, `AetheriaSurfaceOffer.h/.cpp`
- Modify: `AetheriaTypes.h` (`FS_NodeEvent`), `AetheriaGameInstance.h/.cpp`, `AetheriaCommandController.h/.cpp`, `Aetheria.Build.cs` (add `AIModule`, `NavigationSystem`, `EnhancedInput` if missing)
- Test: `Source/Aetheria/Tests/AetheriaSurfaceTest.cpp`

**Interfaces (Produces, used by every later task):**
- `AetheriaSurfaceTypes.h`: `UENUM() enum class E_SurfaceRoute : uint8 { None, Fought, Quiet };` `UENUM() enum class E_MissionBeat : uint8 { Landing, Descent, Fork, Core, Extraction, Done };` `USTRUCT() FS_SurfaceMission : FTableRowBase { FText Title; TSoftObjectPtr<UWorld> Level; FName LandingSequence; FName DebriefFought; FName DebriefQuiet; FName DescendedFlag; FName FoughtFlag; FName QuietFlag; }`.
- `FS_NodeEvent` gains `UPROPERTY() FName SurfaceMission = NAME_None;`.
- `UAetheriaHealthComponent : UActorComponent`: `float MaxHealth=100, RegenDelay=4, RegenPerSecond=25; bool bRegenerates=true;` `float ApplyDamage(float Amount)` (returns health left), `void Restore()`, `float GetHealth() const`, `bool IsDown() const`, `UPROPERTY(BlueprintAssignable) FOnDowned OnDowned`, `FOnDamaged OnDamaged(float Health)`.
- `UAetheriaScanTargetComponent : USceneComponent`: `FName RecordID; FText Title; FText CommLine; E_Speaker Speaker; bool bOptional; float ScanRange=350;` `bool IsScanned() const`, `void MarkScanned()`.
- `AAetheriaSurfaceBolt : AActor`: `void Launch(const FVector& Dir, float Speed, float Damage, AActor* Shooter)`; damages the first `UAetheriaHealthComponent` it overlaps, ignores `Shooter`.
- `AAetheriaCaptainCharacter : ACharacter`: components `USpringArmComponent* Boom`, `UCameraComponent* Camera`, `UAetheriaHealthComponent* Health`; `float WalkSpeed=380, SprintSpeed=620, AimBoomLength=180, BoomLength=320;` `bool TryScanOrInteract()` (nearest unscanned target / interactable within range → scan or interact; returns true if something happened), `void Fire()`, `void SetAiming(bool)`, `void SetSprinting(bool)`, `UAetheriaScanTargetComponent* FindScanTarget() const`.
- `AAetheriaSurfaceController : APlayerController`: binds `IMC_Surface` actions (`IA_Move, IA_Look, IA_Jump, IA_Sprint, IA_Scan, IA_Fire, IA_Aim, IA_Log, IA_Pause`) as soft `UInputAction`/`UInputMappingContext` properties; shows the HUD.
- `AAetheriaSurfaceGameMode : AGameModeBase` (defaults: Captain pawn, surface controller).
- `AAetheriaArchiveSentry : ACharacter`: `UAetheriaHealthComponent* Health` (`bRegenerates=false`, `MaxHealth=60`); `float TelegraphTime=0.6, FireInterval=2.2, BoltSpeed=1800, BoltDamage=12, SightRange=2200;` `bool bPatrol;` `TArray<AActor*> PatrolPoints, CoverPoints;` `void BeginTelegraph()`, `bool IsTelegraphing() const`, `void FireAt(const FVector& Target)`, `void ResetToSpawn()`.
- `AAetheriaSentryAIController : AAIController`: perception by sight trace in `Tick` (no AI Perception asset).
- `AAetheriaMissionDirector : AActor` (one per surface level): `FName MissionID;` `E_MissionBeat GetBeat() const`, `void AdvanceTo(E_MissionBeat)`, `void LockRoute(E_SurfaceRoute)`, `E_SurfaceRoute GetRoute() const`, `void SetCheckpoint(AActor* Point)`, `void OnCaptainDowned()` (respawn at checkpoint), `void RecordScan(const UAetheriaScanTargetComponent*)`, `void CompleteMission()` (writes results, travels back), `const TArray<FName>& GetMissionLog() const`, `void PlayComm(E_Speaker, const FText&)`; `FOnBeatChanged OnBeatChanged`, `FOnComm OnComm`.
- `UAetheriaSurfaceHUD : UAetheriaWidgetBase`-style widget (same base the command widgets use): `void SetObjective(const FText&)`, `void SetHealth(float Fraction)`, `void ShowScanPrompt(const FText&)`/`HideScanPrompt()`, `void ShowComm(E_Speaker, const FText&)`, `void ToggleLog(const TArray<FName>&)`, `void SetAiming(bool)`.
- `UAetheriaSurfaceOffer` widget: `void Setup(FName MissionID)`; buttons *Go down* / *Pull back*; calls `AAetheriaCommandController::ResolveSurfaceOffer(bool bGoDown)`.
- Game instance: `UPROPERTY(SaveGame) FName PendingSurfaceMission;` `UPROPERTY(SaveGame) TArray<FName> SurfaceLog;` `TSoftObjectPtr<UDataTable> SurfaceMissionsTable` (`/Game/Aetheria/Data/DT_SurfaceMissions`); `const FS_SurfaceMission* GetSurfaceMission(FName) const;` `void ApplySurfaceResult(FName Mission, E_SurfaceRoute Route, const TArray<FName>& Log);` `void AddSurfaceLog(FName RecordID)` (no duplicates); `bool ShouldOfferSurface(FName Mission) const` (false once declined or completed); `void MarkSurfaceDeclined(FName Mission)` (sets flag `SurfaceDeclined_<Mission>`).
- Command controller: `void ShowSurfaceOffer(FName Mission);` `UFUNCTION() void ResolveSurfaceOffer(bool bGoDown);` `void ReturnFromSurface();` new `NextScreen` values `SurfaceOffer` and `PostSurface`.

- [ ] **Step 1:** Write every header above plus stub bodies (counts return 0, bools false, functions no-op) and `Tests/AetheriaSurfaceTest.cpp` with the tests named in Tasks 2–5 (bodies as those tasks specify), so they compile and fail.
- [ ] **Step 2:** Restart: confirm no dirty packages and no PIE, quit the editor, run `Build.bat AetheriaEditor Win64 Development "-Project=D:\UE_5.8\Aetheria 5.9\Aetheria.uproject" -WaitMutex -NoHotReload`. Expected: `Result: Succeeded`. Relaunch the editor, wait for port 8010.
- [ ] **Step 3:** `DiscoverTests`, then `RunTestsByFilter StartsWith:Aetheria.` Expected: all `Aetheria.Surface.*` FAIL, the 10 existing tests PASS.
- [ ] **Step 4:** Commit "Planet missions scaffolding: headers, stubs, failing tests".

### Task 2: Health, bolts, scanning and the Captain

**Files:** Modify `AetheriaHealthComponent.cpp`, `AetheriaSurfaceBolt.cpp`, `AetheriaScanTargetComponent.cpp`, `AetheriaCaptainCharacter.cpp`, `AetheriaGameInstance.cpp` (`AddSurfaceLog`). Test: `AetheriaSurfaceTest.cpp`.

**Interfaces:** Consumes Task 1 declarations. Produces working health/bolts/scan/Captain for Tasks 3–4.

- [ ] **Step 1: Tests** (bodies already in the test file from Task 1):
  - `Aetheria.Surface.Health.DamageAndRegen`: `MaxHealth=100`; `ApplyDamage(30)` → `GetHealth()==70`; ticking 3.9 s → still 70; ticking to 4.0 s + 1 s → 95; `ApplyDamage(200)` → `IsDown()`, `OnDowned` fired once; `ApplyDamage(10)` while down → no second `OnDowned`; `Restore()` → 100, not down. With `bRegenerates=false`, no regen after 10 s.
  - `Aetheria.Surface.Scan.NoDuplicates`: two targets `A`, `B`; Captain in range of `A` only → `FindScanTarget()==A`; `TryScanOrInteract()` → true, `A.IsScanned()`, director log `== {A}`; again → false, log unchanged; GI `AddSurfaceLog(A)` twice → `SurfaceLog.Num()==1`.
  - `Aetheria.Surface.Bolt.IgnoresShooter`: a bolt launched by actor X through X's health component then Y's → X undamaged, Y damaged by `Damage`.
- [ ] **Step 2:** Live Coding compile; run `StartsWith:Aetheria.Surface.` Expected: the three tests above FAIL against stubs (they compile in Task 1).
- [ ] **Step 3:** Implement. Captain: Enhanced Input-free core (controller calls `SetSprinting/SetAiming/Fire/TryScanOrInteract`); `Fire` spawns `AAetheriaSurfaceBolt` from the muzzle socket (or camera forward when no socket) toward the camera's aim point, damage 20, speed 3000, fire interval 0.35 s; aiming lerps boom to `AimBoomLength` and slows walk to 250. Scan targets in range sorted by distance; scanning calls the level's director `RecordScan`.
- [ ] **Step 4:** Live Coding; run the tests. Expected: PASS; all `Aetheria.*` others still PASS.
- [ ] **Step 5:** Commit "Planet missions: health, bolts, scanning, the Captain".

### Task 3: The mission director

**Files:** Modify `AetheriaMissionDirector.cpp`, `AetheriaGameInstance.cpp` (`ApplySurfaceResult`). Test: `AetheriaSurfaceTest.cpp`.

**Interfaces:** Consumes Task 2. Produces the director API (Task 1) for the level (Task 7) and hand-off (Task 5).

- [ ] **Step 1: Tests:**
  - `Aetheria.Surface.Director.Beats`: starts at `Landing`; `AdvanceTo(Descent)`, `(Fork)`; `AdvanceTo(Landing)` from `Fork` → ignored (beats only move forward); `OnBeatChanged` fired once per real change.
  - `Aetheria.Surface.Director.RouteLock`: `LockRoute(Quiet)` → `GetRoute()==Quiet`; `LockRoute(Fought)` afterwards → still `Quiet`.
  - `Aetheria.Surface.Director.CheckpointAfterLock`: set checkpoint P1 (landing), `LockRoute(Fought)`, set checkpoint P2 (fork, fought side), Captain downed → Captain at P2, health full, route still `Fought`, a dead sentry stays dead, a damaged live sentry back at spawn with full health.
  - `Aetheria.Surface.Director.Complete`: route `Quiet`, log `{R1,R2}` → `CompleteMission()` → GI: flags `VaultDescended`, `VaultRouteQuiet` set, `VaultRouteFought` not set, `SurfaceLog` contains R1,R2, `PendingSurfaceMission==VaultOfRecords`, `NextScreen==PostSurface`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement. Objectives text per beat comes from the mission level (director properties `TMap<E_MissionBeat, FText> Objectives`); optional records show as "Optional" in the log; `CompleteMission` calls `GI->ApplySurfaceResult` then `OpenLevelBySoftObjectPtr(L_Command)` (skipped when the world is a test world: no level travel in tests, check `World->WorldType`).
- [ ] **Step 4:** Run; expected PASS, others PASS.
- [ ] **Step 5:** Commit "Planet missions: mission director (beats, route lock, checkpoints, results)".

### Task 4: Archive sentries

**Files:** Modify `AetheriaArchiveSentry.cpp`, `AetheriaSentryAIController.cpp`. Test: `AetheriaSurfaceTest.cpp`.

**Interfaces:** Consumes Tasks 2–3 (bolts, health, `ResetToSpawn` used by checkpoint respawn).

- [ ] **Step 1: Tests:**
  - `Aetheria.Surface.Sentry.Telegraph`: `BeginTelegraph()` → `IsTelegraphing()`; no bolt exists before `TelegraphTime` (0.6 s) has passed; after it, exactly one bolt; next telegraph not before `FireInterval` (2.2 s).
  - `Aetheria.Surface.Sentry.DiesAndStays`: 60 damage → down, no further fire, collision off; `ResetToSpawn()` on a dead sentry → stays dead.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement. AI: hold or patrol (`bPatrol`, points in order); sight = distance ≤ `SightRange` and a clear visibility trace to the Captain's head; on sight, move to the nearest free cover point within 800 uu, then telegraph/fire cycles; lose sight 4 s → return to patrol. Core glow material parameter `Telegraph` 0→1 during the telegraph (visible warning).
- [ ] **Step 4:** Run; expected PASS, others PASS.
- [ ] **Step 5:** Commit "Planet missions: Archive sentries".

### Task 5: Campaign hand-off: the offer, travel, return, saving

**Files:** Modify `AetheriaCommandController.cpp`, `AetheriaGameInstance.cpp`, `AetheriaSurfaceOffer.cpp`, `AetheriaGameInstanceSave.cpp` (bump campaign save version to 3; v2 saves load with empty surface fields), `BuildData/Narrative/DT_NodeEvents_ActVII.json` (`VaultOfRecords.SurfaceMission = "VaultOfRecords"`), `BuildData/Narrative/DT_Sequences_ActVII.json` (`VaultOfRecords_Landing`, `VaultOfRecords_Debrief_Fought`, `VaultOfRecords_Debrief_Quiet`), new `BuildData/Narrative/DT_SurfaceMissions.json`, `Plugins/AetheriaTools/Content/Python/aetheria_tools/narrative_toolset.py` (load `DT_SurfaceMissions`; `validate_narrative` checks every `SurfaceMission` names a row and every row's sequences exist). Test: `AetheriaSurfaceTest.cpp`.

**Interfaces:** Consumes Task 3's `ApplySurfaceResult`/`NextScreen==PostSurface`. Produces the flow Task 8 plays through.

- [ ] **Step 1: Tests** (GI-level; the controller flow is checked in PIE in Task 8):
  - `Aetheria.Surface.Handoff.Offer`: at `VaultOfRecords` after arrival with no surface flags, `GI->ShouldOfferSurface(TEXT("VaultOfRecords"))` → true; after `Pull back` (`MarkSurfaceDeclined`) or after a result → false.
  - `Aetheria.Surface.Handoff.PullBack`: decline → no `VaultDescended`/route flags; `ShouldOfferSurface` false.
  - `Aetheria.Surface.Handoff.QuitMidMission`: `NextScreen=SurfaceOffer` saved, `PendingSurfaceMission` set, no result → load → `NextScreen==SurfaceOffer`, `VaultDescended` not set.
  - `Aetheria.Surface.Handoff.SaveRoundTrip`: `SurfaceLog {R1,R2}`, flags set → save bytes → load → equal, no duplicates; a v2 save loads with empty `SurfaceLog`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement. `ContinueNode`: before councils, if the node event has `SurfaceMission` and `ShouldOfferSurface` → `ShowSurfaceOffer`: sets `NextScreen=SurfaceOffer`, autosaves, plays the mission's `LandingSequence`, then shows `WBP_SurfaceOffer`. `ResolveSurfaceOffer(true)` → `PendingSurfaceMission` set, open the mission level; `(false)` → mark declined, `ContinueNode()` (runs `Records` as today). `BeginPlay` with `NextScreen==SurfaceOffer` → re-show the offer; with `PostSurface` → play the debrief for the route, clear `PendingSurfaceMission`, `NextScreen=StarMap`, `ContinueNode()`. Narrative rows: Vex and Lyra, formal register, landing pitch as in the spec (core readable from orbit; lattice records need a landing party).
- [ ] **Step 4:** `load_narrative_tables`; `validate_narrative` → `[]`; run tests → PASS, others PASS.
- [ ] **Step 5:** Commit "Planet missions: campaign hand-off, offer, saving".

### Task 6: Input, HUD and Blueprint children

**Files:** Modify `AetheriaSurfaceController.cpp`, `AetheriaSurfaceHUD.cpp`. Assets (editor Python): `/Game/Aetheria/Input/IA_Move, IA_Look, IA_Jump, IA_Sprint, IA_Scan, IA_Fire, IA_Aim, IA_Log, IA_Pause`, `IMC_Surface`; `/Game/Aetheria/Surface/BP_CaptainCharacter, BP_SurfaceController, BP_SurfaceGameMode, BP_ArchiveSentry, BP_MissionDirector, BP_SurfaceBolt`; `/Game/Aetheria/UI/WBP_SurfaceHUD, WBP_SurfaceOffer`; `/Game/Aetheria/Data/DT_SurfaceMissions` (from Task 5's JSON).

- [ ] **Step 1:** Captain stand-in: `SKM_Manny` with an `MI_Captain_Coat` (dark naval blue body, white trim) and the Mannequins pistol anim set through the existing Manny anim blueprint (or a copy, `ABP_Captain`, with the pistol idle/aim/fire); search Fab (free) for a coat-and-collar character; if one fits and is on the Manny skeleton, use it.
- [ ] **Step 2:** Sentry: retarget `SK_SciFiSoldier02` (UE4 skeleton) to Manny with an IK Retargeter, `MI_Sentry_Glass` (ash/glass body, red-violet emissive core with a `Telegraph` parameter), or a free Fab construct if a better one fits.
- [ ] **Step 3:** HUD per spec (thin cyan health arc, objective line, scan prompt, crosshair when aiming, comm subtitle with speaker name, log on Tab); Esc opens the existing settings menu.
- [ ] **Step 4:** PIE on an empty test level with `BP_SurfaceGameMode`: move, sprint, jump, aim, fire at a sentry, scan a target; screenshot. Run all tests → PASS.
- [ ] **Step 5:** Commit "Planet missions: input, HUD, Blueprint children, Captain and sentry looks".

### Task 7: The Vault of Records level

**Files:** Create `/Game/Aetheria/Maps/L_Surface_VaultOfRecords`; `Config/DefaultGame.ini` (MapsToCook); materials under `/Game/Aetheria/Materials/Surface`.

- [ ] **Step 1: Layout (beats from the spec):** landing ledge + shuttle at the shaft top (checkpoint 1); spiral descent with 3–4 records; **2–3 optional side areas** (a jump route, a lattice crawl, a door opened by a scanned code) each with an extra record or a small encounter; the fork (checkpoint 2) with a route-lock door a few metres into each branch; fight gallery (3–4 sentries, pillar/lattice cover) / quiet maintenance lattice (2 extra records, 1 patrolling sentry); the core (checkpoint 3, interact to retrieve); extraction (2 sentries on the fought route; on the quiet route only if the patrol was not avoided). Navmesh over all walkable areas. Main path 10–15 min, with side areas 20–30.
- [ ] **Step 2: Look:** ash `#2A2624`/`#4E4640`/`#8C8078`, glass `#9CC4D0`, cold white shaft light; `scifi_kitbash` structure re-materialed, Fab rock/cliff/glass (free), Lumen, volumetric fog in the shaft, the battle map's cinematic post-process.
- [ ] **Step 3:** Director properties (objectives per beat, checkpoints, sentries per route), scan targets with record IDs/titles/comm lines (formal register; Vex/Lyra), `DT_SurfaceMissions.VaultOfRecords.Level` points here; add to MapsToCook.
- [ ] **Step 4:** PIE the level directly: walk the main path and both routes, die once at each checkpoint; screenshots of the shaft, the fork, the core. All tests PASS.
- [ ] **Step 5:** Commit "Planet missions: the Vault of Records level".

### Task 8: Full play-through, checks, review, PR

- [ ] **Step 1:** PIE from `L_Command` in Act VII at the Pyre Gate: leap to the Vault → arrival → landing pitch → *Go down* → mission (fought route) → return → debrief → `Records` council as before. Again with *Pull back*, and with the quiet route. Quit mid-mission, Continue → the offer.
- [ ] **Step 2:** After returning: cursor visible, dialogue/council takes input, view on the director's shots (Review Focus 3).
- [ ] **Step 3:** All `Aetheria.*` tests PASS; `validate_narrative`, `validate_star_chart`, `validate_fleet` → `[]`.
- [ ] **Step 4:** Fresh reviewer on the most capable model with the Review Focus list; fix Critical/Important findings test-first; ledger the rest.
- [ ] **Step 5:** Push, PR into `act-viii-iron-tithe`, merge (standing permission for Claude's own PRs once verified).
