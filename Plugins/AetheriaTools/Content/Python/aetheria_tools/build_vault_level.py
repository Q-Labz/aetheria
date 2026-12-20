"""Builds /Game/Aetheria/Maps/L_Surface_VaultOfRecords: the polar shaft of the Cinder Archive (planet-missions spec).

Editor-only level setup (bulk placement), run from the editor: rebuilds the level from scratch each time.
Layout, in uu, Z up, the core at the origin:
  - shaft wall: ash panels at r=2650, glass lattice strips and bands in front of them
  - spiral descent: pads every 45 degrees at r=2000, 400 uu lower each, landing (k=0, z=3600) to the fork (k=6, z=1200)
  - side areas: sealed niches behind the wall at pads 1 (up a ramp), 4 (a sentry) and 5 (coded door, cipher at pad 2)
  - fight route: the gallery hall inward from the fork (4 sentries), then a ramp down (toward -y) to the core floor
  - quiet route: narrow lattice walkways continuing the spiral (pads 7-9), 2 records, 1 patrol
  - core floor (z=0): the Vault core at the centre; the shuttle and a dormant 2-sentry ambush at (0,-1900)
"""

import math
import unreal

LEVEL = "/Game/Aetheria/Maps/L_Surface_VaultOfRecords"
MAT_DIR = "/Game/Aetheria/Materials/Surface"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
CUBE = "/Engine/BasicShapes/Cube"
CYL = "/Engine/BasicShapes/Cylinder"
CONE = "/Engine/BasicShapes/Cone"

R_WALK = 2000.0
R_WALL = 2650.0
TOP = 3600.0
DROP = 400.0
WALL_TOP = 4400.0


