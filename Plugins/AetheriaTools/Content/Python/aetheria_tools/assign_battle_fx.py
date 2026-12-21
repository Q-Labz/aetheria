"""Assigns the battle effects (epic battles plan, Task 7) to every ship Blueprint and creates CS_Impact.

Editor-only asset setup. The fleet (E_Faction Player) gets cool effects only: crystal-glass hull hits, grey smoke and
the colourless shockwave, never fire. Everyone else burns. Squadrons (one actor for many hulls) get no engine trail.
Re-running overwrites the same fields.

    from aetheria_tools import assign_battle_fx as fx; fx.assign_all()
"""

import unreal

SHIPS = "/Game/Aetheria/Ships"
SHAKE = "/Game/Aetheria/Combat/CS_Impact"

TRAIL = "/Game/NiagaraExamples/FX_Weapons/Trails/NS_SimpleRibbonTrail"
SHOCKWAVE = "/Game/ShockwaveDistortion/NiagaraSystem/NS_ShockWave"
FLEET = {
    "hit_fx": "/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Glass",
    "shield_hit_fx": "/Game/FreeStylizedLaserBeamVFX/VFX/Hit/NS_Hit_02",
    "damage_smoke_fx": "/Game/NiagaraExamples/FX_Smoke/NS_Smoke_Plume",
}
HOSTILE = {
    "hit_fx": "/Game/NiagaraExamples/FX_Sparks/NS_Spark_Burst",
    "shield_hit_fx": "/Game/FreeStylizedLaserBeamVFX/VFX/Hit/NS_Hit_01",
    "damage_smoke_fx": "/Game/Fire_EXP_Vol01_Free/Niagara/Fire/Loop/NS_Sub_FireMid_Loop_001",
}
HOSTILE_DEATH = {False: "/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02",
                 True: "/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Large_001_01"}


def impact_shake():
    """CS_Impact: a short, sharp Perlin shake."""
    if not unreal.EditorAssetLibrary.does_asset_exist(SHAKE):
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", unreal.CameraShakeBase)
        unreal.AssetToolsHelpers.get_asset_tools().create_asset("CS_Impact", "/Game/Aetheria/Combat", unreal.Blueprint, factory)
    bp = unreal.load_asset(SHAKE)
    cdo = unreal.get_default_object(bp.generated_class())
    pattern = unreal.new_object(unreal.PerlinNoiseCameraShakePattern, outer=cdo)
    pattern.set_editor_property("duration", 0.45)
    pattern.set_editor_property("blend_in_time", 0.02)
    pattern.set_editor_property("blend_out_time", 0.3)
    for axis, amp, freq in (("x", 22.0, 18.0), ("y", 22.0, 18.0), ("z", 14.0, 15.0)):
        p = unreal.PerlinNoiseShaker()
        p.set_editor_property("amplitude", amp)
        p.set_editor_property("frequency", freq)
        pattern.set_editor_property(axis, p)
    for axis, amp, freq in (("pitch", 0.6, 12.0), ("yaw", 0.6, 12.0), ("roll", 1.2, 9.0)):
        p = unreal.PerlinNoiseShaker()
        p.set_editor_property("amplitude", amp)
        p.set_editor_property("frequency", freq)
        pattern.set_editor_property(axis, p)
    cdo.set_editor_property("root_shake_pattern", pattern)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
    return bp.generated_class()


def _ship_blueprints():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(SHIPS, recursive=True):
        if str(data.asset_class_path.asset_name) != "Blueprint":
            continue
        bp = unreal.load_asset(str(data.package_name))
        cls = bp.generated_class() if bp else None
        if cls and unreal.MathLibrary.class_is_child_of(cls, unreal.AetheriaShipBase):
            yield bp, cls


def assign_all():
    shake = impact_shake()
    done = {}
    for bp, cls in _ship_blueprints():
        cdo = unreal.get_default_object(cls)
        fleet = cdo.get_editor_property("faction") == unreal.E_Faction.PLAYER
        capital = bool(cdo.get_editor_property("capital_ship"))
        squadron = unreal.MathLibrary.class_is_child_of(cls, unreal.AetheriaPhantomSquadron) or "Squadron" in cls.get_name()
        for prop, path in (FLEET if fleet else HOSTILE).items():
            cdo.set_editor_property(prop, unreal.load_asset(path))
        if not fleet:
            cdo.set_editor_property("death_fx", unreal.load_asset(HOSTILE_DEATH[capital]))
        cdo.set_editor_property("engine_trail_fx", None if squadron else unreal.load_asset(TRAIL))
        cdo.set_editor_property("shockwave_fx", unreal.load_asset(SHOCKWAVE) if capital else None)
        cdo.set_editor_property("impact_shake", shake)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
        done[bp.get_name()] = ("fleet" if fleet else "hostile") + (" capital" if capital else "") + (" squadron" if squadron else "")
    return done
