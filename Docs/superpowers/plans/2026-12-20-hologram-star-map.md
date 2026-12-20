# Hologram Star Map Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the flat star-map chart with a 3D hologram over the bridge holotable, with animated stars, route beams, a camera that follows selection and a leap sequence, without changing any leap rule.

**Architecture:** One new actor, `AAetheriaStarChartHolo`, placed over `Bridge_Holotable` in L_Command, builds the act's chart from `GI->GetStarNodes()` / `GetLeapRoutes()` and owns the chart camera. `UAetheriaStarMap` keeps every decision and calculation, hides its 2D chart, and talks to the hologram (selection in, state out). Materials are assets made once by editor Python; all behaviour is C++.

**Tech Stack:** UE 5.9 C++ (`Source/Aetheria`), UMG built in C++, static-mesh and text-render components, material instances, Niagara (Fab), automation tests, unreal-mcp.

**Spec:** `Docs/superpowers/specs/2026-12-20-hologram-star-map-design.md`

## Global Constraints

- C++ only in `Source/Aetheria`; every new header and UPROPERTY/UFUNCTION lands in Task 1 so the editor restarts once. Later tasks are body-only (Live Coding).
- No change to leap rules, costs, ruptures, encounters, councils, supply orders or which buttons exist; data tables untouched.
- Colours: neutral cyan, hazard amber, hostile red. Mapping: `Encounter == Combat` → red; else `HazardSurcharge > 0` → amber; else cyan.
- No gamepad work. Mouse picks stars; keyboard focus stays on the right panel.
- Free Fab packs only without asking; commit only referenced Fab files.
- Editor Python only for asset setup (materials, placement), never runtime logic.
- `validate_star_chart` stays clean; `Aetheria.*` stays green.

## Review Focus

1. A leap clicked twice, or a star clicked during the leap sequence → exactly one leap; clicks ignored until the sequence ends. (Task 3 test.)
2. An act whose star table has one star, or stars sharing a `MapPos` → chart still builds, no divide-by-zero, nodes don't overlap exactly. (Task 2 test.)
3. Leaving the star map (council, dialogue, combat) → the view returns to the director's shots and the hologram stops taking clicks. (Task 3 PIE step.)
4. A save loaded mid-act (Continue) → the chart shows that act's stars with the saved current star ringed. (Task 5 PIE step.)
5. Hovering off a star or over empty space → no stale highlight, no hover sound spam (one chirp per new star). (Task 3 test.)

---

### Task 1: Scaffolding, failing tests, one restart

**Files:**
- Create: `Source/Aetheria/AetheriaStarChartHolo.h`, `Source/Aetheria/AetheriaStarChartHolo.cpp` (stub bodies)
- Modify: `Source/Aetheria/AetheriaCommandWidgets.h` (star map members below)
- Test: `Source/Aetheria/Tests/AetheriaStarChartTest.cpp`

**Interfaces — Produces:**
- `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHoloStar, FName, NodeID);`
- `UCLASS() class AETHERIA_API AAetheriaStarChartHolo : public AActor`
  - Edit properties: `float ChartRadius = 140.f; float ChartHeight = 95.f; float NodeScale = 0.06f; float LabelSize = 9.f; float IdleSpinDegPerSec = 2.f;` soft pointers `NodeMesh`, `RingMesh`, `BeamMesh` (UStaticMesh), `NeutralMaterial`, `HazardMaterial`, `HostileMaterial`, `RingMaterial`, `BeamMaterial`, `UnchartedBeamMaterial` (UMaterialInterface), `HoverSound`, `SelectSound`, `LeapSound` (USoundBase).
  - Components: `USceneComponent* ChartRoot`, `UCineCameraComponent* ChartCamera`.
  - `UPROPERTY(BlueprintAssignable) FOnHoloStar OnStarClicked, OnStarHovered;`
  - `void Rebuild(); void SetCurrent(FName NodeID); void SetSelected(FName NodeID); void SetProjected(float Projected01, bool bRupture); void PlayLeap(FName Destination, float Duration); void SetInteractive(bool bOn);`
  - `bool IsLeaping() const; int32 GetNodeCount() const; int32 GetBeamCount() const; FName GetSelected() const; FName GetCurrent() const; FVector GetNodeLocation(FName NodeID) const;`
  - `static AAetheriaStarChartHolo* Find(const UObject* WorldContext);`
  - `static FVector2D MapToDisc(const FVector2D& MapPos, const FBox2D& Bounds, float Radius);` (pure; tested)
  - Private: `TMap<FName, TObjectPtr<UStaticMeshComponent>> Nodes; TMap<FName, TObjectPtr<UTextRenderComponent>> Labels; TArray<TObjectPtr<UStaticMeshComponent>> Beams; TObjectPtr<UStaticMeshComponent> CurrentRing, SelectRing; FName Current, Selected, Hovered; float LeapTime = -1.f;`
