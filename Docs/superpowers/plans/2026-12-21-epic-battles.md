# Epic Battles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fast, spectacular space battles playable from the command view or from the Crystal Dreadnought's helm, with missiles, point defence, reinforcement waves, cinematic moments, updated effects and four arenas chosen by star.

**Architecture:** All gameplay in the `Aetheria` C++ module on top of `AAetheriaShipBase`, `AAetheriaCombatManager`, `AAetheriaTacticalController` and `AAetheriaCommandPawn`; one new actor (`AAetheriaMissile`). Data gains three optional fields (wave delay, battle arena, star arena). Arenas and effect assets are built by editor Python (asset setup only). Every new header lands in Task 1 so the editor restarts once.

**Tech Stack:** UE 5.9 C++ (Enhanced Input, Niagara, UMG), automation tests, editor Python via unreal-mcp.

**Spec:** `Docs/superpowers/specs/2026-12-21-epic-battles-design.md`

## Global Constraints

- C++ only in `Source/Aetheria`; editor Python only for asset and level setup; the AetheriaTools plugin stays Python-only.
- Canon fixed: names, ship classes, 214 ships; comms lines in the formal naval-briefing register; choices never auto-resolved.
- The battle opens paused in the command view; Q + click while paused queues the beam; Space resumes and fires it (phase-6 check) — unchanged.
- Space (pause) always shows the command view; on resume the player returns to the view they paused from.
- Waves are enemy-side only. A battle is not won while a wave is still due; if the field is cleared early the next wave arrives at once. A wave's hull counts toward `WithdrawAtHullPct` only once arrived. Hold battles still end on their timer.
- At the helm the Dreadnought's main weapon fires only at the crosshair while left mouse is held, at its normal rate; point defence stays automatic; in command view it fires on its own.
- Arena: battle row `Arena` if set, else the star's `Arena`, else `L_Combat_LanternDrift`.
- Cinematic moment ≈ 2.5 s real time, time dilation ≈ 0.35; never while paused; at most one per 10 s; any key skips; setting "Cinematic cameras" On/Off (default On), saved with the other settings.
- Player-ship effects cyan/white; warm fire/orange explosions for enemy ships only.
- Target 60 fps at 1080p with ~30 ships.
- Free Fab assets may be added by the builder; anything paid goes to the user with its price first; every arena must look right with only the installed packs.
- Editor restarts: once, at the end of Task 1, done by the builder (save, quit, Build.bat, relaunch).

## Review Focus

1. Pausing while at the helm, then resuming — expected: command view while paused, back at the helm on resume, beam queued in command view still fires on resume. PIE check in Task 3.
2. Clearing the field before a wave is due — expected: the wave arrives at once, no victory until it is destroyed. Test `Aetheria.Battle.WaveComesEarlyWhenCleared` (Task 4).
3. A missile whose target dies in flight — expected: it retargets the nearest player ship or self-destructs after its lifetime; never hangs. Test `Aetheria.Battle.MissileOutlivesTarget` (Task 4).
4. A capital ship dying during a cinematic, or two dying at once — expected: one cinematic, the second suppressed by the 10 s rule; the dilation is always restored. Test `Aetheria.Battle.CinematicRules` (Task 5).
5. An ambush sprung at a star whose arena level is missing or unset — expected: the Lantern Drift, never a failed level load. Test `Aetheria.Battle.ArenaFallsBack` (Task 6).

---

### Task 1: Scaffolding — every header, the data fields, one restart

**Files:**
- Modify: `Source/Aetheria/AetheriaShipBase.h`, `AetheriaFlagship.h`, `AetheriaTypes.h`, `AetheriaCombatManager.h`, `AetheriaTacticalController.h`, `AetheriaCommandPawn.h`, `AetheriaCombatHUD.h`, `AetheriaGameInstance.h`, `AetheriaSaveGame.h`
- Create: `Source/Aetheria/AetheriaMissile.h/.cpp` (stub bodies), `Source/Aetheria/Tests/AetheriaBattleTest.cpp`

