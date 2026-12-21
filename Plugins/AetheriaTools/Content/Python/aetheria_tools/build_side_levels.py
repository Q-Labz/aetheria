"""Builds the two side-quest levels (crew bonds and side quests plan, Task 5) on the ground-mission kit.

Editor-only level setup (bulk placement); each build rebuilds its level from scratch.
Both are open fields with no route fork (the director's bHasFork is off): land, walk out past wrecks or ridges,
scan records (some optional, off the path), get past or through the guards, retrieve the record at the far end,
and walk back to the shuttle. Layout in uu, Z up, the landing at the origin, the path running along +X.

  build_convoy(): L_Surface_AshfallConvoy, the dead Severant convoy on the Ashfall Verge (canon "Salvage Rights" site)
  build_yard():   L_Surface_GlassSeaYard, the Answerer yard under the vitrified ocean [NEW]
"""

import unreal

from aetheria_tools import build_vault_level as vault

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
CUBE, CYL, CONE = vault.CUBE, vault.CYL, vault.CONE
srgb = vault.srgb


def _glass_instance(name, hexc, glow):
    path = f"{vault.MAT_DIR}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, vault.MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, EAL.load_asset(f"{vault.MAT_DIR}/M_SurfaceGlass"))
    MEL.set_material_instance_vector_parameter_value(mi, "Glass", srgb(hexc))
    MEL.set_material_instance_scalar_parameter_value(mi, "Glow", glow)
    EAL.save_loaded_asset(mi, False)
    return mi


def _ash_instance(name, hexc, rough):
    path = f"{vault.MAT_DIR}/{name}"
    mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, vault.MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, EAL.load_asset(f"{vault.MAT_DIR}/M_SurfaceAsh"))
    MEL.set_material_instance_vector_parameter_value(mi, "Tint", srgb(hexc))
    MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    EAL.save_loaded_asset(mi, False)
    return mi


