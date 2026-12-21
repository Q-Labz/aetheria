"""Builds the rescue and personal-mission levels (rescues and companions plan, Task 5) on the no-fork kit.

Editor-only level setup (bulk placement); each build rebuilds its level from scratch. Every level is an open
field along +X from the landing at the origin: records on the way (some optional), sentries between the landing
and the goal, and the goal itself as the core interaction (free the survivor, reach the refugees, recover the
recorder, open the archive), then back to the shuttle.
"""

import unreal

from aetheria_tools import build_vault_level as vault
from aetheria_tools import build_side_levels as side

CUBE, CYL, CONE = vault.CUBE, vault.CYL, vault.CONE
S = unreal.E_Speaker
Beat, Act = unreal.E_MissionBeat, unreal.E_MissionTriggerAction


def _common(L, mission, goal_at, goal_label, goal_line, goal_speaker, objectives, mid_line, mid_speaker, goal_comm, goal_comm_speaker):
    B = L.B
    start = L.target((0, 0, 100), "CP_Landing")
    B.spawn(unreal.PlayerStart, (0, 0, 100), 0.0, "Mission", "PlayerStart")
    cp_mid = L.target((1900, 0, 100), "CP_Mid")
    L.trigger((1900, 0, 150), (200, 1800, 300), Act.CHECKPOINT, Beat.DESCENT, mid_speaker, mid_line, "Trigger_Mid", point=cp_mid)
    L.trigger((goal_at[0] - 600, 0, 150), (250, 1800, 300), Act.COMM_ONLY, Beat.CORE, goal_comm_speaker, goal_comm, "Trigger_Goal")
    cp_goal = L.target((goal_at[0] - 300, goal_at[1] - 300, 100), "CP_Goal")
    L.core((goal_at[0], goal_at[1], 40), (1.2, 1.2, 2.2), goal_speaker, goal_line, cp_goal, goal_label)
    L.shuttle_and_console(L.B.mats)
    L.director(mission, start, objectives)


def _sentries(L, posts, patrol, cover_spots, prefix):
    B = L.B
    cover = []
    for i, (x, y) in enumerate(cover_spots):
        B.box((x, y, 70), (220, 240, 160), 23.0 * i, mat="basalt" if "basalt" in B.mats else "dark", folder="Geometry/Cover")
        cover.append(L.target((x - 180, y, 100), f"Cover_{i}"))
    for x, y, yaw in posts:
        L.sentry((x, y), yaw, f"{prefix}_{x}", cover=cover)
    pp = [L.target((patrol[0][0], patrol[0][1], 100), "Patrol_A"), L.target((patrol[1][0], patrol[1][1], 100), "Patrol_B")]
    L.sentry(patrol[0], 0.0, f"{prefix}_Patrol", patrol=pp)


def _ash_mats():
    mats = dict(vault.build_materials())
    mats["basalt"] = side._ash_instance("MI_Ash_Basalt", "1C1A18", 0.95)
    mats["plain"] = side._ash_instance("MI_Ash_Plain", "3A342E", 0.9)
    mats["hull"] = side._ash_instance("MI_Ash_Hull", "6B625A", 0.7)
    mats["metal"] = side._ash_instance("MI_Rescue_Metal", "2E3338", 0.55)
    return mats


def _ash_sky(L):
    L.sky(-16.0, 200.0, 2.4, unreal.Color(r=214, g=200, b=186, a=255), 1.3, 0.018,
          unreal.LinearColor(0.06, 0.055, 0.05, 1), 5800.0, 4.0)


