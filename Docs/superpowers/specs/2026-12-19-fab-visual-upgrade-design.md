# Fab visual upgrade — design (short)

## Intent
Make the vertical slice look like a real game when shown to people, using Fab assets, without
changing gameplay. Order: Lantern Drift battle → command screen (L_Command) → bridge. One branch
(`visual-upgrade-fab`), merged into `act-viii-iron-tithe` when all three are done.

## Goals
- Combat (L_Combat_LanternDrift): space skybox/nebula, beam + explosion/impact VFX for the
  Prismatic Stellar Beam, weapon fire and ship deaths, post-process tuned to the fleet palette.
- Command (L_Command): matching skybox behind SM_OmegaArch, ambient debris/dust VFX, lighting pass.
- Bridge: dress the bridge set with sci-fi kitbash/prop pieces (first from the `scifi_kitbash`
  pack already on disk), per docs/World/BRIDGE_SPEC.md.

## Non-goals / anti-goals
- No Fab ship hulls: the fleet and Tithe keep their own meshes (WORLD_BIBLE: one original
  family, no franchise silhouettes).
- No gameplay, data, narrative or C++ behaviour changes. Visual hooks only (e.g. pointing an
  existing VFX slot at a Niagara system).
- Failure even if it "works": warm colours on the fleet, a look that breaks the WORLD_BIBLE
  palettes, or a slice that no longer passes its checks.

## Constraints
- Free Fab listings install without asking; anything paid is named with its price and the user
  approves before purchase/install. Content plugins only if they have a UE 5.9 build.
- Imported packs live under their own top folder in /Game; only assets actually used are
  referenced from /Game/Aetheria. Unused bulk (e.g. TemplesOfCambodia) is not touched.
- Checks that must still pass after each area: validate_fleet, validate_combat_level (combat map
  open), validate_narrative, validate_star_chart, Aetheria.GameInstance.* tests, and a PIE smoke
  run of the area (combat: opens paused, beam fires, enemies die, report shows).
- CLAUDE.md rules: save before/after, stop PIE before creating assets, compile edited Blueprints.

## Approaches
1. **Environment + VFX first, per map (picked).** Biggest visible change for least risk; no
   hull or logic changes.
2. Replace hull meshes with Fab ships — rejected: breaks canon.
3. Full lighting/material overhaul of existing ships — deferred: higher effort, can follow.

## Left to the builder
Which specific Fab listings (search free first, judge against WORLD_BIBLE palettes), exact
post-process values, and actor placement, with a screenshot per area for the user to react to.