class _Level:
    """Shared kit placement for an open-field side quest."""

    def __init__(self, level, mats):
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if EAL.does_asset_exist(level):
            les.load_level(level)
        else:
            les.new_level(level)
        eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.WorldSettings):
                eas.destroy_actor(a)
        self.les = les
        self.B = vault.Builder(mats)
        cls = lambda p: unreal.load_class(None, p)
        self.SENTRY = cls("/Game/Aetheria/Surface/BP_ArchiveSentry.BP_ArchiveSentry_C")
        self.SHARD = cls("/Game/Aetheria/Surface/BP_RecordShard.BP_RecordShard_C")
        self.DIRECTOR = cls("/Game/Aetheria/Surface/BP_MissionDirector.BP_MissionDirector_C")
        self.sentries, self.records = [], []

    def target(self, loc, label, yaw=0.0):
        return self.B.spawn(unreal.TargetPoint, loc, yaw, "Mission/Points", label)

    def sentry(self, loc, yaw, label, patrol=None, cover=None):
        s = self.B.spawn(self.SENTRY, (loc[0], loc[1], 100.0), yaw, "Mission/Sentries", label)
        if patrol:
            s.set_editor_property("patrol", True)
            s.set_editor_property("patrol_points", patrol)
        if cover:
            s.set_editor_property("cover_points", cover)
        self.sentries.append(s)
        return s

    def record(self, loc, rid, title, speaker, line, optional=False):
        a = self.B.spawn(self.SHARD, (loc[0], loc[1], 60.0), 0.0, "Mission/Records", f"Record_{rid}")
        comp = a.get_component_by_class(unreal.AetheriaScanTargetComponent)
        for key, value in (("record_id", rid), ("title", title), ("comm_line", line), ("speaker", speaker), ("optional", optional)):
            comp.set_editor_property(key, value)
        self.records.append(rid)
        return a

    def trigger(self, loc, extent, action, beat, speaker, line, label, point=None):
        t = self.B.spawn(unreal.AetheriaMissionTrigger, loc, 0.0, "Mission/Triggers", label)
        t.box.set_box_extent(unreal.Vector(*extent))
        t.set_editor_property("action", action)
        if beat is not None:
            t.set_editor_property("beat", beat)
        t.set_editor_property("speaker", speaker)
        t.set_editor_property("comm_line", line)
        if point:
            t.set_editor_property("checkpoint_point", point)
        return t

    def blocker(self, center, size, yaw=0.0, pitch=0.0, roll=0.0):
        """An invisible collision box (the imported fleet meshes have no collision)"""
        b = self.B.box(center, size, yaw, pitch, None, "Geometry/Blockers")
        if roll:
            b.set_actor_rotation(unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), False)
        b.set_actor_hidden_in_game(True)
        b.static_mesh_component.set_editor_property("visible", False)
        return b

    def hulk(self, mesh_path, center, length, yaw, pitch, roll, mat, label):
        """A fleet mesh scaled to `length` uu along its longest side, posed as a wreck, with a blocker around it"""
        a = self.B.spawn(unreal.StaticMeshActor, center, yaw, "Geometry/Wrecks", label, pitch)
        a.set_actor_rotation(unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), False)
        c = a.static_mesh_component
        mesh = EAL.load_asset(mesh_path)
        c.set_static_mesh(mesh)
        ext = mesh.get_bounds().box_extent
        scale = length / (2.0 * max(ext.x, ext.y, ext.z, 1.0))
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        if mat:
            for i in range(c.get_num_materials()):
                c.set_material(i, mat)
        self.blocker(center, (ext.x * 2 * scale, ext.y * 2 * scale, ext.z * 2 * scale), yaw, pitch, roll)
        return a

    def shuttle_and_console(self, mats):
        sh = self.B.box((-1300, 700, 160), (100, 100, 100), 30.0, mat=None, folder="Mission/Shuttle",
                        mesh="/Game/Aetheria/Meshes/SM_CorsairGunship", label="Shuttle_Landed")
        sh.set_actor_scale3d(unreal.Vector(6.0, 6.0, 6.0))
        self.blocker((-1300, 700, 160), (700, 700, 300), 30.0)
        console = self.B.spawn(unreal.AetheriaMissionInteractable, (-700, 380, 50), 0.0, "Mission/Shuttle", "ShuttleConsole")
        console.body.set_static_mesh(self.B.mesh(CYL))
        console.set_actor_scale3d(unreal.Vector(0.8, 0.8, 1.0))
        console.body.set_material(0, mats["glass"])
        console.set_editor_property("interaction", unreal.E_MissionInteraction.EXTRACT)

    def core(self, loc, scale, speaker, line, cp, label):
        core = self.B.spawn(unreal.AetheriaMissionInteractable, loc, 0.0, "Mission/Core", label)
        core.body.set_static_mesh(self.B.mesh(CONE))
        core.set_actor_scale3d(unreal.Vector(*scale))
        if EAL.does_asset_exist("/Game/Aetheria/Materials/M_Crystal"):
            core.body.set_material(0, EAL.load_asset("/Game/Aetheria/Materials/M_Crystal"))
        core.set_editor_property("interaction", unreal.E_MissionInteraction.RETRIEVE_CORE)
        core.set_editor_property("checkpoint_point", cp)
        core.set_editor_property("speaker", speaker)
        core.set_editor_property("comm_line", line)
        light = self.B.spawn(unreal.PointLight, (loc[0], loc[1], loc[2] + 400), 0.0, "Lighting/Core")
        light.light_component.set_editor_property("intensity", 5000.0)
        light.light_component.set_editor_property("attenuation_radius", 2000.0)
        light.light_component.set_editor_property("light_color", unreal.Color(r=170, g=215, b=255, a=255))
        return core

    def director(self, mission, start, objectives):
        d = self.B.spawn(self.DIRECTOR, (0, 0, 600), 0.0, "Mission", "MissionDirector")
        d.set_editor_property("mission_id", mission)
        d.set_editor_property("has_fork", False)
        d.set_editor_property("start_checkpoint", start)
        d.set_editor_property("sentries", self.sentries)
        d.set_editor_property("objectives", objectives)
        return d

    def sky(self, sun_pitch, sun_yaw, sun_intensity, sun_color, sky_intensity, fog_density, fog_color, white_temp, exposure_max):
        B = self.B
        sun = B.spawn(unreal.DirectionalLight, (0, 0, 5000), sun_yaw, "Lighting", "Sun", pitch=sun_pitch)
        sun.light_component.set_editor_property("intensity", sun_intensity)
        sun.light_component.set_editor_property("light_color", sun_color)
        sun.light_component.set_editor_property("atmosphere_sun_light", True)
        skyl = B.spawn(unreal.SkyLight, (0, 0, 4000), 0.0, "Lighting", "SkyLight")
        skyl.light_component.set_editor_property("intensity", sky_intensity)
        skyl.light_component.set_editor_property("real_time_capture", True)
        B.spawn(unreal.SkyAtmosphere, (0, 0, 0), 0.0, "Lighting", "SkyAtmosphere")
        fog = B.spawn(unreal.ExponentialHeightFog, (0, 0, 0), 0.0, "Lighting", "Fog")
        fc = fog.component
        fc.set_editor_property("fog_density", fog_density)
        fc.set_editor_property("fog_height_falloff", 0.02)
        fc.set_editor_property("enable_volumetric_fog", True)
        fc.set_editor_property("fog_inscattering_luminance", fog_color)
        ppv = B.spawn(unreal.PostProcessVolume, (0, 0, 500), 0.0, "Lighting", "PostProcess")
        ppv.set_editor_property("unbound", True)
        st = ppv.get_editor_property("settings")
        for prop, val in (("bloom_intensity", 0.8), ("vignette_intensity", 0.5), ("film_grain_intensity", 0.1),
                          ("white_temp", white_temp), ("auto_exposure_bias", 0.0),
                          ("auto_exposure_min_brightness", 0.0), ("auto_exposure_max_brightness", exposure_max)):
            st.set_editor_property(f"override_{prop}", True)
            st.set_editor_property(prop, val)
        ppv.set_editor_property("settings", st)

    def finish(self, nav_center, nav_scale):
        nav = self.B.spawn(unreal.NavMeshBoundsVolume, nav_center, 0.0, "Mission", "NavBounds")
        nav.set_actor_scale3d(unreal.Vector(*nav_scale))
        ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
        ws.set_editor_property("default_game_mode", unreal.load_class(None, "/Game/Aetheria/Surface/BP_SurfaceGameMode.BP_SurfaceGameMode_C"))
        self.les.save_current_level()
        return {"actors": self.B.count, "records": self.records, "sentries": len(self.sentries)}


