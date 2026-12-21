"""Builds the battle arenas (epic battles plan, Task 6).

Editor-only level setup (bulk placement). Each arena is a fresh copy of L_Combat_LanternDrift, so it keeps the
tactical game mode, the combat manager, the tagged spawn points of SLICE_SPEC section 7, the lights, the
post-process and the per-star scenery; the arena's own features are added on top, tagged "Arena", with no
collision (ships fly through the plane freely). Re-running rebuilds every arena from scratch.

    from aetheria_tools import build_battle_arenas as b; b.build_all()
"""

import math
import random

import unreal

MAPS = "/Game/Aetheria/Maps/"
SOURCE = MAPS + "L_Combat_LanternDrift"
ARENA_TAG = "Arena"

ROCKS = [
    "/Game/TemplesOfCambodia/Environment/BigRock_01/sm_BigRock_01_01",
    "/Game/TemplesOfCambodia/Environment/BigRock_01/sm_BigRock_01_02",
    "/Game/TemplesOfCambodia/Environment/BigRock_01/sm_BigRock_01_03",
    "/Game/TemplesOfCambodia/Environment/BigRock_02/sm_BigRock_02_01",
    "/Game/TemplesOfCambodia/Environment/BigRock_03/sm_BigRock_03_01",
    "/Game/TemplesOfCambodia/Environment/BigRock_04/sm_BigRock_04_03",
    "/Game/TemplesOfCambodia/Environment/BigRock_04/sm_BigRock_04_04",
]
HULKS = [
    "/Game/Aetheria/Meshes/SM_TitheCruiser",
    "/Game/Aetheria/Meshes/SM_TitheCarrack",
    "/Game/Aetheria/Meshes/SM_WritOfSector7",
    "/Game/Aetheria/Meshes/SM_TitheCollector",
    "/Game/Aetheria/Meshes/SM_PhantomCruiser",
    "/Game/Aetheria/Meshes/SM_PhantomCarrier",
]
PLANET = "/Game/Aetheria/Environments/SM_PlanetSphere"
PLANET_MAT = "/Game/Aetheria/Environments/Materials/MI_Planet_GlassSea"
NEBULA_MAT = "/Game/Nebula_VDB/Materials/MI_VDB_Nebula"
HULL_DARK = "/Game/Aetheria/Materials/MI_HullDark_Hostile"
ROCK_GREY = "/Game/Aetheria/Materials/MI_Arena_Asteroid"

# the battle happens within this radius of the origin; nothing on the plane may stand inside it
CLEAR_RADIUS = 7500.0


def _actors():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def _diameter(mesh):
    e = mesh.get_bounds().box_extent
    return 2.0 * max(e.x, e.y, e.z)


def _mesh_actor(mesh_path, at, rot, size, label, material=None):
    """A collision-free mesh scaled so its largest dimension is `size` uu."""
    mesh = unreal.load_asset(mesh_path)
    actor = _actors().spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*at), unreal.Rotator(*rot))
    comp = actor.static_mesh_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_static_mesh(mesh)
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("generate_overlap_events", False)
    actor.set_actor_scale3d(unreal.Vector(1, 1, 1) * (size / max(_diameter(mesh), 1.0)))
    if material:
        mat = unreal.load_asset(material)
        for i in range(comp.get_num_materials()):
            comp.set_material(i, mat)
    actor.set_actor_label(label)
    actor.set_folder_path("Arena")
    actor.tags = [ARENA_TAG]
    return actor


def _clear_arena():
    for a in _actors().get_all_level_actors():
        if ARENA_TAG in [str(t) for t in a.tags]:
            a.destroy_actor()


def _grade(saturation, exposure_bias, tint):
    """Per-arena colour grade on the copied post-process volume."""
    for a in _actors().get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume):
            s = a.settings
            s.set_editor_property("override_color_saturation", True)
            s.set_editor_property("color_saturation", unreal.Vector4(saturation, saturation, saturation, 1.0))
            s.set_editor_property("override_auto_exposure_bias", True)
            s.set_editor_property("auto_exposure_bias", exposure_bias)
            s.set_editor_property("override_scene_color_tint", True)
            s.set_editor_property("scene_color_tint", unreal.LinearColor(*tint, 1.0))
            a.settings = s


def _asteroid_material():
    """A cold, cratered grey for the asteroids (the rock pack's own materials are jungle stone)."""
    if unreal.EditorAssetLibrary.does_asset_exist(ROCK_GREY):
        return ROCK_GREY
    parent = unreal.load_asset(HULL_DARK).get_editor_property("parent")
    mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "MI_Arena_Asteroid", "/Game/Aetheria/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
    for name in ("BaseColor", "Color", "HullColor", "Tint"):
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(0.08, 0.085, 0.095, 1))
    for name in ("Roughness",):
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, name, 0.92)
    for name in ("Metallic",):
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, name, 0.0)
    unreal.EditorAssetLibrary.save_loaded_asset(mi, False)
    return ROCK_GREY