def srgb(hexstr, a=1.0):
    c = [int(hexstr[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    lin = [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]
    return unreal.LinearColor(lin[0], lin[1], lin[2], a)


# ---------------------------------------------------------------- materials

def _material(name):
    path = f"{MAT_DIR}/{name}"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
        return m
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())


def build_materials():
    P = unreal.MaterialProperty
    # ash: tinted, broken up by world-space noise so large surfaces do not read flat
    m = _material("M_SurfaceAsh")
    tint = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, -100)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", srgb("4E4640"))
    noise = MEL.create_material_expression(m, unreal.MaterialExpressionNoise, -900, 150)
    noise.set_editor_property("scale", 0.004)
    noise.set_editor_property("levels", 4)
    noise.set_editor_property("output_min", 0.7)
    noise.set_editor_property("output_max", 1.2)
    mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 0)
    MEL.connect_material_expressions(tint, "", mul, "A")
    MEL.connect_material_expressions(noise, "", mul, "B")
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 200)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.85)
    MEL.connect_material_property(mul, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", P.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, False)

    # glass lattice: cold, glossy, faintly self-lit so it reads in the dark shaft
    g = _material("M_SurfaceGlass")
    col = MEL.create_material_expression(g, unreal.MaterialExpressionVectorParameter, -700, -100)
    col.set_editor_property("parameter_name", "Glass")
    col.set_editor_property("default_value", srgb("9CC4D0"))
    glow = MEL.create_material_expression(g, unreal.MaterialExpressionScalarParameter, -700, 150)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.18)
    em = MEL.create_material_expression(g, unreal.MaterialExpressionMultiply, -400, 100)
    MEL.connect_material_expressions(col, "", em, "A")
    MEL.connect_material_expressions(glow, "", em, "B")
    k_rough = MEL.create_material_expression(g, unreal.MaterialExpressionConstant, -400, 250)
    k_rough.set_editor_property("r", 0.06)
    k_met = MEL.create_material_expression(g, unreal.MaterialExpressionConstant, -400, 330)
    k_met.set_editor_property("r", 0.3)
    MEL.connect_material_property(col, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(em, "", P.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(k_rough, "", P.MP_ROUGHNESS)
    MEL.connect_material_property(k_met, "", P.MP_METALLIC)
    MEL.recompile_material(g)
    EAL.save_loaded_asset(g, False)

    mats = {"glass": g}
    for key, hexc, rough_v in (("dark", "2A2624", 0.9), ("mid", "4E4640", 0.85), ("light", "8C8078", 0.75)):
        name = f"MI_Ash_{key.capitalize()}"
        path = f"{MAT_DIR}/{name}"
        mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, m)
        MEL.set_material_instance_vector_parameter_value(mi, "Tint", srgb(hexc))
        MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", rough_v)
        EAL.save_loaded_asset(mi, False)
        mats[key] = mi
    return mats


# ---------------------------------------------------------------- placement helpers

class Builder:
    def __init__(self, mats):
        self.eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.mats = mats
        self.meshes = {}
        self.count = 0

    def mesh(self, path):
        if path not in self.meshes:
            self.meshes[path] = EAL.load_asset(path)
        return self.meshes[path]

    def spawn(self, cls, loc, yaw=0.0, folder=None, label=None, pitch=0.0):
        a = self.eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
        if folder:
            a.set_folder_path(folder)
        if label:
            a.set_actor_label(label)
        self.count += 1
        return a

    def box(self, center, size, yaw=0.0, pitch=0.0, mat="mid", folder="Geometry", mesh=CUBE, label=None):
        a = self.spawn(unreal.StaticMeshActor, center, yaw, folder, label, pitch)
        c = a.static_mesh_component
        c.set_static_mesh(self.mesh(mesh))
        a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
        if mat:
            c.set_material(0, self.mats[mat])
        return a

    def pad(self, xy, top_z, radius, mat="mid", folder="Geometry/Pads", label=None):
        return self.box((xy[0], xy[1], top_z - 25.0), (radius * 2, radius * 2, 50.0), mat=mat, folder=folder, mesh=CYL, label=label)

    def walkway(self, a, b, width, mat="mid", folder="Geometry/Walkways", rails=True, trim=(0.0, 0.0)):
        """A straight sloped walkway from top-surface point a to b, with glass rails on both sides.
        trim: the radii of the pads at a and b. The walkway runs from edge to edge at the pads' heights, so it meets
        each pad flush (from centre to centre it would already have dropped below the upper pad's rim)."""
        hx, hy = b[0] - a[0], b[1] - a[1]
        h0 = math.hypot(hx, hy)
        ux, uy = hx / h0, hy / h0
        a = (a[0] + ux * trim[0], a[1] + uy * trim[0], a[2])
        b = (b[0] - ux * trim[1], b[1] - uy * trim[1], b[2])
        trim = (0.0, 0.0)
        dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        horiz = math.hypot(dx, dy)
        length = math.hypot(horiz, dz)
        yaw = math.degrees(math.atan2(dy, dx))
        pitch = math.degrees(math.atan2(dz, horiz))
        mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2)
        self.box((mid[0], mid[1], mid[2] - 25.0), (length + 60.0, width, 50.0), yaw, pitch, mat, folder)
        if rails:
            nx, ny = -dy / horiz, dx / horiz
            f0, f1 = trim[0] / horiz, 1.0 - trim[1] / horiz
            ra = (a[0] + dx * f0, a[1] + dy * f0, a[2] + dz * f0)
            rb = (a[0] + dx * f1, a[1] + dy * f1, a[2] + dz * f1)
            rmid = ((ra[0] + rb[0]) / 2, (ra[1] + rb[1]) / 2, (ra[2] + rb[2]) / 2)
            rlen = length * (f1 - f0)
            for side in (-1, 1):
                off = side * (width / 2 - 4)
                # two thin glass bars, waist and hand height: a rail that keeps the Captain on the walkway
                for h in (50.0, 100.0):
                    self.box((rmid[0] + nx * off, rmid[1] + ny * off, rmid[2] + h), (rlen, 6.0, 6.0), yaw, pitch, "glass", folder)
                # an invisible wall under them so the Captain cannot slip between the bars
                wall = self.box((rmid[0] + nx * off, rmid[1] + ny * off, rmid[2] + 60.0), (rlen, 4.0, 120.0), yaw, pitch, None, folder)
                wall.set_actor_hidden_in_game(True)
                wall.static_mesh_component.set_editor_property("visible", False)


def polar(r, deg, z=0.0):
    t = math.radians(deg)
    return (r * math.cos(t), r * math.sin(t), z)


def pad_point(k):
    """Spiral pad k: 45 degrees clockwise per step from the landing at 90 degrees, 400 uu lower each"""
    return polar(R_WALK, 90.0 - 45.0 * k, TOP - DROP * k)


# ---------------------------------------------------------------- the level

