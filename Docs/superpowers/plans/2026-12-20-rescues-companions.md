# Rescues and Companions Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Random distress calls between story leaps, survivors the Captain may take aboard or leave, two recruitable companions (one open to romance) with a voice in councils and a personal mission each, and one companion brought down as a squadmate on ground missions.

**Architecture:** Plan 2 of the side quests and companions design. Rescues are ground missions on the existing kit: rescue templates are `FS_SurfaceMission` rows (with a survivor and a take-aboard council), rolled on arrival at a quiet star, offered on the existing offer screen and played on reusable no-fork levels. Companions are new `E_Speaker` values that reuse plan 1 whole: crew profiles, talks, loyalty bands, romance flags, the roster (shown once aboard). Councils already gate counsel by a story flag, so companion advice is data. The squadmate is a small C++ character + AI controller on the Captain's character base.

**Tech Stack:** UE 5.9 C++ (`Source/Aetheria`), narrative JSON in `BuildData/Narrative` loaded by `AetheriaTools` (Python, editor-only), level builders in `aetheria_tools`, automation tests `Aetheria.*`.

**Spec:** `Docs/superpowers/specs/2026-12-20-side-quests-companions-design.md` (plan 1, crew bonds and side quests, already merged).

## Global Constraints

- Crew and companions advise; the player decides. Taking a survivor aboard, answering a distress call and bringing a squadmate are always the player's choice; nothing auto-resolves.
- Rescues and side quests never block the main story and are never required to finish an act; a distress call is never rolled on a story-critical arrival (any star whose node event has an arrival sequence, councils, a surface mission or arrival flags).
- At most one distress call open at a time; it closes when answered, declined, or the fleet leaves the star.
- Romance rules as plan 1: player-initiated, adults only, opt-in and reversible, ending always available and never punished, nothing explicit, never decides story outcomes.
- Canon fixed: 214 ships, named canon characters keep their facts; companions and rescue content are **[NEW]**, flagged for canon review; no warm colour on the fleet or Captain gear (warm only on Kesh's ships and refuge).
- Formal naval-briefing register for every line.
- One Unreal restart, at the end of Task 1, done by Claude (save, `quit_editor`, Build.bat, relaunch). Everything after goes in by Live Coding.
- Push by name (`git push -u origin HEAD:refs/heads/rescues-companions`); PR into `act-viii-iron-tithe`; merge once verified.
- Save format: `CurrentVersion` 3 → 4; version-3 saves load with no open rescue and no companions aboard.

## Review Focus

1. A distress call rolled at a star with a story event (an arrival sequence, councils, a landing or arrival flags) — expected: never rolled there. Test `Aetheria.Rescue.NeverOnStoryStars`.
2. Leaving the star with a distress call still open — expected: the call closes, its marker goes, no second call can stack. Test `Aetheria.Rescue.OneOpenAndClosesOnLeap`.
3. Leaving a survivor behind, then later meeting the same template — expected: a companion left behind is gone for this campaign (never re-rolled), no loyalty penalty for the choice itself. Test `Aetheria.Rescue.LeftBehindStaysGone`.
4. Bringing a squadmate when that companion's romance has ended or loyalty is low — expected: still allowed (the choice is the player's), and the squadmate never blocks a mission: if downed it recovers, it never needs rescuing to finish. Test `Aetheria.Squad.NeverBlocks`.
5. Loading a version-3 save — expected: loads, no rescue open, companions not aboard. Test `Aetheria.Save.V3StillLoads`.

---

### Task 1: Scaffolding and the one restart

**Files:**
- Modify: `Source/Aetheria/AetheriaTypes.h` (append `E_Speaker::WrenHollis`, `E_Speaker::BrotherOstrin` at the end of the enum so saved values keep their numbers)
- Modify: `Source/Aetheria/AetheriaSurfaceTypes.h` (`FS_SurfaceMission`: `bool bRescue=false; E_Speaker Survivor=E_Speaker::Narrator; FName SurvivorCouncil=NAME_None; FName Companion=NAME_None;`)
- Modify: `Source/Aetheria/AetheriaGameInstance.h/.cpp` (stubs), `AetheriaSaveGame.h` (`CurrentVersion = 4`)
- Modify: `Source/Aetheria/AetheriaMissionDirector.h` (`TSubclassOf<AAetheriaCompanionCharacter> SquadmateClass; FName Squadmate;`)
- Modify: `Source/Aetheria/AetheriaSurfaceOffer.h` (`UButton* BringButton` BindWidgetOptional, `UFUNCTION() void HandleBring();`)
- Modify: `Source/Aetheria/AetheriaCommandController.h` (`UFUNCTION(BlueprintCallable) void ShowDistressCall();`)
- Create: `Source/Aetheria/AetheriaCompanionCharacter.h/.cpp`, `AetheriaCompanionAIController.h/.cpp`
- Test: `Source/Aetheria/Tests/AetheriaRescueTest.cpp`