**Interfaces (Produces):**
- `AAetheriaShipBase`:
  - helm: `UPROPERTY bool bHelmControlled=false; float HelmThrottle=0 (0..1); float HelmTurn=0 (-1..1); FVector HelmAim; bool bHelmFiring=false;`
  - `UPROPERTY(BlueprintReadOnly) int32 ShotsFired=0;` `UFUNCTION void FireAtPoint(const FVector& Point);`
  - missiles: `int32 MissileSalvo=0` (0 = none), `float MissileInterval=6`, `float MissileDamage=60`, `TSubclassOf<AAetheriaMissile> MissileClass`
  - point defence: `float PointDefenseRange=0` (0 = none), `float PointDefenseInterval=0.3`
  - `bool bCapitalShip=false` (cinematic on death)
  - effects (all `TObjectPtr<UNiagaraSystem>`, nullable): `EngineTrailFX`, `ShieldHitFX`, `DamageSmokeFX`, `ShockwaveFX`; `TSubclassOf<UCameraShakeBase> ImpactShake`
  - delegate `FOnShipEvent OnCapitalDestroyed` (fired from `Die()` when `bCapitalShip`)
- `AAetheriaMissile : AActor`: `void Launch(AAetheriaShipBase* Shooter, AAetheriaShipBase* Target, float Damage)`, `void Intercept()`, `UPROPERTY float Speed=2400, TurnRate=180 (deg/s), Lifetime=8`; `bool IsHostileTo(const AAetheriaShipBase*) const`
- `FS_BattleGroup`: `float ArriveAfterSeconds = 0.0f;` `FS_Battle`: `TSoftObjectPtr<UWorld> Arena;` `FS_StarNode`: `TSoftObjectPtr<UWorld> Arena;`
- `AAetheriaCombatManager`: `bool HasPendingWaves() const;` `void SpawnDueWaves(float BattleSeconds);` `void ArriveNextWave();` `float BattleSeconds` (BlueprintReadOnly); `FOnBeamOrCapital OnCinematicEvent` (dynamic multicast `(AActor* Focus)`)
- `AAetheriaTacticalController`: input `TakeHelmAction, ThrottleAction (1D), TurnAction (1D), FireAction`; `UFUNCTION void SetHelm(bool bAtHelm); bool IsAtHelm() const; bool CanPlayCinematic(double RealNow) const; void PlayCinematic(AActor* Focus); void EndCinematic();` state `bResumeAtHelm`, `LastCinematicRealTime=-1000`, `bInCinematic`
- `AAetheriaCommandPawn`: `UFUNCTION void SetHelmTarget(AActor* Target);` (null = command view); `UPROPERTY float HelmArmLength=4200, HelmPitch=-18, BlendSeconds=0.5`
- `UAetheriaCombatHUD`: `UFUNCTION void SetHelmMode(bool bHelm); void SetThrottle(float Throttle);` optional bound widgets `HelmPanel`, `Crosshair`, `ThrottleBar`
- `UAetheriaGameInstance`: `UFUNCTION TSoftObjectPtr<UWorld> ResolveArena(FName Battle, FName Node) const;` `UFUNCTION bool CinematicCamerasEnabled() const;` `void SetCinematicCameras(bool bOn);`
- `UAetheriaSettingsSave`: `UPROPERTY bool bCinematicCameras = true;`

- [ ] **Step 1:** Add the members above with stub bodies (return defaults) so the module builds.
- [ ] **Step 2:** Write `AetheriaBattleTest.cpp` with all tests named in Tasks 2–6, each asserting the behaviour below (they compile against the stubs and fail).
- [ ] **Step 3:** Restart: save all, `quit_editor`, `Build.bat AetheriaEditor Win64 Development`, relaunch, `DiscoverTests`.
Expected: build succeeds; the new `Aetheria.Battle.*` tests FAIL; the 45 existing tests pass.
- [ ] **Step 4:** Commit "Epic battles: scaffolding".

