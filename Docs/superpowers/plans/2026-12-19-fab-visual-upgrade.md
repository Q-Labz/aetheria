# Fab Visual Upgrade Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bring the slice's battle, command screen and bridge to a AAA look with Fab environments and VFX, with no gameplay change.

**Architecture:** Fab packs import under their own top folders in /Game. Each map gets a sky/nebula backdrop, Lumen lighting and a tuned PostProcessVolume. Ship VFX plug in through two new optional `UNiagaraSystem*` properties on `AAetheriaShipBase` (C++, visual hook only) and the existing beam actor. All work goes through unreal-mcp against the live 5.9 editor.

**Tech Stack:** UE 5.9, unreal-mcp toolsets (FabToolset, editor/level/material/Niagara toolsets, AetheriaCombatToolset, AutomationTestToolset), C++ module `Source/Aetheria`.

**Spec:** `Docs/superpowers/specs/2026-12-19-fab-visual-upgrade-design.md`

## Global Constraints
- No Fab ship hulls; fleet and Tithe keep their meshes. No gameplay/data/narrative changes.
- Free Fab listings may be installed; a paid one is named with price and waits for the user's yes.
- Fleet palette cool only (WORLD_BIBLE §ship language: pale plating, crystal seams, panel insets `#7F95A3`, never warm); Tithe gunmetal + red warning strips.
- Every area ends with: validate_fleet, validate_combat_level (combat map open), validate_narrative, validate_star_chart(DT_StarNodes, DT_LeapRoutes, "ArchWake") all empty; `StartsWith:Aetheria.` tests pass.
- CLAUDE.md: save all before/after; stop PIE before creating assets; compile each edited Blueprint; Editor Python only for bulk import/folders.
- PostProcessVolume keeps Infinite Extent (unbound) ON — validate_combat_level checks it.
- Each task ends with a before/after screenshot shown to the user.

## Review Focus
- Ship destroyed with no DeathFX set → no crash, no log error (test in Task 3).
- Paused combat (opens paused) → VFX must not tick-spam or vanish when unpaused (PIE check in Task 3).
- Many simultaneous deaths (200-Phantom fleet scale) → frame time stays playable; DeathFX uses pooling (`ENCPoolMethod::AutoRelease`) (Task 3).
- Fab pack shipped for an older engine (≤5.6) → assets load in 5.9 without missing-shader/material errors (log check, Task 2 and 5).
- Packaging: only referenced Fab assets cook; unused packs are not added to MapsToCook or always-cook (Task 7 check of DefaultGame.ini diff).

---

### Task 1: Baseline
**Files:** none changed.
- [ ] Save all. Run the four validators and `RunTestsByFilter("StartsWith:Aetheria.")`. Expected: all empty / 2 passed.
- [ ] Capture baseline screenshots (SceneCapture skill) of L_Combat_LanternDrift and L_Command from the gameplay camera; save to `Saved/Screenshots/visual-upgrade/before_*.png`.

### Task 2: Combat backdrop and lighting
**Files:** Modify `Content/Aetheria/Maps/L_Combat_LanternDrift.umap`; new Fab folder(s) under `/Game/<PackName>`.
- [ ] `SearchFabListings` free space skybox / nebula packs with an unreal-engine install option; pick one matching Lantern Drift (cool cyan/teal, WORLD_BIBLE §3 node entry). Report listing + fabUrl to the user, install.
- [ ] After download finishes, place the sky (sky sphere or HDRI backdrop), set Lumen GI + reflections, one DirectionalLight as key, SkyLight recaptured.
- [ ] Tune the existing PostProcessVolume: bloom, filmic tonemap, slight vignette and chromatic aberration ≤0.2, auto-exposure min=max kept fixed (value chosen by eye). Infinite Extent stays ON.
- [ ] Verify: validate_combat_level empty; Output Log has no missing-material/shader errors from the pack. Screenshot `after_combat_backdrop.png`. Save all. Commit map + pack folder.