def build_crash_site():
    """A refuge skiff down in an ash field, its pilot pinned under the hull (Wren Hollis)."""
    mats = _ash_mats()
    L = side._Level("/Game/Aetheria/Maps/L_Surface_RescueCrashSite", mats)
    B = L.B
    B.box((3000, 0, -50), (14000, 9000, 100), mat="plain", folder="Geometry/Ground", label="AshField")
    for x, y, l, yaw in ((1400, 2400, 3400, 6), (4200, 2500, 3600, -8), (1600, -2400, 3200, -6), (4600, -2500, 3400, 8)):
        B.box((x, y, 120), (l, 500, 380), yaw, 4.0, mat="basalt", folder="Geometry/Ridges")
    # the skiff: nose-down, a furrow ploughed behind it
    L.hulk("/Game/Aetheria/Meshes/SM_KeshSkiff", (5300, 250, 120), 1300, 170.0, -18.0, 12.0, mats["hull"], "Wreck_Skiff")
    B.box((4200, 120, 4), (2000, 260, 8), 2.0, mat="basalt", folder="Geometry/Furrow")
    L.record((2200, 400), "RC_Beacon", "The skiff's distress beacon", S.VEX_AI,
             "The beacon, Captain. Kesh cipher, looped. Someone set it by hand.")
    L.record((2800, -1900), "RC_Escort", "The escort's last report (optional)", S.TALA_VANE,
             "The escort broke up here, Captain. They held off the automata long enough for the skiff to run.", optional=True)
    L.record((4100, 900), "RC_Manifest", "The skiff's manifest", S.ARIS_THORNE,
             "One pilot aboard. Hollis. The rest of the cargo is medicine for the Quiet Hollow.")
    _sentries(L, ((3200, -300, 180.0), (4400, -700, 170.0), (4600, 900, 190.0)), ((3600, 700), (4800, 700)),
              ((2900, -400), (3400, 500), (4300, -300)), "Automaton")
    _common(L, "RescueCrashSite", (5050, -250), "PinnedPilot",
            "She is free, Captain. Conscious, and asking about her cargo. Back to the shuttle.", S.ARIS_THORNE,
            {Beat.LANDING: "Reach the downed skiff. Scan what you find [E].",
             Beat.DESCENT: "Follow the furrow to the wreck. Automata ahead.",
             Beat.CORE: "Free the pilot pinned under the hull [E].",
             Beat.EXTRACTION: "Return to the shuttle with the pilot."},
            "The furrow leads to the wreck, Captain. Automata are circling it.", S.TALA_VANE,
            "Life sign under the hull, Captain. Pinned, but alive.", S.ARIS_THORNE)
    _ash_sky(L)
    return L.finish((3000, 0, 300), (90, 60, 10))


def build_outpost():
    """A survey outpost: a ring of prefab walls with a breach, forty civilians in the centre."""
    mats = _ash_mats()
    L = side._Level("/Game/Aetheria/Maps/L_Surface_RescueOutpost", mats)
    B = L.B
    B.box((3000, 0, -50), (14000, 9000, 100), mat="plain", folder="Geometry/Ground", label="Regolith")
    # the perimeter: wall segments round (5200, 0), the breach facing the landing
    import math
    for i in range(12):
        a = math.radians(i * 30.0)
        if i in (5, 6, 7):
            continue  # the breach, toward the landing
        x, y = 5200 + 1300 * math.cos(a), 1300 * math.sin(a)
        B.box((x, y, 180), (700, 80, 360), math.degrees(a) + 90.0, mat="metal", folder="Geometry/Perimeter")
    for i, (x, y) in enumerate(((5000, 300), (5400, -350), (5600, 400))):
        B.box((x, y, 150), (420, 300, 300), 15.0 * i, mat="metal", folder="Geometry/Prefabs")
    mast = B.box((5250, 0, 900), (40, 40, 1800), mat="metal", folder="Geometry/Prefabs", label="SurveyMast")
    L.record((2300, -300), "RO_Call", "The outpost's call", S.VEX_AI, "Their call, Captain, on every band. Forty names.")
    L.record((3100, 2100), "RO_Survey", "The survey log (optional)", S.NIX_NULL,
             "Survey data, Captain. They found an old Severant cache. The automata woke when they opened it.", optional=True)
    L.record((4200, -600), "RO_Breach", "The breach", S.CORMAKER, "They held this gap with survey tools, Captain. Brave work.")
    _sentries(L, ((3400, 0, 180.0), (3900, -900, 170.0), (3900, 900, 190.0)), ((3000, -1200), (3000, 1200)),
              ((3000, -500), (3200, 600), (3800, 0)), "Automaton")
    _common(L, "RescueOutpost", (5250, -150), "SurveyCrews",
            "Forty civilians, Captain, all accounted for. The shuttle will take them in two lifts.", S.CORMAKER,
            {Beat.LANDING: "Reach the outpost. Scan what you find [E].",
             Beat.DESCENT: "Clear the approach to the breach. Automata ahead.",
             Beat.CORE: "Reach the survey crews inside the perimeter [E].",
             Beat.EXTRACTION: "Return to the shuttle with the civilians."},
            "The breach is ahead, Captain. The automata are working at it.", S.TALA_VANE,
            "Through the breach, Captain. They are waiting for us.", S.CORMAKER)
    _ash_sky(L)
    return L.finish((3000, 0, 300), (90, 60, 10))