### Task 2: Fast pace, missiles, point defence

**Files:** `AetheriaShipBase.cpp`, `AetheriaMissile.cpp`, the ship class constructors (`AetheriaFlagship.cpp`, `AetheriaPhantomSquadron.cpp`, `AetheriaCorsairGunship.cpp`, `AetheriaTitheCruiser.cpp`, `AetheriaTitheShips.cpp`, `AetheriaSeverantShips.cpp`, `AetheriaThresholdShips.cpp`)

**Interfaces:** Consumes Task 1 ship/missile members.

- [ ] **Step 1: Tests (already written, now run):**
  - `Aetheria.Battle.PointDefenceStopsMissile`: flagship (PD range 900) at origin; enemy missile launched at it from (3000,0,0); tick the world 3 s at 1/60 → missile destroyed, `Flagship->Hull == MaxHull` and `Shield == MaxShield`.
  - `Aetheria.Battle.MissileHitsWithoutPD`: same with `PointDefenseRange=0` → shield+hull lost == `MissileDamage`.
  - `Aetheria.Battle.MissileOutlivesTarget`: target destroyed after launch → missile retargets nearest hostile-to-shooter ship if any, else destroys itself within `Lifetime`; never ticks past `Lifetime + 0.1 s`.
- [ ] **Step 2:** Implement: missile homing (turn toward target at `TurnRate`, move at `Speed`), damage via `TakeDamage` on overlap within 120 uu, `Intercept()` plays a small pop and destroys. Ship `FireTick` launches `MissileSalvo` missiles every `MissileInterval` at its attack target (spread ±15°). Point defence: every `PointDefenseInterval`, the nearest hostile missile within range is intercepted with a visible tracer (`AAetheriaLaserBolt`, cyan for player ships).
- [ ] **Step 3: Tuning pass:** every ship class `MoveSpeed ×2.5`, `TurnSpeed ×2`, `FireInterval ×0.5`, `BoltSpeed ×1.6`; missiles on Tithe cruisers, Grafted cruisers, Severant bastions/capitals (`MissileSalvo` 2–4, interval 5–7 s); PD on the Flagship (range 900, 0.25 s) and Phantom squadrons (range 600, 0.4 s); `bCapitalShip` on Flagship, Tithe cruiser, Grafted cruiser, Writ, Last Silence, Bastion, Graft Forge, Yard Sentinel. Hull/damage adjusted so the default Lantern Drift battle lasts 2–4 min in PIE (record the measured time in the commit).
- [ ] **Step 4:** Run `StartsWith:Aetheria.` → the three missile tests and all existing pass; `validate_fleet()` → `[]` (update its expected values in `combat_core.py` if it pins speeds).
- [ ] **Step 5:** Commit "Epic battles: fast pace, missiles, point defence".

### Task 3: The helm

**Files:** `AetheriaTacticalController.cpp`, `AetheriaCommandPawn.cpp`, `AetheriaShipBase.cpp` (helm movement/fire), `AetheriaCombatHUD.cpp`; input assets `IA_TakeHelm` (F), `IA_Throttle` (W +1 / S −1, 1D), `IA_Turn` (D +1 / A −1, 1D), `IA_Fire` (LMB) added to `IMC_Tactical` by editor Python, all Trigger-when-Paused TRUE; `BP_TacticalController` defaults set.

- [ ] **Step 1: Tests:**
  - `Aetheria.Battle.HelmDrivesFlagship`: flagship with `bHelmControlled`, `HelmThrottle=1` and an issued move order behind it → after 1 s it has moved forward (along its facing) ≥ `0.8 × MoveSpeed`; `HelmTurn=1` for 1 s → yaw changed ≈ `TurnSpeed` (±10 %).
  - `Aetheria.Battle.HelmHoldsFire`: hostile in range; helm on, `bHelmFiring=false`, 3 s → `ShotsFired == 0`; `bHelmFiring=true`, `HelmAim` at the hostile → `ShotsFired ≥ 2`; helm off → fires on its own again.