- `UAetheriaStarMap` additions: `UFUNCTION() void HandleHoloStarClicked(FName NodeID); UFUNCTION() void HandleHoloStarHovered(FName NodeID); TWeakObjectPtr<AAetheriaStarChartHolo> Holo; float OpenTime = 0.f; TMap<FName, float> ShownNumbers;` and `virtual void NativeTick(const FGeometry&, float) override;`

- [ ] **Step 1: Write the failing tests** in `AetheriaStarChartTest.cpp`:

```cpp
// Aetheria.StarChart.Build — editor world, spawn holo, GI with CurrentAct 6 then 7
TestEqual("one node per star", Holo->GetNodeCount(), Nodes->GetRowMap().Num());
TestEqual("one beam per route pair", Holo->GetBeamCount(), DistinctPairs);   // count unordered From|To pairs
TestEqual("current star ringed", Holo->GetCurrent(), GI->CurrentNode);
// MapToDisc: single point -> centre; two equal points -> both centre, no NaN; corners land inside Radius
TestTrue("single star at centre", MapToDisc({5,5}, FBox2D({5,5},{5,5}), 140).IsNearlyZero());
TestTrue("inside disc", MapToDisc({0,0}, FBox2D({0,0},{100,50}), 140).Size() <= 140.01f);

// Aetheria.StarChart.Select
Holo->SetSelected(TEXT("EmberRelay")); TestEqual("selected", Holo->GetSelected(), FName("EmberRelay"));
Holo->PlayLeap(TEXT("EmberRelay"), 1.5f); TestTrue("leaping", Holo->IsLeaping());
int32 Clicks = 0; /* bind OnStarClicked counter */ Holo->SimulateClick(TEXT("LanternDrift")); TestEqual("clicks ignored while leaping", Clicks, 0);
Holo->SetHovered(TEXT("EmberRelay")); Holo->SetHovered(TEXT("EmberRelay")); TestEqual("one hover event per new star", Hovers, 1);
```
  Add to the Produces list: `void SimulateClick(FName NodeID); void SetHovered(FName NodeID);` (the real click/hover handlers call these).

- [ ] **Step 2: Rebuild with the editor closed** (ask the user to close it): `Build.bat AetheriaEditor Win64 Development -Project=... -WaitMutex -NoHotReload`. Expected: `Result: Succeeded`.
- [ ] **Step 3: User reopens; run** `DiscoverTests`, then `RunTestsByFilter StartsWith:Aetheria.StarChart.` Expected: both FAIL (stubs). `StartsWith:Aetheria.` others pass.
- [ ] **Step 4: Commit** "Hologram star map scaffolding: headers, stubs, failing tests".

### Task 2: Hologram materials and chart build

**Files:** Modify `AetheriaStarChartHolo.cpp`; assets `/Game/Aetheria/Materials/Holo/M_Hologram`, `MI_Holo_Cyan`, `MI_Holo_Amber`, `MI_Holo_Red`, `M_HoloBeam`, `MI_HoloBeam_Charted`, `MI_HoloBeam_Uncharted`, `M_HoloRing`, `MI_HoloRing`.

**Interfaces — Consumes:** Task 1 holo API. **Produces:** built chart components; materials with scalar/vector params `Color`, `Intensity`, `Flicker`, `PulseSpeed`, `Fill` (ring fill 0–1).

- [ ] **Step 1: Create the materials by editor Python** (MaterialEditingLibrary): `M_Hologram` unlit, additive, emissive = `Color * Intensity * (fresnel + 0.35) * (0.85 + 0.15 * scanline(worldZ, time))`, with `Flicker` lerping a time noise into opacity. `M_HoloBeam` unlit additive with a panner pulse along U at `PulseSpeed`. `M_HoloRing` unlit additive, radial mask, `Fill` cuts an arc. Colours: cyan (0.25, 0.85, 1.0), amber (1.0, 0.62, 0.15), red (1.0, 0.18, 0.12). Uncharted beam: grey-cyan, `Flicker` 0.6, `Intensity` 0.35.
- [ ] **Step 2: Implement `Rebuild()`**: clear old components; bounds over all `MapPos`; `MapToDisc` (normalise to [-1,1] by the larger extent, centre of bounds → 0; zero extent → centre) × `ChartRadius`; node Z = `ChartHeight` + (hash(NodeID) % 21 − 10); node mesh scaled `NodeScale`, material by the colour rule; a `UTextRenderComponent` label 6 uu above, cyan text, `LabelSize`, faced to the camera each tick; one cylinder beam per distinct unordered route pair, scaled between endpoints, charted material when either direction is in `GI->ChartedRoutes`; `CurrentRing` placed and pulsing on the current node.
- [ ] **Step 3: Live Coding, run** `StartsWith:Aetheria.StarChart.Build`. Expected: PASS for acts 6 and 7.
- [ ] **Step 4: Commit** "Hologram star map: materials and chart build".

