# Crew Bonds and Side Quests Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The first half of the side-quests/companions design: a crew roster on the bridge with private talks and
player-initiated romance with canon crew, and two optional side-quest landings marked on the hologram chart.

**Architecture:** Relationships reuse what the game already has: `CrewLoyalty` and the world bible's bands
(`LoyaltyBand`) for the level, story flags for talk and romance state, and the council screen for private talks (a
talk is a `DT_Councils` row whose options move loyalty and set flags). A new `DT_CrewTalks` table says which talk is
available to which officer at which loyalty; `DT_CrewProfiles` holds each officer's profile and whether they are open
to romance. Side quests are `DT_SurfaceMissions` rows marked `bSideQuest`, attached to a star through the node
event's `SurfaceMission`, flown on the ground-mission kit; the hologram chart marks stars with a landing available.

**Tech Stack:** UE 5.9 C++ (`Source/Aetheria`), JSON narrative tables (`BuildData/Narrative`) loaded by the
AetheriaTools Python plugin, editor Python for level building, Unreal automation tests, unreal-mcp.

**Spec:** `Docs/superpowers/specs/2026-12-20-side-quests-companions-design.md` (pieces 1 and 3, and romance for canon
crew). Pieces 2 and 4 (rescues, survivors, companions, the squadmate) are the second plan.

## Global Constraints

- Crew advise; the player decides. No choice is auto-resolved; romance is opened only by a choice the player picks.
- Romance: adults only; opt-in and reversible; ending it is always available and costs no loyalty or gameplay;
  nothing explicit is written or shown; romance never decides story outcomes.
- Canon is fixed. Canon crew romance arcs are **[NEW]** and flagged for the user's canon review (rows carry
  `"Canon": "NEW"` notes in the JSON and the PR lists them).
- Relationship levels shown are the world bible's bands (Estranged, Strained, Steady, Trusting, Devoted), never the
  number. (The design's Wary/Steady/Trusted/Loyal names would contradict canon §6.)
- Side quests never block the main story, are never required, and are offered once (decline is remembered).
- Formal naval-briefing register for all lines.
- Narrative edits go in `BuildData/Narrative/*.json`, then `load_narrative_tables`; `validate_narrative` returns [].
- One editor restart at most (Task 1), done by Claude (save, quit, Build.bat, relaunch); later C++ via Live Coding.
- Fab: free assets may be installed; paid assets need the user's yes with the price.

## Review Focus

1. Ending a romance → the "end it" talk is always reachable while it is active, regardless of loyalty, and costs no
   loyalty. Test: `Aetheria.Bonds.EndIsAlwaysAvailable` (Task 3).
2. An officer whose loyalty drops below a talk's band after the romance opened → the active romance stays (no
   automatic ending), but new romance-opening talks are not offered. Test: `Aetheria.Bonds.DropKeepsRomance` (Task 3).
3. A talk opened from the star map → after its outcome lines the player is back on the star map with the map's
   input, not stuck on an empty screen; the talk is not offered again. Test: PIE in Task 6.
4. A side quest declined, or done, at a star → the chart marker disappears and the offer never returns; a story
   landing at the same node (none today) would still take precedence. Test: `Aetheria.SideQuest.MarkerFollowsOffer`
   (Task 4).
5. A side-quest level has no fork → the core can be taken without a route, and the debrief plays the "fought" or
   "quiet" line by whether any sentry saw the Captain. Test: `Aetheria.SideQuest.NoForkCore` (Task 4).

---

### Task 1: Scaffolding: headers, stubs, failing tests (the one restart)

**Files:**
- Modify: `Source/Aetheria/AetheriaTypes.h` (new rows), `AetheriaSurfaceTypes.h` (`bSideQuest`),
  `AetheriaGameInstance.h` (tables, queries), `AetheriaMissionDirector.h` (`bHasFork`),
  `AetheriaStarChartHolo.h` (markers), `AetheriaCommandWidgets.h` (Crew button, landing line),
  `AetheriaCommandController.h` (`ShowCrewRoster`, `OpenCrewTalk`)
- Create: `Source/Aetheria/AetheriaCrewRoster.h/.cpp`, `Source/Aetheria/Tests/AetheriaBondsTest.cpp`

**Interfaces (produced):**
- `USTRUCT FS_CrewProfile : FTableRowBase` (row name = officer, e.g. `TalaVane`): `E_Speaker Officer; FText Role;
  FText Profile; bool bRomanceable; FText RomanceNote;`