def build():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        les.load_level(LEVEL)
    else:
        les.new_level(LEVEL)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.WorldSettings):
            eas.destroy_actor(a)

    mats = build_materials()
    B = Builder(mats)
    cls = lambda p: unreal.load_class(None, p)
    SENTRY = cls("/Game/Aetheria/Surface/BP_ArchiveSentry.BP_ArchiveSentry_C")
    SHARD = cls("/Game/Aetheria/Surface/BP_RecordShard.BP_RecordShard_C")
    DIRECTOR = cls("/Game/Aetheria/Surface/BP_MissionDirector.BP_MissionDirector_C")
    TRIGGER = unreal.AetheriaMissionTrigger
    DOOR = unreal.AetheriaMissionDoor
    USE = unreal.AetheriaMissionInteractable
    S = unreal.E_Speaker
    Beat = unreal.E_MissionBeat
    Act = unreal.E_MissionTriggerAction

    sentries = []
    records = []

    def target(loc, label, yaw=0.0):
        return B.spawn(unreal.TargetPoint, loc, yaw, "Mission/Points", label)

    def sentry(loc, yaw=0.0, label=None, dormant=False, patrol=None, cover=None):
        s = B.spawn(SENTRY, (loc[0], loc[1], loc[2] + 100.0), yaw, "Mission/Sentries", label)
        s.set_editor_property("dormant", dormant)
        if patrol:
            s.set_editor_property("patrol", True)
            s.set_editor_property("patrol_points", patrol)
        if cover:
            s.set_editor_property("cover_points", cover)
        sentries.append(s)
        return s

    def record(loc, rid, title, speaker, line, optional=False):
        a = B.spawn(SHARD, loc, 0.0, "Mission/Records", f"Record_{rid}")
        comp = a.get_component_by_class(unreal.AetheriaScanTargetComponent)
        comp.set_editor_property("record_id", rid)
        comp.set_editor_property("title", title)
        comp.set_editor_property("comm_line", line)
        comp.set_editor_property("speaker", speaker)
        comp.set_editor_property("optional", optional)
        records.append(rid)
        return a

    def trigger(loc, extent, action, beat=None, speaker=S.VEX_AI, line="", label=None, point=None, door=None, yaw=0.0):
        t = B.spawn(TRIGGER, loc, yaw, "Mission/Triggers", label)
        t.box.set_box_extent(unreal.Vector(*extent))
        t.set_editor_property("action", action)
        if beat is not None:
            t.set_editor_property("beat", beat)
        t.set_editor_property("speaker", speaker)
        t.set_editor_property("comm_line", line)
        if point:
            t.set_editor_property("checkpoint_point", point)
        if door:
            t.set_editor_property("seal_door", door)
        return t

    # ---- core floor and shaft wall
    B.box((0, 0, -50), (5600, 5600, 100), mat="mid", folder="Geometry/Shaft", mesh=CYL, label="CoreFloor")
    chamber_cuts = []  # (angle, z_from, z_to) gaps left in the wall for the side niches

    # ---- the spiral (pads 0..6), descent records, side niches
    pads = [pad_point(k) for k in range(10)]
    for k in range(7):
        B.pad(pads[k][:2], pads[k][2], 600 if k in (0, 6) else 320, label=f"Pad_{k}")
    pad_r = lambda k: 600 if k in (0, 6) else 320
    for k in range(6):
        B.walkway(pads[k], pads[k + 1], 400, trim=(pad_r(k), pad_r(k + 1)))

    def niche(k, rise, label):
        """A room behind the wall off pad k, floor rise uu above the pad, reached by a bridge (a ramp if rise)"""
        ang = 90.0 - 45.0 * k
        z0 = pads[k][2]
        floor = z0 + rise
        B.walkway(polar(2000, ang, z0), polar(2700, ang, floor), 300, folder=f"Geometry/{label}", trim=(320, 0))
        c = polar(3050, ang, floor)
        B.box((c[0], c[1], floor - 25), (700, 700, 50), ang, mat="mid", folder=f"Geometry/{label}")
        B.box((polar(3410, ang)[0], polar(3410, ang)[1], floor + 200), (20, 700, 450), ang, mat="dark", folder=f"Geometry/{label}")
        for side in (-1, 1):
            p = polar(3050, ang + side * 6.6, floor + 200)
            B.box(p, (700, 20, 450), ang, mat="dark", folder=f"Geometry/{label}")
        B.box((c[0], c[1], floor + 430), (760, 760, 20), ang, mat="dark", folder=f"Geometry/{label}")
        lamp = B.spawn(unreal.PointLight, (c[0], c[1], floor + 330), 0.0, f"Lighting/{label}")
        lamp.light_component.set_editor_property("intensity", 4000.0)
        lamp.light_component.set_editor_property("attenuation_radius", 900.0)
        lamp.light_component.set_editor_property("light_color", unreal.Color(r=200, g=225, b=255, a=255))
        chamber_cuts.append((ang, floor - 60, floor + 460))
        return ang, floor, c

    # pad 1: the upper niche, up a short ramp
    _, fa, ca = niche(1, 200, "Niche_Upper")
    record((ca[0], ca[1], fa), "R_UpperGallery", "Upper niche: a survey team's log", S.LYRA,
           "The survey team's log, Captain. They reached the fork and turned back.", True)
    # pad 4: a sentry holds this niche
    angb, fb, cb = niche(4, 0, "Niche_Sentry")
    record(polar(3250, angb, fb), "R_SentryNiche", "Sentry niche: standing orders", S.VEX_AI,
           "Standing orders for the sentries, Captain. Hold the gallery; spare the lattice.", True)
    sentry(polar(3150, angb + 3, fb), angb + 180, "Sentry_Niche")
    # pad 5: a sealed niche; the cipher at pad 2 opens it
    angc, fc, cc = niche(5, 0, "Niche_Sealed")
    record((cc[0], cc[1], fc), "R_SealedAlcove", "Sealed niche: the oldest entry", S.VEX_AI,
           "The oldest entry in the shaft, Captain. It predates the Arch itself.", True)
    door_c = B.spawn(DOOR, polar(2720, angc, fc + 175), angc, "Mission/Doors", "Door_SealedNiche")
    door_c.set_actor_scale3d(unreal.Vector(0.2, 3.2, 3.5))
    door_c.set_editor_property("starts_open", False)
    door_c.set_editor_property("open_on_record", "R_ShaftCode")
    door_c.panel.set_material(0, mats["glass"])

    # descent records
    def beside(k, deg_off=0.0, r=R_WALK - 230):
        p = pads[k]
        return polar(r, 90.0 - 45.0 * k + deg_off, p[2])
    record(beside(1), "R_Inscription", "Severant inscription: the Archive's charter", S.VEX_AI,
           "An inscription in Severant script, Captain. The Archive was raised to keep what the Arch would not.")
    record(beside(2), "R_ShaftCode", "Lattice cipher: a maintenance seal", S.VEX_AI,
           "A maintenance cipher, Captain. It should open a sealed niche lower in the shaft.")
    record(beside(3), "R_SurveyDrone", "A survey drone, long dead", S.LYRA,
           "A survey drone, Captain. Coalition pattern. Someone came down here before us.")
    record(beside(5, 0, R_WALK - 220), "R_LatticeNode", "Lattice node: shaft telemetry", S.VEX_AI,
           "The lattice is still logging, Captain. The sentries report to the core on a fixed interval.")

    # ---- shaft wall: ash panels in 500 uu courses, glass strips and bands in front
    for i in range(24):
        ang = i * 15.0
        for seg in range(9):
            z0, z1 = seg * 500.0, seg * 500.0 + 500.0
            if any(abs(((ang - ca_) + 180) % 360 - 180) < 1 and z0 < hi and z1 > lo for ca_, lo, hi in chamber_cuts):
                continue
            p = polar(R_WALL, ang, (z0 + z1) / 2)
            B.box(p, (100, 715, 500), ang, mat="dark" if seg % 2 else "mid", folder="Geometry/Shaft/Wall")
            if seg % 2 == 1:
                q = polar(R_WALL - 70, ang, z1 - 20)
                B.box(q, (12, 700, 24), ang, mat="glass", folder="Geometry/Shaft/Lattice")
        s = polar(R_WALL - 75, ang + 7.5, WALL_TOP / 2)
        B.box(s, (30, 30, WALL_TOP), ang + 7.5, mat="glass", folder="Geometry/Shaft/Lattice")

    # ---- the fork (pad 6), both routes
    fork = pads[6]
    cp_fork = target((fork[0] + 150, fork[1], fork[2] + 100), "CP_Fork")
    # both advisers speak as the Captain steps onto the fork pad (the HUD queues the second line),
    # well before either route's lock point
    trigger((fork[0], fork[1], fork[2] + 150), (560, 560, 200), Act.CHECKPOINT, Beat.FORK, S.VEX_AI,
            "The gallery ahead is held by four sentries, Captain. It is the faster way down.", "Trigger_Fork", point=cp_fork)
    trigger((fork[0], fork[1], fork[2] + 150), (560, 560, 200), Act.COMM_ONLY, None, S.LYRA,
            "The maintenance lattice to the left is longer and quiet, with one patrol. Your call, Captain.", "Trigger_ForkAdvice")

    # fight: the gallery hall inward along +x, then a ramp down to the core floor
    gz = fork[2]
    B.box((-1000, 0, gz - 25), (1100, 900, 50), mat="mid", folder="Geometry/Gallery", label="GalleryFloor")
    # side walls; the -y one stops short of the ramp down at the far end
    B.box((-1000, 456, gz + 160), (1100, 12, 320), mat="glass", folder="Geometry/Gallery")
    B.box((-1160, -456, gz + 160), (780, 12, 320), mat="glass", folder="Geometry/Gallery")
    covers = []
    for x in (-1150, -800):
        for side in (-1, 1):
            B.box((x, side * 220, gz + 150), (120, 120, 300), mat="light", folder="Geometry/Gallery")
            covers.append(target((x + 120, side * 220, gz + 100), f"Cover_{x}_{side}"))
    door_f = B.spawn(DOOR, (-1500, 0, gz + 175), 0.0, "Mission/Doors", "Door_Gallery")
    door_f.set_actor_scale3d(unreal.Vector(0.2, 9.0, 3.5))
    door_f.panel.set_material(0, mats["glass"])
    cp_f = target((-1300, 0, gz + 100), "CP_Gallery")
    trigger((-1330, 0, gz + 150), (60, 430, 200), Act.LOCK_FOUGHT, None, S.LYRA,
            "Gallery door sealed behind us, Captain. We go through.", "Trigger_LockFought", point=cp_f, door=door_f)
    for x, y in ((-650, -250), (-650, 250), (-480, -120), (-480, 120)):
        sentry((x, y, gz), 180.0, f"Sentry_Gallery_{x}_{y}", cover=covers)
    # down toward -y: the spiral overhead on that side is some fifteen metres up (on +y the lattice crosses too low)
    B.walkway((-500, -450, gz), (-500, -2300, 0), 420, folder="Geometry/Gallery")

    # quiet: narrow lattice walkways continue the spiral (pads 7..9) down to the core floor
    for k in (7, 8):
        B.pad(pads[k][:2], pads[k][2], 220, mat="light", label=f"Pad_{k}")
    lattice_r = {6: 600, 7: 220, 8: 220, 9: 0}
    for k in (6, 7, 8):
        B.walkway(pads[k], pads[k + 1], 220, mat="light", folder="Geometry/Lattice", trim=(lattice_r[k], lattice_r[k + 1]))
    # the lattice door and lock sit on the first lattice walkway, just past the fork pad's edge
    p6, p7 = pads[6], pads[7]
    chord = math.hypot(p7[0] - p6[0], p7[1] - p6[1])
    f_top, f_bot = 600.0 / chord, 1.0 - 220.0 / chord
    def on_lattice(f):
        z = p6[2] - (p7[2] - p6[2]) * -1 * max(0.0, (f - f_top)) / (f_bot - f_top)
        return (p6[0] + (p7[0] - p6[0]) * f, p6[1] + (p7[1] - p6[1]) * f, z)
    lattice_yaw = math.degrees(math.atan2(p7[1] - p6[1], p7[0] - p6[0]))
    dq = on_lattice(f_top + 0.06)
    door_q = B.spawn(DOOR, (dq[0], dq[1], dq[2] + 175), lattice_yaw, "Mission/Doors", "Door_Lattice")
    door_q.set_actor_scale3d(unreal.Vector(0.2, 2.6, 3.5))
    door_q.panel.set_material(0, mats["glass"])
    # the lock sits well past the door, aligned with the walkway, so the door only seals once the Captain is through
    q = on_lattice(min(f_top + 0.30, f_bot - 0.08))
    cp_q = target((q[0], q[1], q[2] + 100), "CP_Lattice")
    trigger((q[0], q[1], q[2] + 150), (80, 160, 200), Act.LOCK_QUIET, None, S.VEX_AI,
            "Lattice door sealed behind us, Captain. Keep to the shadows.", "Trigger_LockQuiet", point=cp_q, door=door_q,
            yaw=lattice_yaw)
    record(polar(R_WALK - 150, 90 - 45 * 7, pads[7][2]), "R_Maintenance1", "Maintenance lattice: the sentry rota", S.VEX_AI,
           "The sentry rota, Captain. One patrol on this lattice, on a fixed circuit.")
    record(polar(R_WALK - 150, 90 - 45 * 8, pads[8][2]), "R_Maintenance2", "Maintenance lattice: core access", S.LYRA,
           "Core access log, Captain. The last entry is ours.")
    pp = [target((pads[k][0], pads[k][1], pads[k][2] + 100), f"Patrol_{k}") for k in (7, 8)]
    patrol = sentry(pads[8], 0.0, "Sentry_Patrol", patrol=pp)

    # ---- the core floor: the Vault core, the shuttle, the ambush
    for k, loc in (("Gallery", (-500, -2150, 150)), ("Lattice", (pads[9][0], pads[9][1], 150))):
        trigger(loc, (300, 300, 200), Act.COMM_ONLY, Beat.CORE, S.VEX_AI,
                "The Vault core, Captain. Retrieve the record.", f"Trigger_Core_{k}")
    B.pad((0, 0), 60, 500, mat="light", folder="Geometry/Core", label="CoreDais")
    cp_core = target((0, -700, 160), "CP_Core")
    for i in range(6):
        pl = polar(720, i * 60, 360)
        B.box(pl, (60, 60, 600), i * 60, mat="glass", folder="Geometry/Core")
    core = B.spawn(USE, (0, 0, 60), 0.0, "Mission/Core", "VaultCore")
    core.body.set_static_mesh(B.mesh(CONE))
    core.set_actor_scale3d(unreal.Vector(2.4, 2.4, 5.0))
    if EAL.does_asset_exist("/Game/Aetheria/Materials/M_Crystal"):
        core.body.set_material(0, EAL.load_asset("/Game/Aetheria/Materials/M_Crystal"))
    core.set_editor_property("interaction", unreal.E_MissionInteraction.RETRIEVE_CORE)
    core.set_editor_property("checkpoint_point", cp_core)
    core.set_editor_property("speaker", S.VEX_AI)
    core.set_editor_property("comm_line", "Record secured, Captain. The shuttle is coming down the shaft to us.")
    core_light = B.spawn(unreal.PointLight, (0, 0, 500), 0.0, "Lighting/Core")
    core_light.light_component.set_editor_property("intensity", 6000.0)
    core_light.light_component.set_editor_property("attenuation_radius", 2500.0)
    core_light.light_component.set_editor_property("light_color", unreal.Color(r=170, g=215, b=255, a=255))

    shuttle_mesh = None
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for a in reg.get_assets_by_path("/Game/Aetheria/Meshes", recursive=True):
        n = str(a.asset_name)
        if str(a.asset_class_path.asset_name) == "StaticMesh" and ("Corsair" in n or "Interceptor" in n):
            shuttle_mesh = str(a.package_name)
            break
    # the shuttle (scenery, fleet-scale mesh scaled to a landing craft) and its boarding console (what E uses)
    def shuttle_at(loc, yaw, label):
        if shuttle_mesh:
            sh = B.box(loc, (100, 100, 100), yaw, mat=None, folder="Mission/Shuttle", mesh=shuttle_mesh, label=label)
            sh.set_actor_scale3d(unreal.Vector(6.0, 6.0, 6.0))
        else:
            sh = B.box(loc, (500, 1000, 250), yaw, mat="light", folder="Mission/Shuttle", label=label)
        return sh
    shuttle_at((300, -1980, 260), 90.0, "Shuttle")
    shuttle_at((-520, 1640, TOP + 160), 0.0, "Shuttle_Landed")
    console = B.spawn(USE, (300, -1450, 50), 0.0, "Mission/Shuttle", "ShuttleConsole")
    console.body.set_static_mesh(B.mesh(CYL))
    console.set_actor_scale3d(unreal.Vector(0.8, 0.8, 1.0))
    console.body.set_material(0, mats["glass"])
    console.set_editor_property("interaction", unreal.E_MissionInteraction.EXTRACT)
    ambush = [sentry((x, -1350, 0), 90.0, f"Sentry_Ambush_{x}", dormant=True) for x in (-1150, 700)]
    core.set_editor_property("ambush_sentries", ambush)
    core.set_editor_property("quiet_patrols", [patrol])

    # ---- landing: start, first beat
    land = pads[0]
    start = target((land[0], land[1], land[2] + 100), "CP_Landing", -22.5)
    B.spawn(unreal.PlayerStart, (land[0], land[1], land[2] + 100), -22.5, "Mission", "PlayerStart")
    trigger(polar(R_WALK, 75, TOP - 60 + 150), (250, 250, 200), Act.COMM_ONLY, Beat.DESCENT, S.VEX_AI,
            "Landing party is down, Captain. The shaft descends some forty metres to the Vault core.", "Trigger_Descent")

    # ---- the director
    d = B.spawn(DIRECTOR, (0, 0, TOP + 400), 0.0, "Mission", "MissionDirector")
    d.set_editor_property("mission_id", "VaultOfRecords")
    d.set_editor_property("start_checkpoint", start)
    d.set_editor_property("sentries", sentries)
    d.set_editor_property("objectives", {
        Beat.LANDING: "Descend the shaft. Scan records in the lattice [E].",
        Beat.DESCENT: "Descend to the fork. Optional: sealed niches in the shaft wall.",
        Beat.FORK: "Choose a route: the sentry gallery, or the maintenance lattice.",
        Beat.CORE: "Retrieve the record at the Vault core.",
        Beat.EXTRACTION: "Return to the shuttle.",
    })

    # ---- light, fog, post
    sun = B.spawn(unreal.DirectionalLight, (0, 0, 6000), 0.0, "Lighting", "Moon", pitch=-72.0)
    sun.light_component.set_editor_property("intensity", 0.6)
    sun.light_component.set_editor_property("light_color", unreal.Color(r=190, g=210, b=255, a=255))
    shaft = B.spawn(unreal.SpotLight, (0, 0, WALL_TOP + 300), 0.0, "Lighting", "ShaftLight", pitch=-90.0)
    sl = shaft.light_component
    sl.set_editor_property("intensity", 15000.0)
    sl.set_editor_property("attenuation_radius", 9000.0)
    sl.set_editor_property("outer_cone_angle", 34.0)
    sl.set_editor_property("inner_cone_angle", 10.0)
    sl.set_editor_property("use_temperature", True)
    sl.set_editor_property("temperature", 8500.0)
    sl.set_editor_property("volumetric_scattering_intensity", 2.0)
    sky = B.spawn(unreal.SkyLight, (0, 0, 5000), 0.0, "Lighting", "SkyLight")
    sky.light_component.set_editor_property("intensity", 0.4)
    sky.light_component.set_editor_property("real_time_capture", True)
    B.spawn(unreal.SkyAtmosphere, (0, 0, 0), 0.0, "Lighting", "SkyAtmosphere")
    fog = B.spawn(unreal.ExponentialHeightFog, (0, 0, 0), 0.0, "Lighting", "ShaftFog")
    fc_ = fog.component
    fc_.set_editor_property("fog_density", 0.012)
    fc_.set_editor_property("fog_height_falloff", 0.05)
    fc_.set_editor_property("enable_volumetric_fog", True)
    fc_.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.03, 0.035, 0.045, 1))
    ppv = B.spawn(unreal.PostProcessVolume, (0, 0, 2000), 0.0, "Lighting", "PostProcess")
    ppv.set_editor_property("unbound", True)
    st = ppv.get_editor_property("settings")
    for prop, val in (("bloom_intensity", 0.9), ("vignette_intensity", 0.55), ("film_grain_intensity", 0.12),
                      ("white_temp", 7200.0), ("auto_exposure_bias", 0.0), ("scene_fringe_intensity", 0.4),
                      ("auto_exposure_min_brightness", 0.0), ("auto_exposure_max_brightness", 3.0)):
        st.set_editor_property(f"override_{prop}", True)
        st.set_editor_property(prop, val)
    ppv.set_editor_property("settings", st)

    nav = B.spawn(unreal.NavMeshBoundsVolume, (0, 0, 2000), 0.0, "Mission", "NavBounds")
    nav.set_actor_scale3d(unreal.Vector(36, 36, 24))

    ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
    ws.set_editor_property("default_game_mode", unreal.load_class(None, "/Game/Aetheria/Surface/BP_SurfaceGameMode.BP_SurfaceGameMode_C"))
    les.save_current_level()
    return {"actors": B.count, "records": records, "sentries": len(sentries), "shuttle_mesh": shuttle_mesh}


if __name__ == "__main__":
    print(build())