def build_convoy():
    """The dead Severant convoy on the Ashfall Verge's basalt plain, under the ash storm."""
    base = vault.build_materials()
    mats = dict(base)
    mats["basalt"] = _ash_instance("MI_Ash_Basalt", "1C1A18", 0.95)
    mats["plain"] = _ash_instance("MI_Ash_Plain", "3A342E", 0.9)
    mats["hull"] = _ash_instance("MI_Ash_Hull", "6B625A", 0.7)
    L = _Level("/Game/Aetheria/Maps/L_Surface_AshfallConvoy", mats)
    B, S, Beat, Act = L.B, unreal.E_Speaker, unreal.E_MissionBeat, unreal.E_MissionTriggerAction

    # the plain, cracked basalt ridges along both flanks, scattered boulders for cover
    B.box((3000, 0, -50), (14000, 9000, 100), mat="plain", folder="Geometry/Ground", label="AshPlain")
    for i, (x, y, l, yaw) in enumerate(((1200, 2300, 3200, 8), (4300, 2600, 3600, -6), (1500, -2400, 3000, -10),
                                         (4800, -2500, 3400, 5), (7200, 0, 2600, 90))):
        B.box((x, y, 120), (l, 500, 380), yaw, 4.0, mat="basalt", folder="Geometry/Ridges")
    cover = []
    for i, (x, y) in enumerate(((2900, -350), (3300, 550), (4200, -500), (4700, 400), (5300, -150))):
        B.box((x, y, 70), (220, 260, 160), 17.0 * i, mat="basalt", folder="Geometry/Cover")
        cover.append(L.target((x - 180, y, 100), f"Cover_{i}"))

    # the convoy: a refuge tender broken on its keel and two Choir skiffs, half buried in ash
    L.hulk("/Game/Aetheria/Meshes/SM_KeshRefugeTender", (2400, 1250, 180), 2600, 22.0, -4.0, 14.0, mats["hull"], "Wreck_Tender")
    L.hulk("/Game/Aetheria/Meshes/SM_SeverantChoirSkiff", (3800, -1350, 60), 1500, -35.0, -14.0, 6.0, mats["hull"], "Wreck_SkiffA")
    L.hulk("/Game/Aetheria/Meshes/SM_SeverantChoirSkiff", (5900, 700, 160), 1400, 110.0, 4.0, 68.0, mats["hull"], "Wreck_SkiffB")

    # records: three on the way, two optional ones off the path
    L.record((2050, 450), "C_Manifest", "Convoy manifest", S.ARIS_THORNE,
             "The manifest, Captain. Four thousand aboard when they left the surface.")
    L.record((2600, 2350), "C_ChoirLast", "A Choir's last song (optional)", S.LYRA,
             "A Choir's last song, Captain. They were singing when the Silence reached them.", optional=True)
    L.record((3650, -650), "C_SkiffLog", "Skiff pilot's log", S.CORMAKER,
             "Pilot's log. They turned back for stragglers. That is what killed them.")
    L.record((4500, -1900), "C_EvacOrder", "The evacuation order (optional)", S.VEX_AI,
             "The evacuation order, Captain. Signed by a Warden of the Quiet Hollow's line.", optional=True)
    L.record((5100, 150), "C_Names", "The names of the dead", S.ARIS_THORNE,
             "Their names, Captain. All of them. Kesh will want these.")

    # wardens: three posted among the wrecks, one walking the line between the skiffs
    for x, y, yaw in ((3100, 0, 180.0), (4400, 900, 200.0), (5400, -700, 160.0)):
        L.sentry((x, y), yaw, f"Warden_{x}", cover=cover)
    pp = [L.target((3900, -300, 100), "Patrol_A"), L.target((4900, -300, 100), "Patrol_B")]
    L.sentry((3900, -300), 0.0, "Warden_Patrol", patrol=pp)

    start = L.target((0, 0, 100), "CP_Landing")
    B.spawn(unreal.PlayerStart, (0, 0, 100), 0.0, "Mission", "PlayerStart")
    cp_mid = L.target((1900, 0, 100), "CP_Tender")
    L.trigger((1900, 0, 150), (200, 1800, 300), Act.CHECKPOINT, Beat.DESCENT, S.ARIS_THORNE,
              "The first of the hulls, Captain. Scan what you can. The wardens are further in.", "Trigger_Tender", point=cp_mid)
    L.trigger((5000, 0, 150), (250, 1800, 300), Act.COMM_ONLY, Beat.CORE, S.CORMAKER,
              "The lead skiff's recorder, Captain. It will hold the convoy's last orders.", "Trigger_Recorder")
    cp_core = L.target((5300, 450, 100), "CP_Recorder")
    L.core((5550, 650, 40), (1.6, 1.6, 3.0), S.ARIS_THORNE, "Recorder secured, Captain. Back to the shuttle.", cp_core, "ConvoyRecorder")
    L.shuttle_and_console(mats)
    L.director("AshfallConvoy", start, {
        Beat.LANDING: "Walk the convoy. Scan its records [E].",
        Beat.DESCENT: "Scan the wrecks. Optional: records off the path. Wardens ahead.",
        Beat.CORE: "Retrieve the lead skiff's recorder.",
        Beat.EXTRACTION: "Return to the shuttle.",
    })

    L.sky(-14.0, 200.0, 2.2, unreal.Color(r=214, g=196, b=176, a=255), 1.3, 0.02,
          unreal.LinearColor(0.06, 0.05, 0.045, 1), 5600.0, 4.0)
    return L.finish((3000, 0, 300), (90, 60, 10))