**Interfaces (produced):**
- GI: `UPROPERTY(SaveGame) FName OpenRescue; UPROPERTY(SaveGame) FName OpenRescueNode; UPROPERTY(SaveGame) int32 RescueSeed;`
  `UPROPERTY(EditAnywhere) float RescueChance = 0.35f;`
  `UFUNCTION(BlueprintCallable) FName RollDistressCall(FName Node);` (returns the template or None; sets `OpenRescue`/`OpenRescueNode`)
  `UFUNCTION(BlueprintPure) bool IsStoryStar(FName Node) const;`
  `UFUNCTION(BlueprintCallable) void CloseRescue();`
  `UFUNCTION(BlueprintCallable) void TakeAboard(E_Speaker Survivor);` / `void LeaveBehind(E_Speaker Survivor);` (flags `Companion_<Key>_Aboard` / `Companion_<Key>_Left`)
  `UFUNCTION(BlueprintPure) bool IsAboard(E_Speaker Who) const;` `UFUNCTION(BlueprintPure) TArray<E_Speaker> CompanionsAboard() const;`
  `UPROPERTY(SaveGame) FName Squadmate;` (`OfficerKey` of the companion brought down, None for none)
- `LandingAvailable(Node)` also returns `OpenRescue` when `OpenRescueNode == Node`.
- `AAetheriaCompanionCharacter : ACharacter` with a `UAetheriaHealthComponent`; `E_Speaker Who`; `bool IsDowned() const`.
- `AAetheriaCompanionAIController`: follow the Captain at `FollowDistance=380`, take the nearest director cover point when a sentry is awake within `EngageRange=2200`, fire bolts at it every `FireInterval=0.9`s; downed for `RecoverSeconds=6` then back on its feet.

- [ ] **Step 1:** write the RED tests in `AetheriaRescueTest.cpp`:
  - `Aetheria.Rescue.NeverOnStoryStars`: `RescueChance=1`; `RollDistressCall` on every row of the Act VII node events that has an arrival sequence, councils, a surface mission or arrival flags returns None; on `IsStoryStar==false` stars it returns a template with `bRescue`.
  - `Aetheria.Rescue.OneOpenAndClosesOnLeap`: with one open, a second roll returns None and keeps the first; `CloseRescue` clears it; `LandingAvailable(OpenRescueNode)` follows it.
  - `Aetheria.Rescue.LeftBehindStaysGone`: `LeaveBehind(WrenHollis)` sets `Companion_WrenHollis_Left`; rolls never return a template whose `Companion` is left or aboard; loyalty unchanged.
  - `Aetheria.Rescue.TakeAboard`: `TakeAboard(WrenHollis)` makes `IsAboard` true and `CompanionsAboard()=={WrenHollis}`; the crew roster profile rows for a companion not aboard are not listed (`AvailableCrewTalks` returns none for them).
  - `Aetheria.Squad.NeverBlocks`: a companion's health at 0 makes `IsDowned()`; after `RecoverSeconds` of ticks it is up; `CompleteMission` on a director with a downed squadmate still completes.
  - `Aetheria.Save.V3StillLoads`: a version-3 blob loads; `OpenRescue` None; `CompanionsAboard()` empty.
- [ ] **Step 2:** headers and stubs (return None/false/empty), build through the restart (save all, `quit_editor`, Build.bat, relaunch, `DiscoverTests`).
- [ ] **Step 3:** run `RunTestsByFilter StartsWith:Aetheria.` — Expected: the 6 new tests fail, the 39 others pass.
- [ ] **Step 4:** commit "Rescues and companions: scaffolding".

### Task 2: Narrative data

**Files:** `BuildData/Narrative/DT_SurfaceMissions.json` (3 rescue templates), `DT_CrewProfiles.json`, `DT_CrewTalks.json`, `DT_Councils_Bonds.json`, `DT_Council_Talk_*.json`, new `DT_Councils_Rescue.json` + `DT_Council_Rescue_*.json`, `DT_Sequences_ActVII.json`, counsel lines added to existing councils in `DT_Councils*.json`; `Plugins/AetheriaTools/Content/Python/aetheria_tools/narrative_core.py` and its tests.