- [ ] **Step 2:** Implement ship helm movement/fire (throttle steps W/S: 0, 0.5, 1 on press; A/D continuous), `SetHelm`, pawn chase view and blend, HUD helm mode (crosshair at `HelmAim` projected, throttle bar; group cards/selection hidden), Q at the helm fires the beam at `HelmAim` when charged (no aim mode), `SetTacPause(true)` stores `bResumeAtHelm` and shows command view; resume restores it.
- [ ] **Step 3:** Run tests → pass. PIE check on L_Combat_LanternDrift: opens paused in command view; F → helm view; WASD + mouse + LMB fight; Space → command view, Q+click queues the beam, Space → back at the helm and the beam fires. Screenshot both views.
- [ ] **Step 4:** Commit "Epic battles: take the helm".

### Task 4: Reinforcement waves

**Files:** `AetheriaCombatManager.cpp`, `BuildData/Narrative/DT_Battles*.json`, `narrative_core.py` (accept `ArriveAfterSeconds`; error if negative or set on an allied group)

- [ ] **Step 1: Tests:**
  - `Aetheria.Battle.WaveComesEarlyWhenCleared`: battle with group A (1 ship, t=0) and group B (2 ships, `ArriveAfterSeconds=60`); destroy A at t=5 → B spawned at once, `bBattleOver == false`; destroy B → victory.
  - `Aetheria.Battle.WaveArrivesOnTime`: same battle, nothing destroyed; `SpawnDueWaves(59)` → B not spawned; `SpawnDueWaves(60)` → spawned, with a VexAI comms line logged.
  - `Aetheria.Battle.WaveHullNotCounted`: `WithdrawAtHullPct=0.5`, A at 40 % hull, B pending → no withdrawal.