### Task 3: Interaction, camera and wiring into the star map

**Files:** Modify `AetheriaStarChartHolo.cpp`, `AetheriaCommandWidgets.cpp`, `AetheriaCommandController.cpp`.

**Interfaces — Consumes:** Tasks 1–2; `UAetheriaStarMap::SelectNode`, `GI->GetLeapCost(To, Cost, Projected, WillOverflow, Found)`.

- [ ] **Step 1: Holo interaction**: node components `OnClicked`/`OnBeginCursorOver`/`OnEndCursorOver` call `SimulateClick` / `SetHovered`; `SimulateClick` ignores input while `IsLeaping()` or `!bInteractive`; `SetHovered` broadcasts and plays `HoverSound` only when the star changes, and clears on end-over. Selected star scales 1.5× and gets `SelectRing`; `SetProjected` sets the ring's `Fill` and swaps it red when `bRupture`. Camera: idle framing 260 uu back and 120 uu up from the chart centre; on selection, ease (1.2 s, ease-out) to a framing 40% of the way toward the selected node; idle spin of `ChartRoot` at `IdleSpinDegPerSec` when nothing is selected.
- [ ] **Step 2: Wire the map**: `ShowStarMap` finds the holo, calls `Rebuild`, `SetCurrent(GI->CurrentNode)`, `SetInteractive(true)`, sets the view target to the holo (blend 0.8 s), and enables click/over events on the controller; leaving the map (any `Show*` other than the star map) calls `SetInteractive(false)` and returns to the director's shot. Widget: hide `MapPanel` (2D chart) when a holo exists, bind `HandleHoloStarClicked` → `SelectNode`, and on `Refresh` push `SetSelected` and `SetProjected(Projected / 100, WillOverflow)`.
- [ ] **Step 3: Run** `StartsWith:Aetheria.StarChart.` Expected: Build and Select PASS.
- [ ] **Step 4: PIE (L_Command, Act VI)**: screenshot the chart; click Ember Relay (via `SimulateClick` through Python if a real click can't be sent) → right panel shows its cost; open a council and back → view returns to the bridge shot then the chart.
- [ ] **Step 5: Commit** "Hologram star map: selection, camera, star map wiring".

### Task 4: Leap sequence and panel polish

**Files:** Modify `AetheriaStarChartHolo.cpp`, `AetheriaCommandWidgets.cpp`.

- [ ] **Step 1: `PlayLeap(Destination, 1.5)`**: play `LeapSound`; over 1.5 s scale every node toward the destination (lerp 0→0.7 of the way), raise all material `Intensity` ×2 then fade, push the camera 60% toward the destination; `IsLeaping()` true until done. `HandleLeap` calls it before the existing flash, and delays the existing flash to 1.2 s; everything else in `HandleLeap` (ExecuteLeap, toast timer, encounter) runs as today.
- [ ] **Step 2: Panel polish** in `NativeTick`: the info panel slides in from +60 px over 0.35 s after `NativeConstruct` (render translation); numeric readouts in `LeapReadout`/`StatusText` tick from their shown value to the new one over 0.4 s (`ShownNumbers`); a 1 px cyan frame line on the panel's left edge.
- [ ] **Step 3: PIE**: select and leap from Arch Wake to Ember Relay; screenshots at 0.5 s and 1.4 s; confirm the encounter/rupture flow matches the old one (same toast, same next screen); click Leap twice quickly → one leap.
- [ ] **Step 4: Commit** "Hologram star map: leap sequence and panel motion".

### Task 5: Fab ambience, placement, acts check

**Files:** `L_Command.umap` (place `StarChartHolo` over `Bridge_Holotable`), referenced Fab files.

- [ ] **Step 1: Fab**: search free listings for a hologram/sci-fi particle pack; install the best fit; add one faint drifting-mote Niagara system as a child of `ChartRoot` (spawn rate low, cyan). Hover/select sounds from `SciFiUISFX` (a tone for hover, a click combo for select); `LeapSound` = existing `S_Beam_Charge`.
- [ ] **Step 2: Place and tune** the holo in L_Command: centred over the holotable top; adjust `ChartRadius`/`ChartHeight` so the farthest star stays within the table rim from the chart camera.
- [ ] **Step 3: PIE** in Act VI and Act VII (playtest `start_act_vii`), and Continue from a save: screenshots of each; the saved current star is ringed.
- [ ] **Step 4: Run** `Aetheria.*`, `validate_star_chart`, `validate_narrative`, `validate_fleet`. Expected: all clean.
- [ ] **Step 5: Commit** L_Command, holo materials, and only the referenced Fab files.

### Task 6: Review and PR

- [ ] **Step 1:** Fresh reviewer on the branch diff with this plan's Review Focus; fix Critical/Important test-first; ledger minors.
- [ ] **Step 2:** Push; PR into `act-viii-iron-tithe` (after #16 merges; otherwise based on `start-menu-saving`); merge only on the user's OK.