def _glass_mats():
    mats = dict(vault.build_materials())
    mats["sea"] = side._glass_instance("MI_GlassSea_Surface", "1F4A5C", 0.03)
    mats["ridge"] = side._glass_instance("MI_GlassSea_Ridge", "6FA8B8", 0.06)
    mats["glint"] = side._glass_instance("MI_GlassSea_Glint", "E6F6FA", 0.25)
    mats["hull"] = side._ash_instance("MI_Rescue_Severant", "3B4148", 0.5)
    mats["dark"] = side._ash_instance("MI_Rescue_Interior", "15181C", 0.8)
    return mats


def _glass_sky(L, sun=5.0):
    L.sky(-34.0, 140.0, sun, unreal.Color(r=230, g=242, b=255, a=255), 1.0, 0.008,
          unreal.LinearColor(0.05, 0.08, 0.1, 1), 8000.0, 6.0)


def build_derelict():
    """A grounded Severant hulk: walk its spine between ribs of hull plate to the singer (Brother Ostrin)."""
    mats = _glass_mats()
    L = side._Level("/Game/Aetheria/Maps/L_Surface_RescueDerelict", mats)
    B = L.B
    B.box((3000, 0, -50), (14000, 9000, 100), mat="sea", folder="Geometry/Ground", label="GlassPlain")
    # the hulk: a long keel with ribs arching over the walk
    B.box((3800, 0, 20), (5200, 900, 40), mat="dark", folder="Geometry/Hulk", label="Keel")
    for i in range(9):
        x = 1700 + i * 520
        for side_y in (-1, 1):
            rib = B.box((x, side_y * 620, 520), (120, 120, 1100), 0.0, mat="hull", folder="Geometry/Hulk/Ribs")
            rib.set_actor_rotation(unreal.Rotator(roll=-side_y * 24.0, pitch=0.0, yaw=0.0), False)
        if i % 3 == 1:
            B.box((x, 0, 1040), (140, 1300, 90), 0.0, mat="hull", folder="Geometry/Hulk/Ribs")
    L.record((2300, 200), "RD_Song", "The hymn", S.LYRA, "One voice, Captain. Choir hymn, the old mode. Sung, not played.")
    L.record((3200, -2000), "RD_Log", "The hulk's last log (optional)", S.NIX_NULL,
             "Ship's log, Captain. They set him down here and left. Exile by the old rite.", optional=True)
    L.record((4300, 300), "RD_Rite", "The rite of casting out", S.LYRA,
             "The rite, Captain. They took his name from the Choir's songs. He kept singing anyway.")
    _sentries(L, ((3300, -200, 180.0), (4400, 250, 170.0), (5000, -250, 190.0)), ((3800, -250), (4800, -250)),
              ((2900, 250), (3600, -250), (4500, -200)), "Defence")
    _common(L, "RescueDerelict", (5900, 0), "TheSinger",
            "He will come, Captain. He asked only that we let him finish the verse. Back to the shuttle.", S.LYRA,
            {Beat.LANDING: "Reach the grounded hulk. Scan what you find [E].",
             Beat.DESCENT: "Walk the hulk's spine. Its defences are awake.",
             Beat.CORE: "Reach the singer at the bow [E].",
             Beat.EXTRACTION: "Return to the shuttle with the singer."},
            "Into the hulk, Captain. The defences are still keeping watch.", S.TALA_VANE,
            "The voice is at the bow, Captain. Close now.", S.LYRA)
    _glass_sky(L, 4.5)
    return L.finish((3000, 0, 300), (90, 60, 10))


