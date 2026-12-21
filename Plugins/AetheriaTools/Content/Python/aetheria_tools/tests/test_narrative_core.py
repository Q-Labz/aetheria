"""Engine-independent tests for narrative_core. Run outside Unreal:
    python -m unittest discover -s Plugins/AetheriaTools/Content/Python -p "test_narrative_core.py" -t Plugins/AetheriaTools/Content/Python
"""
import copy
import json
import os
import tempfile
import unittest

from aetheria_tools import narrative_core as core

PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), *[".."] * 6))
SOURCE_DIR = os.path.join(PROJECT_ROOT, "BuildData", "Narrative")


class NarrativeCoreTest(unittest.TestCase):
    def setUp(self):
        self.data = core.load_source(SOURCE_DIR)

    def test_shipped_source_is_valid(self):
        self.assertEqual(core.validate(self.data), [])

    def test_row_counts_match_build_plan(self):
        counts = {t: len(rows) for t, rows in self.data.items()}
        # slice (CLAUDE.md phase 2): 8 sequences of its own, Relay 4, Directive 3
        slice_sequences = [r for r in self.data["DT_Sequences"] if r["Name"] in core.SLICE_SEQUENCES]
        self.assertEqual(len(slice_sequences), 8)
        self.assertEqual(counts["DT_Council_Relay"], 4)
        self.assertEqual(counts["DT_Council_Directive"], 3)
        # Acts VII to X: every council has its option table, every node an event row
        self.assertEqual(counts["DT_Councils"], len(core.DATA_COUNCILS))
        self.assertEqual(counts["DT_NodeEvents_ActVII"], len(core.ACT_VII_NODES))
        self.assertEqual(counts["DT_NodeEvents_ActVIII"], len(core.ACT_VIII_NODES))
        self.assertEqual(counts["DT_NodeEvents_ActIX"], len(core.ACT_IX_NODES))
        self.assertEqual(counts["DT_NodeEvents_ActX"], len(core.ACT_X_NODES))
        for name in core.DATA_COUNCILS:
            self.assertGreater(counts[f"DT_Council_{name}"], 0, name)
        battles = {r["Name"] for r in self.data["DT_Battles"]}
        self.assertTrue(set(core.ACT_VIII_BATTLES + core.ACT_IX_BATTLES + core.ACT_X_BATTLES) <= battles)

    def test_conditions(self):
        for flag in ("State_VanceFate_Tried", "Leaning_Custodian", "Loyalty_TalaVane_Devoted", "Standing_Trusted"):
            self.assertTrue(core.is_condition(flag), flag)
        for flag in ("State_VanceFate", "Leaning_Kind", "Loyalty_Tala_Devoted", "Loyalty_VexAI_Devoted", "Standing_Friendly",
                     "CureDelivered"):
            self.assertFalse(core.is_condition(flag), flag)

    def test_negation_and_conjunction(self):
        data = copy.deepcopy(self.data)
        data["DT_Sequences"][0]["Lines"][0]["RequiredFlag"] = "CureDelivered+Not_InversionUsed"
        self.assertEqual(core.validate(data), [])
        data["DT_Sequences"][0]["Lines"][0]["RequiredFlag"] = "CureDelivered+Not_NeverSetAnywhere"
        self.assertTrue(any("NeverSetAnywhere" in p for p in core.validate(data)))

    def test_malformed_condition_is_reported(self):
        data = copy.deepcopy(self.data)
        data["DT_Sequences"][0]["Lines"][0]["RequiredFlag"] = "Loyalty_Tala_Devoted"
        self.assertTrue(any("Loyalty_Tala_Devoted" in p for p in core.validate(data)))

    def test_clear_flags_must_be_set_somewhere(self):
        data = copy.deepcopy(self.data)
        data["DT_Council_CuttersRest"][0]["ClearFlags"] = ["NeverSetAnywhere"]
        self.assertTrue(any("clears flag 'NeverSetAnywhere'" in p for p in core.validate(data)))

    def test_every_act_x_ending_is_reachable(self):
        endings = {o["SetStates"].get("Ending") for o in self.data["DT_Council_Answer"] + self.data["DT_Council_EnvoyWords"]}
        self.assertEqual(endings - {None}, set(core.ACT_X_ENDINGS))

    def test_act_vii_source_is_valid(self):
        self.assertEqual(core.validate(self.data), [])

    def test_load_source_raises_when_file_missing(self):
        with tempfile.TemporaryDirectory() as empty:
            with self.assertRaises(FileNotFoundError):
                core.load_source(empty)

    def test_load_source_raises_when_not_array(self):
        with tempfile.TemporaryDirectory() as tmp:
            for table in core.TABLES:
                with open(os.path.join(tmp, f"{table}.json"), "w") as f:
                    json.dump({"not": "an array"}, f)
            with self.assertRaises(ValueError):
                core.load_source(tmp)

    def test_validate_reports_unknown_speaker(self):
        data = copy.deepcopy(self.data)
        data["DT_Sequences"][0]["Lines"][0]["Speaker"] = "Stranger"
        self.assertIn("unknown speaker 'Stranger'", "\n".join(core.validate(data)))

    def test_wave_timing_is_checked(self):
        data = copy.deepcopy(self.data)
        group = data["DT_Battles"][0]["Groups"][0]
        group["ArriveAfterSeconds"] = -5
        self.assertIn("ArriveAfterSeconds must not be negative", "\n".join(core.validate(data)))
        group["ArriveAfterSeconds"] = 60
        group["bAllied"] = True
        self.assertIn("allied groups cannot arrive as a wave", "\n".join(core.validate(data)))

    def test_wave_timing_defaults_to_zero(self):
        rows = json.loads(core.to_import_json([{"Name": "B", "Groups": [{"ShipClass": "X", "Count": 1}]}], "DT_Battles"))
        self.assertEqual(rows[0]["Groups"][0]["ArriveAfterSeconds"], 0)

    def test_validate_reports_flag_nothing_sets(self):
        data = copy.deepcopy(self.data)
        data["DT_Sequences"][0]["Lines"][0]["RequiredFlag"] = "NeverSet"
        self.assertIn("requires flag 'NeverSet'", "\n".join(core.validate(data)))

    def test_validate_reports_missing_and_duplicate_rows(self):
        data = copy.deepcopy(self.data)
        data["DT_Council_Directive"] = [r for r in data["DT_Council_Directive"] if r["Name"] != "Arch"]
        data["DT_Council_Relay"].append(copy.deepcopy(data["DT_Council_Relay"][0]))
        problems = "\n".join(core.validate(data))
        self.assertIn("missing required row 'Arch'", problems)
        self.assertIn("duplicate row 'Grant'", problems)

    def test_validate_reports_unknown_override_background(self):
        data = copy.deepcopy(self.data)
        data["DT_Sequences"][0]["Lines"][0]["BackgroundOverride"] = {"Pirate": "Arr."}
        self.assertIn("unknown background 'Pirate'", "\n".join(core.validate(data)))

    def test_validate_reports_unknown_surface_mission(self):
        node = next(r for r in self.data["DT_NodeEvents_ActVII"] if r["Name"] == "VaultOfRecords")
        node["SurfaceMission"] = "NoSuchMission"
        self.assertIn("DT_NodeEvents_ActVII.VaultOfRecords: surface mission 'NoSuchMission' is not in DT_SurfaceMissions.",
                      core.validate(self.data))

    def test_validate_reports_surface_mission_with_unknown_debrief(self):
        self.data["DT_SurfaceMissions"][0]["DebriefQuiet"] = "NoSuchSequence"
        self.assertIn("DT_SurfaceMissions.VaultOfRecords: DebriefQuiet 'NoSuchSequence' is not in DT_Sequences.",
                      core.validate(self.data))

    def test_validate_reports_unknown_aftermath_sequence(self):
        data = copy.deepcopy(self.data)
        battle = next(r for r in data["DT_Battles"] if r["Name"] == "E3_Siege")
        battle["BackgroundAftermath"]["GuildEngineer"] = "VIII_Vault_Missing"
        self.assertIn("aftermath 'VIII_Vault_Missing'", "\n".join(core.validate(data)))

    # ---- crew bonds and side quests ----

    def test_romanceable_profiles_are_tala_and_jax(self):
        open_ = sorted(r["Name"] for r in self.data["DT_CrewProfiles"] if r.get("bRomanceable"))
        self.assertEqual(open_, ["JaxMercer", "TalaVane", "WrenHollis"])
        for r in self.data["DT_CrewProfiles"]:
            self.assertTrue(r.get("RomanceNote"), r["Name"])

    def test_rescues_are_marked_with_a_survivor_council(self):
        rows = {r["Name"]: r for r in self.data["DT_SurfaceMissions"]}
        for name in core.RESCUES:
            self.assertTrue(rows[name].get("bRescue"), name)
            self.assertIn(rows[name]["SurvivorCouncil"], core.RESCUE_COUNCILS)
        self.assertEqual(rows["RescueCrashSite"]["Survivor"], "WrenHollis")
        self.assertEqual(rows["RescueDerelict"]["Survivor"], "BrotherOstrin")
        self.assertEqual(rows["RescueOutpost"].get("Survivor", "Narrator"), "Narrator")
        for name in core.PERSONAL_MISSIONS:
            self.assertTrue(rows[name].get("bSideQuest"), name)

    def test_survivor_council_needs_both_choices(self):
        data = copy.deepcopy(self.data)
        data["DT_Council_Survivors_CrashSite"] = [o for o in data["DT_Council_Survivors_CrashSite"]
                                                  if "Companion_WrenHollis_Left" not in o.get("SetFlags", [])]
        self.assertTrue(any("Companion_WrenHollis_Left" in p for p in core.validate(data)))

    def test_companion_talks_need_them_aboard(self):
        data = copy.deepcopy(self.data)
        next(t for t in data["DT_CrewTalks"] if t["Name"] == "WrenSteady")["RequiredFlags"] = []
        self.assertTrue(any("WrenSteady" in p and "Aboard" in p for p in core.validate(data)))

    def test_ostrin_is_not_open_to_romance(self):
        ostrin = next(r for r in self.data["DT_CrewProfiles"] if r["Name"] == "BrotherOstrin")
        self.assertFalse(ostrin.get("bRomanceable"))
        self.assertIn("vow", ostrin["RomanceNote"])

    def test_talk_with_unknown_council_is_reported(self):
        data = copy.deepcopy(self.data)
        data["DT_CrewTalks"][0]["Council"] = "NoSuchCouncil"
        self.assertTrue(any("NoSuchCouncil" in p for p in core.validate(data)))

    def test_romance_option_needs_a_romanceable_profile(self):
        data = copy.deepcopy(self.data)
        next(r for r in data["DT_CrewProfiles"] if r["Name"] == "TalaVane")["bRomanceable"] = False
        self.assertTrue(any("not open to romance" in p for p in core.validate(data)))

    def test_romanceable_officer_needs_an_always_available_end_talk(self):
        data = copy.deepcopy(self.data)
        data["DT_CrewTalks"] = [r for r in data["DT_CrewTalks"] if r["Name"] != "TalaEnd"]
        self.assertTrue(any("no way to end" in p for p in core.validate(data)))

    def test_ending_a_bond_costs_no_loyalty(self):
        data = copy.deepcopy(self.data)
        end = next(o for o in data["DT_Council_Talk_TalaEnd"] if "Romance_TalaVane_Ended" in o.get("SetFlags", []))
        end["LoyaltyDeltas"] = {"TalaVane": -5}
        self.assertTrue(any("costs loyalty" in p for p in core.validate(data)))

    def test_bond_opening_option_is_never_the_only_option(self):
        data = copy.deepcopy(self.data)
        data["DT_Council_Talk_TalaTrusting"] = [o for o in data["DT_Council_Talk_TalaTrusting"]
                                                if "Romance_TalaVane_Active" in o.get("SetFlags", [])]
        self.assertTrue(any("only option" in p for p in core.validate(data)))

    def test_side_quests_are_marked_and_attached(self):
        rows = {r["Name"]: r for r in self.data["DT_SurfaceMissions"]}
        for name in ("AshfallConvoy", "GlassSeaYard"):
            self.assertTrue(rows[name].get("bSideQuest"), name)
        self.assertFalse(rows["VaultOfRecords"].get("bSideQuest", False))
        nodes = {r["Name"]: r for r in self.data["DT_NodeEvents_ActVII"]}
        self.assertEqual(nodes["AshfallVerge"]["SurfaceMission"], "AshfallConvoy")
        self.assertEqual(nodes["GlassSea"]["SurfaceMission"], "GlassSeaYard")

    def test_vault_scene_by_background(self):
        # ACT_VIII §4.5: the key is in the vault for Synod Envoy and Guild Engineer only
        battle = next(r for r in self.data["DT_Battles"] if r["Name"] == "E3_Infiltration")
        sequences = {r["Name"]: r for r in self.data["DT_Sequences"]}
        for bg in core.BACKGROUNDS:
            scene = sequences[battle["BackgroundAftermath"][bg]]
            self.assertEqual("CoalitionKeyRecovered" in scene.get("SetFlags", []),
                             bg in ("SynodEnvoy", "GuildEngineer"), bg)

    def test_override_only_line_shows_for_its_background_only(self):
        thief = "And bring back what you took from my vault, thief."
        for bg in core.BACKGROUNDS:
            lines = [t for _, t in core.resolve_sequence(self.data, "VIII_TitheMarker_Arrival", bg, [], "Hale")]
            self.assertEqual(thief in lines, bg == "OutcastCorsair", bg)

    def test_both_architect_outcomes_are_reachable_for_every_background(self):
        outcomes = core.architect_outcomes(self.data)
        for background in core.BACKGROUNDS:
            reached = {o["disposition"] for o in outcomes if o["background"] == background}
            self.assertEqual(reached, {"Custodian", "Dominion", "Undetermined"}, background)

    def test_rite_only_offered_to_synod_envoy(self):
        outcomes = core.architect_outcomes(self.data)
        rite_backgrounds = {o["background"] for o in outcomes if o["relay"] == "Rite"}
        self.assertEqual(rite_backgrounds, {"SynodEnvoy"})

    def test_spec_reachability_examples(self):
        by_path = {(o["relay"], o["directive"]): o for o in core.architect_outcomes(self.data)}
        self.assertEqual(by_path[("Grant", "Arch")]["leaning"], -35)
        self.assertEqual(by_path[("Sandbox", "Passage")]["disposition"], "Custodian")
        self.assertEqual(by_path[("Sandbox", "Arch")]["disposition"], "Undetermined")
        self.assertEqual(by_path[("Rite", "Passage")]["leaning"], 45)

    def test_disposition_thresholds(self):
        self.assertEqual(core.disposition(20), "Custodian")
        self.assertEqual(core.disposition(19), "Undetermined")
        self.assertEqual(core.disposition(-19), "Undetermined")
        self.assertEqual(core.disposition(-20), "Dominion")

    def test_resolve_sequence_applies_background_override_and_name(self):
        lines = core.resolve_sequence(self.data, "Briefing", "CoalitionVanguard", set(), "Rhen")
        self.assertIn("You and I held the line", lines[2][1])
        self.assertTrue(lines[1][1].startswith("Captain Rhen."))

    def test_resolve_sequence_filters_by_flag(self):
        without = core.resolve_sequence(self.data, "ArchitectReveal", "GuildEngineer", set(), "X")
        with_all = core.resolve_sequence(
            self.data, "ArchitectReveal", "GuildEngineer",
            {"AnomalousDamping", "BeamAnomaly", "UsedArchConduit"}, "X")
        self.assertEqual(len(without), 3)
        self.assertEqual(len(with_all), 6)

    def test_resolve_sequence_raises_on_unknown_sequence(self):
        with self.assertRaises(KeyError):
            core.resolve_sequence(self.data, "Nope", "SynodEnvoy", set(), "X")

    def test_resolve_sequence_raises_on_unknown_background(self):
        with self.assertRaises(ValueError):
            core.resolve_sequence(self.data, "Briefing", "Pirate", set(), "X")

    def test_starting_state_applies_background_bonus(self):
        guild = core.starting_state("GuildEngineer")
        synod = core.starting_state("SynodEnvoy")
        self.assertEqual(guild["crew_loyalty"]["JaxMercer"], 65)
        self.assertEqual(synod["crew_loyalty"], core.START_LOYALTY)
        self.assertEqual((synod["instability"], synod["phantom_ships_active"]), (25.0, 200))

    def test_starting_state_raises_on_unknown_background(self):
        with self.assertRaises(ValueError):
            core.starting_state("Pirate")

    def test_grant_then_arch_alienates_squadron_three(self):
        before = core.starting_state("SynodEnvoy")
        after = core.council_path(self.data, before, "Grant", "Arch")
        self.assertEqual(after["architect_leaning"], -35)
        self.assertEqual(after["phantom_ships_active"], 180)
        self.assertEqual(after["story_flags"], ["ArchitectFullAccess", "SquadronIIIAlienated"])
        self.assertEqual(after["crew_loyalty"]["TalaVane"], 45)
        self.assertEqual(before["phantom_ships_active"], 200)  # input is not modified

    def test_sandbox_then_passage_makes_a_custodian(self):
        before = dict(core.starting_state("GuildEngineer"), instability=70.0)
        after = core.council_path(self.data, before, "Sandbox", "Passage")
        self.assertEqual(after["architect_leaning"], 35)
        self.assertEqual((after["instability"], after["spire_recalibrations"]), (40.0, 2))
        self.assertEqual(after["chrono_charge"], 40.0)
        self.assertEqual(after["crew_loyalty"]["NixNull"], 60)

    def test_sandbox_then_arch_leaves_the_architect_silent(self):
        after = core.council_path(self.data, core.starting_state("SynodEnvoy"), "Sandbox", "Arch")
        self.assertEqual(core.disposition(after["architect_leaning"]), "Undetermined")
        self.assertIn("ArchitectSilent", after["story_flags"])

    def test_council_path_clamps_values(self):
        before = dict(core.starting_state("SynodEnvoy"), instability=95.0, chrono_charge=5.0)
        refuse = core.council_path(self.data, before, "Refuse", "Command")
        sandbox = core.council_path(self.data, before, "Sandbox", "Command")
        self.assertEqual(refuse["instability"], 100.0)
        self.assertEqual(sandbox["chrono_charge"], 0.0)

    def test_council_path_raises_for_option_not_offered(self):
        with self.assertRaises(ValueError):
            core.council_path(self.data, core.starting_state("GuildEngineer"), "Rite", "Passage")

    def test_council_path_raises_for_unknown_option(self):
        with self.assertRaises(KeyError):
            core.council_path(self.data, core.starting_state("SynodEnvoy"), "Grant", "Nope")


if __name__ == "__main__":
    unittest.main()