- `USTRUCT FS_CrewTalk : FTableRowBase` (row name = talk id): `E_Speaker Officer; FName Council; int32 MinLoyalty =
  -1000; TArray<FName> RequiredFlags; TArray<FName> ForbiddenFlags; bool bAlwaysAvailable = false;`
  (`bAlwaysAvailable` ignores `MinLoyalty`: the romance-ending talk.)
- `FS_SurfaceMission`: `bool bSideQuest = false;`
- `UAetheriaGameInstance`: `TSoftObjectPtr<UDataTable> CrewProfilesTable, CrewTalksTable;`
  `UFUNCTION(BlueprintPure) TArray<FName> AvailableCrewTalks(E_Speaker Officer) const;` (talks whose council is not
  yet held, flags met, loyalty ≥ MinLoyalty or bAlwaysAvailable; in table order)
  `UFUNCTION(BlueprintPure) FName RomanceState(E_Speaker Officer) const;` (`None`/`Active`/`Ended`, from flags
  `Romance_<Officer>_Active` / `_Ended`)
  `UFUNCTION(BlueprintPure) FName LandingAvailable(FName Node) const;` (the node event's `SurfaceMission` if
  `ShouldOfferSurface`, else None; uses the current act's node events)
- `AAetheriaMissionDirector`: `UPROPERTY(EditAnywhere) bool bHasFork = true;`
- `UAetheriaCrewRoster : UAetheriaCommandWidget` (builds its own layout): `Setup()`, one row per profile:
  name, role, band, romance state, "Speak with" button per available talk; `OnTalkChosen(FName Talk)`, `Back`.
- `AAetheriaCommandController`: `UFUNCTION(BlueprintCallable) void ShowCrewRoster(); void OpenCrewTalk(FName Talk);`
- `AAetheriaStarChartHolo`: one marker mesh per node; `RefreshMarkers()`.

- [ ] **Step 1:** Write the headers above with empty bodies (`return {}`, no-op).
- [ ] **Step 2:** Write `AetheriaBondsTest.cpp` with the Task 3 and 4 tests (they must compile against the stubs).
- [ ] **Step 3:** Restart: check no dirty packages and no PIE; `quit_editor`; `Build.bat AetheriaEditor`; relaunch; wait for port 8010; `DiscoverTests`.
- [ ] **Step 4:** Run `StartsWith:Aetheria.Bonds` and `StartsWith:Aetheria.SideQuest`. Expected: FAIL (stubs).
- [ ] **Step 5:** Commit "Crew bonds and side quests: scaffolding".

### Task 2: Narrative data

**Files:** `BuildData/Narrative/DT_CrewProfiles.json`, `DT_CrewTalks.json`, `DT_Councils_Bonds.json` (talk
councils) and one `DT_Council_<Talk>.json` per talk, `DT_SurfaceMissions.json` (+2 rows), `DT_Sequences_ActVII.json`
(+ landing/debrief lines), `DT_NodeEvents_ActVII.json` (`SurfaceMission` on `AshfallVerge`, `GlassSea`);
`Plugins/AetheriaTools/Content/Python/aetheria_tools/narrative_core.py` (+ tables, validation) and its unittest.

- [ ] **Step 1:** Unittests (offline): every talk's `Council` exists and has ≥ 2 options; every romance-opening
  option (sets `Romance_<X>_Active`) belongs to a profile with `bRomanceable`; every officer with `bRomanceable` has an
  `bAlwaysAvailable` talk requiring `Romance_<X>_Active` whose options set `Romance_<X>_Ended` and clear `_Active`
  with no negative loyalty; side-quest rows have `bSideQuest` and their sequences exist. Run; Expected: FAIL.
- [ ] **Step 2:** Tables and validation in `narrative_core.py`; content:
  - Profiles for Tala, Jax, Thorne, Nix, Lyra, Cormaker (Vex has no loyalty: listed, no talks). Open to romance
    **[NEW, canon review]**: Tala Vane and Jax Mercer. Not open, stated in profile: Thorne (keeps a physician's
    distance from the people in their care), Nix (Nix's attachments are to systems and to Squadron III), Lyra (her
    bond with the Captain is kinship to the one who charts with her), Cormaker (the Corsairs are Cormaker's family).
  - Talks: one per officer at Steady (≥ 20) on their arc's ground (bible §6); one per officer at Trusting (≥ 60);
    for Tala and Jax the Trusting talk carries a romance-opening option among its others (never the only option),
    then a private-scene talk at `Romance_<X>_Active`, and the always-available end talk. 14 talks in all.
  - Side quests: `AshfallConvoy` "Salvage Rights: the convoy" (canon §7.2 site: walk the dead Severant convoy
    before the Salvage council; records of the evacuation; wardens) and `GlassSeaYard` "The Drowned Yard" **[NEW]**
    (the Answerer yard the Choir vitrified, bible §3.3 history), both `bSideQuest`.
- [ ] **Step 3:** Run unittests: PASS. In editor: `load_narrative_tables`, `validate_narrative` → [].
- [ ] **Step 4:** Commit "Crew bonds and side quests: narrative data".

### Task 3: Crew roster, talks, romance

**Interfaces consumed:** Task 1 signatures; Task 2 tables.

- [ ] **Step 1:** Tests (written in Task 1): `Aetheria.Bonds.TalkNeedsBand` (Steady talk offered at 20, not at 19;
  held once), `Aetheria.Bonds.RomanceIsChosen` (no romance flag without picking the option; profile not romanceable
  → no opening option offered), `Aetheria.Bonds.EndIsAlwaysAvailable` (active at loyalty −50 → end talk offered;
  ending changes no loyalty), `Aetheria.Bonds.DropKeepsRomance`. Expected: FAIL before.
- [ ] **Step 2:** Implement `AvailableCrewTalks`, `RomanceState`; the roster widget (band names, never numbers;
  romance shown as "Bond: private" when active); `ShowCrewRoster` from a "Crew" button on the star map;
  `OpenCrewTalk` → `ShowDataCouncil(Talk.Council)`; after the outcome the node flow returns to the star map.
- [ ] **Step 3:** Live Coding; `StartsWith:Aetheria.` all PASS. Commit "Crew bonds: roster, talks, romance".

### Task 4: Side quests on the chart

- [ ] **Step 1:** Tests: `Aetheria.SideQuest.MarkerFollowsOffer` (marker for AshfallVerge until done/declined),
  `Aetheria.SideQuest.NoForkCore` (`bHasFork=false`: core taken with Route None; debrief Quiet unless a sentry saw
  the Captain). Expected: FAIL before.
- [ ] **Step 2:** `LandingAvailable`; hologram markers (small cyan-white chevron above the star, hidden when none;
  refreshed on `BuildChart` and after leaps); star-map side panel line "Landing available: <Title>"; director
  `bHasFork`: the core gate applies only when true; with no fork the route is set at the core from the sentries'
  `bHasSeenCaptain`.
- [ ] **Step 3:** Live Coding; tests PASS. Commit "Side quests: chart markers and the no-fork kit".

### Task 5: The two side-quest levels

**Files:** `Plugins/AetheriaTools/Content/Python/aetheria_tools/build_side_levels.py`; maps
`/Game/Aetheria/Maps/L_Surface_AshfallConvoy`, `L_Surface_GlassSeaYard`; `Config/DefaultGame.ini` MapsToCook.

- [ ] **Step 1:** Ashfall convoy: ash plain (bible palette `#1C1A18`/`#3A342E`/`#6B625A`), ash fog and storm light,
  three wrecked convoy hulls (SM_KeshRefugeTender, SM_SeverantChoirSkiff, half-buried, tilted), 4–5 records in and
  around them, 3 wardens (Archive sentries) and a patrol, landing pad and extraction shuttle; `bHasFork=false`.
- [ ] **Step 2:** Glass Sea yard: glass plain (`#0A1A22`/`#1F4A5C`/`#6FA8B8`, low roughness), frozen wave ridges,
  a fissure down to the yard's broken spire, 4 records, 3 sentries recoloured as Answerer automata, shuttle.
- [ ] **Step 3:** Rebuild navigation; PIE path check landing → core → shuttle on both; screenshots.
- [ ] **Step 4:** Commit "Side quests: the convoy and the drowned yard".

### Task 6: Play-through, checks, review, PR

- [ ] **Step 1:** PIE from `L_Command`: roster shows bands; a Steady talk plays and returns to the map; Tala's
  Trusting talk with romance opened, the private scene, then ending it; AshfallVerge marker → land → convoy →
  debrief → Salvage council as before; decline Glass Sea → marker gone.
- [ ] **Step 2:** All `Aetheria.*` PASS; `validate_narrative`, `validate_star_chart`, `validate_fleet` → [].
- [ ] **Step 3:** Fresh reviewer on the whole branch with this Review Focus; fix Critical/Important test-first.
- [ ] **Step 4:** Branch `crew-bonds-side-quests` pushed **by name** (`git push -u origin HEAD:refs/heads/<branch>`),
  PR into `act-viii-iron-tithe`, merge (standing permission).