**Interfaces (produced):** rescue template rows `RescueCrashSite`, `RescueOutpost`, `RescueDerelict`; personal missions `WrenPersonal`, `OstrinPersonal` (side-quest rows, `bSideQuest`); councils `Rescue_<Template>_Survivor` (options: take aboard → `TakeAboard`-equivalent flags `Companion_<Key>_Aboard`; leave → `Companion_<Key>_Left`; the outpost's survivors are unnamed refugees with no companion: their council chooses where they go, flag only).

- **Companions [NEW, canon review]:**
  - **Wren Hollis**, Kesh refuge pilot thrown clear when her tender's escort broke up; dry, exact, owes the Warden her life. Open to romance (adult). Personal mission: recover her tender's flight recorder from the wreck field (`WrenPersonal`).
  - **Brother Ostrin**, a Severant Choir singer who refused the Silence and was cast out; scholarly, grave. Not open to romance (his vow; stated in his profile). Personal mission: the archive his Choir sealed (`OstrinPersonal`).
- Each companion: profile, Steady + Trusting talks (Wren's Trusting talk can open a bond; End talk always available), counsel lines in 2 existing Act VII councils gated by `Companion_<Key>_Aboard`, personal mission row gated (`RequiredFlags`) by aboard + Trusting band via the node event's surface mission at a chosen star.
- Rescue templates: `RescueCrashSite` → survivor Wren; `RescueDerelict` → survivor Ostrin; `RescueOutpost` → refugees (no companion).
- Validator: rescue rows need `bRescue`, a survivor council that exists, and a companion whose profile exists; every companion has an always-available end talk if romanceable; counsel gated on aboard flags only for companions.
- [ ] Steps: failing validator tests first (offline `python -m unittest aetheria_tools.tests.test_narrative_core`), write data (generator script in the scratchpad, merge by name), validator, `load_narrative_tables` + `validate_narrative` returns [], commit.

### Task 3: Distress calls, survivors and companions aboard

**Files:** `AetheriaGameInstance.cpp`, `AetheriaCommandController.cpp`, `AetheriaCommandWidgets.cpp` (landing line text "DISTRESS CALL: <title>"), `AetheriaStarChartHolo.cpp` (rescue marker in the hostile colour), `AetheriaCrewRoster.cpp` (companions listed only when aboard).

- Roll on arrival in `RunNode` after the story checks, only when `!IsStoryStar(Node)` and no call is open; seeded `FRandomStream(RescueSeed + visit count)`; `RescueSeed` set once at campaign start.
- An answered or declined call closes; a leap closes it (`CloseRescue` before the arrival of the next star).
- On arrival with a call: the distress line plays (Vex), then the offer screen ("ANSWER THE CALL" / "HOLD COURSE"); the offer's Bring button picks the squadmate (cycles None → each companion aboard).
- After a rescue's debrief, the survivor council plays before the node continues; its choice calls the flags above. The crew advise in it; the player decides.
- [ ] Steps: tests from Task 1 go GREEN (`Rescue.*`, `Save.V3StillLoads`); PIE check: arrive at a quiet star with `RescueChance=1`, call offered, decline closes it, leap closes an open one; commit.

### Task 4: The squadmate

**Files:** `AetheriaCompanionCharacter.cpp`, `AetheriaCompanionAIController.cpp`, `AetheriaMissionDirector.cpp` (spawn the squadmate beside the Captain at start and at each respawn), BP child `BP_Companion` (Mannequin, dark naval colours with the companion's own accent: Wren cyan-white, Ostrin pale blue).

- Follows, takes cover, fires; comments on scan and core beats with one line each from its talk data (`<Key>_Squad_*` sequences).
- Never blocks: downed recovers; sentries may target it; the mission completes regardless.
- [ ] Steps: `Squad.NeverBlocks` GREEN; PIE on the convoy level with Wren: she follows, takes cover when the wardens wake, fires, recovers when downed; commit.

### Task 5: Rescue and personal-mission levels

**Files:** `Plugins/AetheriaTools/Content/Python/aetheria_tools/build_rescue_levels.py` (reuses `build_side_levels._Level`), maps `L_Surface_RescueCrashSite`, `L_Surface_RescueOutpost`, `L_Surface_RescueDerelict`, `L_Surface_WrenPersonal`, `L_Surface_OstrinPersonal`; `Config/DefaultGame.ini` MapsToCook.

- Crash site: skiff wreck in an ash field, survivor pinned under the hull (interactable "free the survivor" as the core). Outpost: a ring of prefab walls, refugees in the centre, automata at the breach. Derelict: a grounded hull interior of boxes and glass panels. Personal missions reuse these with different dressing and records.
- [ ] Steps: build, PIE path checks (sentries reach the Captain; core and shuttle reachable), screenshots, commit.

### Task 6: Play-through, review, PR

- [ ] PIE: a quiet-star distress call → answer → crash site → free the survivor (Wren) → debrief → take aboard → Wren on the roster, her counsel line in a council, Steady talk; bring her on the convoy level; Ostrin left behind never returns.
- [ ] All tests, the three validators; fresh reviewer on the most capable model with the Review Focus; fix findings test-first.
- [ ] Push by name, PR into `act-viii-iron-tithe`, merge.