- [ ] **Step 2:** Implement: `SpawnBattle` defers groups with `ArriveAfterSeconds > 0`; `BattleTick` advances `BattleSeconds` and calls `SpawnDueWaves`; `OnEnemyLost` with no enemies left calls `ArriveNextWave()` while waves pend, victory only when none pend; waves spawn at the enemy points pushed 1500 uu further out with a warp flash; VexAI line "Warp signatures, Captain. Enemy reinforcements arriving." Objective waves count into `AliveObjectives` on arrival.
- [ ] **Step 3:** Data: give a wave to the battles whose story supports one (builder's call, at least 6 of the 25), noting each in the commit message. Reload narrative tables; `validate_narrative()` → `[]`; offline tests pass.
- [ ] **Step 4:** Run tests → pass. Commit "Epic battles: reinforcement waves".

### Task 5: Cinematic moments

**Files:** `AetheriaTacticalController.cpp`, `AetheriaCombatManager.cpp` (broadcast `OnCinematicEvent` from `DischargeBeam` and `OnCapitalDestroyed`), `AetheriaGameInstance.cpp` (setting), the settings menu in `AetheriaTitle.cpp` and the pause menu if it has settings ("CINEMATIC CAMERAS: ON/OFF")

- [ ] **Step 1: Test `Aetheria.Battle.CinematicRules`:** `CanPlayCinematic(t)` false when paused, false within 10 s of the last, false when the setting is off, true otherwise; after `PlayCinematic` then `EndCinematic`, global time dilation == 1.0; two `PlayCinematic` calls 1 s apart → the second does nothing.
- [ ] **Step 2:** Implement: spawn a `ACameraActor` orbiting the focus at ~2500 uu, `SetViewTargetWithBlend(0.3 s)`, global time dilation 0.35, end after 2.5 s real time (timer on real time) or any key, restore view target (helm or command) and dilation; skipped if the battle ends meanwhile (always restores).
- [ ] **Step 3:** Run test → pass; PIE: beam discharge and a cruiser death each give one cinematic; toggle off in settings → none. Commit "Epic battles: cinematic moments".

### Task 6: Arenas and the arena choice

**Files:** `AetheriaGameInstance.cpp` (`ResolveArena`), `AetheriaCommandController.cpp` (both `OpenLevelBySoftObjectPtr(CombatLevel)` sites use `GI->ResolveArena(PendingBattle, CurrentNode)`), `starchart_core.py` (`Arena`, if set, must name an existing `/Game/Aetheria/Maps/L_Combat_*`), `BuildData/**/DT_StarNodes*.csv` (Arena column), `Plugins/AetheriaTools/Content/Python/aetheria_tools/build_battle_arenas.py` (new), `Config/DefaultGame.ini` (MapsToCook)

- [ ] **Step 1: Tests:** `Aetheria.Battle.ArenaByStar` (battle Arena wins over star; star Arena used when battle has none) and `Aetheria.Battle.ArenaFallsBack` (neither, or a path to a missing level → the Lantern Drift).
- [ ] **Step 2:** `build_battle_arenas.py` builds `L_Combat_AsteroidField`, `L_Combat_PlanetEdge`, `L_Combat_Graveyard` and refreshes `L_Combat_LanternDrift` (volumetric nebula from Nebula_VDB): each with GM_Tactical override, `BP_CombatManager`, the same tagged TargetPoints and PlayerStart as §7, directional light, post-process (exposure, bloom, grade), backdrop. Asteroids: scaled rocks above/below the plane (±1500–6000 uu Z), a few large ones on the plane beyond ±7000 uu. Planet Edge: the Animated_Nebulas planet system, planet radius ≥ 60 000 uu, off one side. Graveyard: project fleet meshes as dark hulks around the field (no collision on the plane's centre).
- [ ] **Step 3:** For each arena: open it, `validate_combat_level()` → `[]`; PIE screenshot. Assign `Arena` on star nodes (every star of Acts VII–X gets the arena that fits its description) and on fixed story battles where the star varies. Reload tables; `validate_star_chart` → `[]`.
- [ ] **Step 4:** Run tests → pass. Commit "Epic battles: four arenas, chosen by star".

### Task 7: Effects pass

**Files:** `AetheriaShipBase.cpp` (spawn/attach FX), `AetheriaWeaponVFX.cpp` if needed, ship Blueprints' FX defaults set by editor Python, `CS_Impact` camera shake asset (Perlin pattern) created by Python

- [ ] **Step 1: Test `Aetheria.Ships.VFX.NullFXSafe`** (exists) extended: a ship with every new FX field null takes damage, drops below 40 % hull and dies without error.
- [ ] **Step 2:** Implement: engine trail attached at spawn; shield-hit flare at the impact point when the shield absorbs; sparks on hull hits; smoke/fire attached once below 40 % hull; death explosion scaled by `VFXScale` (Fire_EXP Niagara for enemies, a cyan-tinted variant for player ships); `ShockwaveFX` and debris for `bCapitalShip`; `PlayWorldCameraShake(ImpactShake)` with radius 6000 (scale ×0.4 in command view).
- [ ] **Step 3:** Assign assets from the installed packs; any free Fab additions installed by the builder and listed in the commit. PIE on each arena with ~30 ships: `stat fps` ≥ 60 at 1080p (record); screenshots in `Docs/screenshots/battle-*.png`.
- [ ] **Step 4:** Commit "Epic battles: effects pass".

### Task 8: Verification, review, PR

- [ ] Full suite `StartsWith:Aetheria.` all pass; `validate_fleet`, `validate_narrative`, `validate_star_chart` → `[]`; `validate_combat_level` on all four arenas → `[]`.
- [ ] Phase-6 check on the Lantern Drift (opens paused; Q + click while paused queues the beam; Space fires it; enemies die; victory report shows), plus the Review Focus item 1 PIE check.
- [ ] Fresh reviewer (most capable model) on the whole branch with this plan's Review Focus; fix Critical/Important test-first.
- [ ] `git push -u origin HEAD:refs/heads/epic-battles`; PR into `act-viii-iron-tithe`; merge.