def _asteroids():
    rng = random.Random(11)
    mat = _asteroid_material()
    n = 0
    # a belt above and below the plane, thick enough to frame every camera angle
    for _ in range(70):
        x, y = rng.uniform(-16000, 16000), rng.uniform(-14000, 14000)
        z = rng.choice((-1, 1)) * rng.uniform(1500, 6000)
        size = rng.uniform(350, 2200)
        rot = (rng.uniform(0, 360), rng.uniform(0, 360), rng.uniform(0, 360))
        _mesh_actor(rng.choice(ROCKS), (x, y, z), rot, size, f"Asteroid_{n}", mat)
        n += 1
    # a few large ones on the plane, beyond the fighting
    for i in range(7):
        ang = (i / 7.0) * 2 * math.pi + rng.uniform(-0.2, 0.2)
        r = rng.uniform(9000, 13000)
        _mesh_actor(rng.choice(ROCKS), (math.cos(ang) * r, math.sin(ang) * r, rng.uniform(-600, 600)),
                    (rng.uniform(0, 360), rng.uniform(0, 360), rng.uniform(0, 360)), rng.uniform(3000, 6000), f"Asteroid_Big_{i}", mat)
    _grade(0.85, -0.3, (0.92, 0.96, 1.0))


def _planet_edge():
    # a world below and to one side: radius 70 000 uu, its top 30 000 uu under the battle plane, so its limb
    # curves across one side of the overhead view instead of walling it off
    centre = (18000, -45000, -100000)
    _mesh_actor(PLANET, centre, (0, 0, 0), 140000.0, "Arena_Planet", PLANET_MAT)
    # its rings, wide and thin, tilted across the backdrop
    _mesh_actor("/Game/Aetheria/Environments/SM_Ring_Wide", centre, (10, 0, 16), 330000.0, "Arena_PlanetRing")
    _grade(1.05, 0.15, (0.95, 0.98, 1.0))


def _graveyard():
    rng = random.Random(23)
    n = 0
    # dead hulls drifting around the field and below it, keels broken, none in the middle of the fighting
    for _ in range(18):
        ang = rng.uniform(0, 2 * math.pi)
        r = rng.uniform(CLEAR_RADIUS + 1500, 15000)
        z = rng.uniform(-3500, 1200)
        rot = (rng.uniform(-35, 35), rng.uniform(0, 360), rng.uniform(-60, 60))
        _mesh_actor(rng.choice(HULKS), (math.cos(ang) * r, math.sin(ang) * r, z), rot, rng.uniform(1800, 4200), f"Hulk_{n}", HULL_DARK)
        n += 1
    for _ in range(10):
        x, y = rng.uniform(-9000, 9000), rng.uniform(-9000, 9000)
        _mesh_actor(rng.choice(HULKS), (x, y, rng.uniform(-6500, -2500)),
                    (rng.uniform(-80, 80), rng.uniform(0, 360), rng.uniform(-90, 90)), rng.uniform(1200, 3000), f"Hulk_Deep_{n}", HULL_DARK)
        n += 1
    _grade(0.6, -0.5, (0.9, 0.95, 1.0))


def _lantern_nebula():
    """The Lantern Drift's refresh: a volumetric nebula below and behind the plane (Nebula_VDB)."""
    for i, (at, scale, yaw) in enumerate((((6000, 9000, -9000), 140.0, 20.0), ((-9000, -11000, -12000), 170.0, -40.0))):
        a = _actors().spawn_actor_from_class(unreal.HeterogeneousVolume, unreal.Vector(*at), unreal.Rotator(0, 0, yaw))
        comp = a.get_component_by_class(unreal.HeterogeneousVolumeComponent)
        comp.set_material(0, unreal.load_asset(NEBULA_MAT))
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale * 0.35))
        a.set_actor_label(f"Arena_Nebula_{i}")
        a.set_folder_path("Arena")
        a.tags = [ARENA_TAG]


ARENAS = {
    "L_Combat_AsteroidField": _asteroids,
    "L_Combat_PlanetEdge": _planet_edge,
    "L_Combat_Graveyard": _graveyard,
}


def build(name):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    path = MAPS + name
    les.load_level(SOURCE)  # never delete or copy over the open level
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path)
    unreal.EditorAssetLibrary.save_asset(path, False)  # a fresh copy must be on disk before it can be opened
    les.load_level(path)
    _clear_arena()
    ARENAS[name]()
    les.save_current_level()
    return path


def refresh_lantern_drift():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    les.load_level(SOURCE)
    _clear_arena()
    _lantern_nebula()
    les.save_current_level()
    return SOURCE


def build_all():
    built = [build(name) for name in ARENAS]
    built.append(refresh_lantern_drift())
    return built
