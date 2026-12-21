# Side quests, rescue missions, relationships and companions: design

Date: 2026-12-20. Status: approved ("both, with romance"). Builds on the ground-mission kit in
`2026-12-20-planet-missions-design.md`; built after that kit and the Vault of Records mission ship.

## Intent

Make the time between story leaps richer and more personal: extra landings that are not on the main story path,
people the Captain can save, and some of those people becoming companions with their own stories, including
romance. This is what turns the slice into a game a player lives in.

## Pieces, in build order

1. **Side quests.** Hand-written optional landings attached to specific stars, each 10–20 minutes on the kit:
   a mystery, a salvage, a stranded crew, a Severant ruin. They appear on the hologram chart as a small marker on
   the star; the player chooses to land or not.
2. **Random rescue missions.** Distress calls rolled when the fleet arrives at a star (a chance per arrival, never
   on a story-critical arrival, at most one open at a time). Each is built from **hand-written templates**
   (setting, threat, who is in trouble, what can go wrong) that the game rolls and places, so every rescue still
   reads as written in the formal naval register and fits canon. A rescue can end with a **survivor** the Captain
   may take aboard or leave (crew advise; the player decides).
3. **Relationships.** Named crew (Vex, Lyra, Jax, Tala, the rest of canon crew) and recruited companions each have a
   relationship track that moves with the player's choices: councils, rescues, dialogue answers, how missions go.
   Shown as named levels, never a raw number: **Wary → Steady → Trusted → Loyal**, plus a separate **romance**
   path for characters who are open to it.
4. **Companions.** A rescued survivor who joins gets a place aboard: a seat on the bridge, a voice in councils
   (advice only), their own dialogue and a **personal mission** unlocked at Trusted. One companion can be brought
   down on a ground mission as a squadmate (follows, takes cover, fights, comments).

## Romance [approved]

- Player-initiated only: the Captain opens it through a dialogue choice; a character never forces it.
- Adults only; every romanceable character is an adult crew member or companion.
- Opt-in and reversible: declining or ending it is always available and never punished in gameplay.
- Some characters are not open to romance with the Captain; that is part of who they are, stated in their profile.
- Tone: the formal naval register holds; romance is conveyed through trust, risk and private scenes, not explicit
  content. Nothing explicit is written or shown.
- Romance never decides story outcomes or canon facts; it changes scenes, lines and a companion's personal mission.

## Rules that hold everywhere

- Crew and companions **advise**; the player decides. No choice is auto-resolved.
- Canon is fixed: named canon characters keep their canon facts; new survivors and companions are **[NEW]** and
  must not contradict the world bible. Canon crew romance arcs are [NEW] additions and are flagged for the user's
  canon review when written.
- Fleet canon counts (214 ships) are unchanged; companions are people, not ships.
- Rescues and side quests never block the main story and are never required to finish an act.

## Approaches considered

1. **Data-driven missions + a relationship component on the game instance (chosen).** Side quests and rescue
   templates are rows (JSON in `BuildData/Narrative`, loaded like the other narrative tables); relationships are a
   map on `UAetheriaGameInstance` (character → level, romance state, flags), saved with the campaign. Fits the
   existing narrative pipeline and save format.
2. **Fully procedural rescues** (generated layouts and text). More variety on paper, but the text would drift from
   the register and canon, and generated layouts look worse than hand-dressed ones; rejected.
3. **Third-party dialogue/relationship plugin.** Adds a dependency and a second dialogue system next to the one the
   game already has; rejected.

## The how, as decided

- New narrative tables: `DT_SideQuests`, `DT_RescueTemplates`, `DT_Characters` (profile, romanceable, personal
  mission), `DT_RelationshipBeats` (which choices move which tracks, by how much, with what line).
- Relationship state on the game instance, saved in the campaign save (save format version bumped).
- Companion squadmate on the ground: a C++ AI companion pawn on the kit's character, following/cover/fire rules
  simpler than the sentries'; one at a time.
- Rescue levels: a small set of reusable surface levels (crash site, outpost, ruin, wreck) dressed per template.

## Left to the builder

The number of side quests and templates in the first pass (at least 2 side quests, 3 rescue templates, 2 recruitable
companions, of whom at least 1 is romanceable); each character's personality and story within canon; tuning of
relationship changes; the chance of a distress call per arrival.