def build_yard():
    """The Glass Sea: a world-ocean turned to glass; a fissure down to the Answerer yard's broken spire."""
    base = vault.build_materials()
    mats = dict(base)
    mats["deep"] = _glass_instance("MI_GlassSea_Deep", "0A1A22", 0.02)
    mats["sea"] = _glass_instance("MI_GlassSea_Surface", "1F4A5C", 0.03)
    mats["ridge"] = _glass_instance("MI_GlassSea_Ridge", "6FA8B8", 0.06)
    mats["glint"] = _glass_instance("MI_GlassSea_Glint", "E6F6FA", 0.25)
    L = _Level("/Game/Aetheria/Maps/L_Surface_GlassSeaYard", mats)
    B, S, Beat, Act = L.B, unreal.E_Speaker, unreal.E_MissionBeat, unreal.E_MissionTriggerAction

    B.box((3000, 0, -50), (14000, 9000, 100), mat="sea", folder="Geometry/Ground", label="GlassSea")
    # long frozen wave ridges running with the path, glinting crests
    for i, (y, x, l) in enumerate(((1800, 1500, 4200), (-1700, 2200, 4600), (2700, 4800, 3800), (-2800, 5200, 3600),
                                    (900, 6800, 1800), (-1000, 7000, 1800))):
        B.box((x, y, 90), (l, 420, 260), 0.0, 0.0, mat="ridge", folder="Geometry/Ridges")
        B.box((x, y, 225), (l * 0.9, 60, 12), 0.0, 0.0, mat="glint", folder="Geometry/Ridges")
    cover = []
    for i, (x, y) in enumerate(((2800, -500), (3400, 500), (4300, -400), (4900, 600))):
        B.box((x, y, 90), (260, 200, 180), 25.0 * i, mat="ridge", folder="Geometry/Cover")
        cover.append(L.target((x - 200, y, 100), f"Cover_{i}"))

    # the fissure: a dark seam in the glass, and the yard's spire breaking through it at the far end
    B.box((5000, 0, 2), (5000, 420, 4), 0.0, mat="deep", folder="Geometry/Fissure")
    for i, (x, y, h, pitch, roll) in enumerate(((6300, 0, 2600, 8.0, -6.0), (6600, 450, 1800, 14.0, 10.0),
                                                (6500, -500, 1500, -12.0, 4.0), (6900, 150, 1100, 20.0, -18.0))):
        spire = B.box((x, y, h / 2 - 100), (260, 260, h), 15.0 * i, pitch, mat="glint", folder="Geometry/Spire", mesh=CYL)
        spire.set_actor_rotation(unreal.Rotator(roll=roll, pitch=pitch, yaw=15.0 * i), False)

    L.record((2000, -300), "Y_Hail", "The yard's last hail", S.NIX_NULL,
             "Its last hail, Captain. Answerer protocol, repeated for an age.")
    L.record((2600, 2400), "Y_ChoirStrike", "The Choir's strike (optional)", S.LYRA,
             "The Choir that did this, Captain. They sang the sea to glass to stop the yard.", optional=True)
    L.record((4000, 300), "Y_Manifest", "Yard manifest", S.NIX_NULL,
             "A build manifest. Hulls laid down, never finished. Patient work.")
    L.record((4700, -2300), "Y_Drowned", "The drowned crews (optional)", S.ARIS_THORNE,
             "Crew records, Captain. Answerer crews were living. They drowned in the glass.", optional=True)

    for x, y, yaw in ((3200, 0, 180.0), (4500, -800, 160.0), (5600, 600, 200.0)):
        L.sentry((x, y), yaw, f"Automaton_{x}", cover=cover)
    pp = [L.target((3700, 900, 100), "Patrol_A"), L.target((5000, 900, 100), "Patrol_B")]
    L.sentry((3700, 900), 0.0, "Automaton_Patrol", patrol=pp)

    start = L.target((0, 0, 100), "CP_Landing")
    B.spawn(unreal.PlayerStart, (0, 0, 100), 0.0, "Mission", "PlayerStart")
    cp_mid = L.target((2100, 0, 100), "CP_Seam")
    L.trigger((2100, 0, 150), (200, 1800, 300), Act.CHECKPOINT, Beat.DESCENT, S.LYRA,
              "The fissure starts here, Captain. Follow it to the spire.", "Trigger_Seam", point=cp_mid)
    L.trigger((5300, 0, 150), (250, 1800, 300), Act.COMM_ONLY, Beat.CORE, S.NIX_NULL,
              "The spire's data core, Captain. Whatever the yard was waiting for, it is in there.", "Trigger_Spire")
    cp_core = L.target((5700, -300, 100), "CP_Spire")
    L.core((6000, -150, 40), (1.6, 1.6, 3.0), S.NIX_NULL, "Core secured, Captain. Back to the shuttle.", cp_core, "SpireCore")
    L.shuttle_and_console(mats)
    L.director("GlassSeaYard", start, {
        Beat.LANDING: "Cross the glass. Scan the yard's records [E].",
        Beat.DESCENT: "Follow the fissure. Optional: records off the path. Automata ahead.",
        Beat.CORE: "Retrieve the spire's data core.",
        Beat.EXTRACTION: "Return to the shuttle.",
    })

    L.sky(-38.0, 140.0, 6.0, unreal.Color(r=235, g=244, b=255, a=255), 1.0, 0.006,
          unreal.LinearColor(0.05, 0.08, 0.1, 1), 8200.0, 6.0)
    return L.finish((3000, 0, 300), (90, 60, 10))


if __name__ == "__main__":
    print(build_convoy())
    print(build_yard())