### Task 3: Ship hit/death VFX hook (C++) and combat VFX
**Files:** Modify `Source/Aetheria/AetheriaShipBase.h/.cpp`; Test: `Source/Aetheria/Tests/AetheriaShipVFXTest.cpp`; Modify BP_ShipBase / BP_BeamVFX defaults.

**Interfaces:**
- Produces: `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX") TObjectPtr<UNiagaraSystem> HitFX;` and `... DeathFX;` on `AAetheriaShipBase`; spawned with `UNiagaraFunctionLibrary::SpawnSystemAtLocation(..., ENCPoolMethod::AutoRelease)` when damage lands (`HitFX`, at impact/actor location) and just before `OnShipDestroyed` broadcasts (`DeathFX`). Null = no spawn.
- [ ] Write automation test `Aetheria.Ships.VFX.NullFXSafe`: spawn an `AAetheriaShipBase` in a test world with HitFX/DeathFX null, apply lethal damage, assert destroyed broadcast fired once and no error logged.
- [ ] Run it: fails to compile (properties missing).
- [ ] Add the two properties and spawns; add `Niagara` to `Aetheria.Build.cs` dependencies if absent. Rebuild (Live Coding or Build.bat with editor closed).
- [ ] Run the test: PASS. Run `StartsWith:Aetheria.`: all pass.
- [ ] `SearchFabListings` free sci-fi VFX (laser/beam, impact, explosion, shield). Install. Set BP_ShipBase HitFX/DeathFX (cool-blue variants for fleet children, orange-red allowed on Tithe deaths), and upgrade BP_BeamVFX's beam material/system to the Prismatic look. Compile each BP.
- [ ] Verify: validate_fleet empty; PIE on combat map: opens paused, Q+click queues beam, Space fires, hit/death VFX play, victory report shows. Screenshot. Save all. Commit.

### Task 4: Combat set dressing
**Files:** Modify L_Combat_LanternDrift.
- [ ] Replace/augment SM_LanternCluster arena edge with lit dust/ice-crystal Niagara ambience and a distant planet or station silhouette from the Task 2/3 packs (no hulls).
- [ ] Verify validate_combat_level empty (TargetPoints untouched). Screenshot. Save, commit.

### Task 5: Command screen (L_Command)
**Files:** Modify `Content/Aetheria/Maps/L_Command.umap`.
- [ ] Same backdrop treatment as Task 2 behind SM_OmegaArch (Arch Wake palette, WORLD_BIBLE §3.2), drifting SM_ArchDebris_A/B with slow rotation, dust Niagara, Lumen + post-process.
- [ ] Verify: PIE from L_Command reaches the star chart and the UI stays readable over the brighter backdrop (contrast check by eye; darken behind UI if needed). validate_narrative/star_chart empty. Screenshot. Save, commit.

### Task 6: Bridge dressing
**Files:** Bridge actors in the map that hosts the bridge (per `Docs/World/BRIDGE_SPEC.md`); existing `Content/Aetheria/Bridge/*`.
- [ ] Read BRIDGE_SPEC.md. Dress with `/Game/scifi_kitbash` pieces (consoles, pipes, panels) retinted via the existing MI_Bridge* instances so they match the bridge palette; add screen emissives and light strips.
- [ ] Verify: PIE walkthrough of the bridge scene, no missing references; screenshot. Save, commit only referenced kitbash assets (`git add` the specific files, not the whole 1 GB pack).

### Task 7: Final regression and merge
- [ ] Full checks (Global Constraints) + PIE runs of combat and command.
- [ ] Confirm `Config/DefaultGame.ini` MapsToCook unchanged; no always-cook additions.
- [ ] Send the user before/after screenshots. Push `visual-upgrade-fab`, open PR into `act-viii-iron-tithe`, merge after the user's OK.