def build_wren_personal():
    """The Hollow Reach's wreck field: scattered hull, the tender's broken bridge with the recorder."""
    mats = _ash_mats()
    L = side._Level("/Game/Aetheria/Maps/L_Surface_WrenPersonal", mats)
    B = L.B
    B.box((3000, 0, -50), (14000, 9000, 100), mat="plain", folder="Geometry/Ground", label="WreckField")
    L.hulk("/Game/Aetheria/Meshes/SM_KeshRefugeTender", (5300, 900, 200), 2400, 160.0, 8.0, 20.0, mats["hull"], "Wreck_HollowReach")
    for i, (x, y, l) in enumerate(((2200, 1500, 500), (2900, -1300, 700), (3700, 1700, 400), (4300, -900, 600))):
        B.box((x, y, 60), (l, l * 0.4, 120), 37.0 * i, 9.0, mat="hull", folder="Geometry/Debris")
    L.record((2100, -200), "WP_Escort", "The escort's wreck", S.WREN_HOLLIS, "Escort Three. I knew her pilot. We trained together.")
    L.record((3000, 2200), "WP_Lifeboat", "An empty lifeboat (optional)", S.WREN_HOLLIS,
             "Empty and launched clean, Captain. Some of them got out.", optional=True)
    L.record((4200, -1700), "WP_Cargo", "The cargo hold (optional)", S.ARIS_THORNE,
             "Medicine for the Quiet Hollow, still sealed. I will see it delivered.", optional=True)
    _sentries(L, ((3300, 200, 180.0), (4500, -300, 170.0), (3800, 1800, 200.0)), ((3800, -600), (4900, -600)),
              ((2900, 300), (3500, -400), (4200, 500)), "Automaton")
    _common(L, "WrenPersonal", (5000, 350), "FlightRecorder",
            "The recorder is intact, Captain. Every name she carried.", S.WREN_HOLLIS,
            {Beat.LANDING: "Search the wreck field. Scan what you find [E].",
             Beat.DESCENT: "Make for the Hollow Reach. Automata patrol the field.",
             Beat.CORE: "Recover the flight recorder from the bridge [E].",
             Beat.EXTRACTION: "Return to the shuttle."},
            "That is her, Captain. The Hollow Reach. Her bridge is still in one piece.", S.WREN_HOLLIS,
            "The recorder housing, Captain. Under the console. I would know it anywhere.", S.WREN_HOLLIS)
    _ash_sky(L)
    return L.finish((3000, 0, 300), (90, 60, 10))


def build_ostrin_personal():
    """The Ninth Choir's sealed archive: a ring of glass monoliths round a sunken vault door."""
    mats = _glass_mats()
    L = side._Level("/Game/Aetheria/Maps/L_Surface_OstrinPersonal", mats)
    B = L.B
    B.box((3000, 0, -50), (14000, 9000, 100), mat="sea", folder="Geometry/Ground", label="GlassPlain")
    import math
    for i in range(9):
        a = math.radians(i * 40.0)
        h = 900 + (i % 3) * 350
        B.box((5300 + 1100 * math.cos(a), 1100 * math.sin(a), h / 2), (220, 220, h), math.degrees(a), mat="glint",
              folder="Geometry/Monoliths", mesh=CYL)
    B.pad((5300, 0), 10, 500, mat="dark", folder="Geometry/Vault", label="VaultDoor")
    L.record((2200, 300), "OP_Verse", "A carved verse", S.BROTHER_OSTRIN, "The first verse of the Silence, Captain. Carved as a warning.")
    L.record((3100, -2100), "OP_Names", "The Choir's names (optional)", S.BROTHER_OSTRIN,
             "The Ninth Choir's names. Mine was here once. They cut it out.", optional=True)
    L.record((4300, 1200), "OP_Seal", "The seal", S.NIX_NULL, "Old Choir encoding on the seal, Captain. He can open it. I cannot.")
    _sentries(L, ((3300, -200, 180.0), (4400, 500, 170.0), (4500, -700, 190.0)), ((3800, 900), (4900, 900)),
              ((2900, -300), (3600, 400), (4200, -400)), "Guardian")
    _common(L, "OstrinPersonal", (5300, -150), "ChoirArchive",
            "The archive is open, Captain. I have their record. Let us go before I read too much of it here.", S.BROTHER_OSTRIN,
            {Beat.LANDING: "Cross to the monoliths. Scan what you find [E].",
             Beat.DESCENT: "Reach the ring. The archive's guardians are awake.",
             Beat.CORE: "Open the Ninth Choir's archive [E].",
             Beat.EXTRACTION: "Return to the shuttle."},
            "The ring of the Ninth Choir, Captain. I sang here once.", S.BROTHER_OSTRIN,
            "The vault door, Captain. Give me a moment with the seal.", S.BROTHER_OSTRIN)
    _glass_sky(L, 5.5)
    return L.finish((3000, 0, 300), (90, 60, 10))


BUILDERS = (build_crash_site, build_outpost, build_derelict, build_wren_personal, build_ostrin_personal)


if __name__ == "__main__":
    for build in BUILDERS:
        print(build())
