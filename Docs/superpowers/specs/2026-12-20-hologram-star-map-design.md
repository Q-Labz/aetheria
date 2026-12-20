# Hologram star map — design

Date: 2026-12-20 · Branch: `star-map-hologram` (cut from `start-menu-saving`; retarget once PR #16 merges)

## Intent

The star map is where the player spends the most time between story beats, and today it is the least
cinematic screen in the game: grey rectangular buttons on a dark panel covering 70% of the screen, straight
grey lines, and a 0.6 s white flash for a leap. The user asked for it to be "more detailed, more sci-fi
animations and immersiveness", and chose the 3D hologram over a richer flat overlay. Success: plotting a leap
feels like standing at the bridge holotable over a living chart, and nothing about leap rules changes.

## Goals

- The chart is a 3D hologram standing over the bridge holotable (`Bridge_Holotable`, L_Command, around
  (-3350, 0, 0)), seen through its own camera. The left 70% panel is gone; the right decision panel stays.
- Every star of the current act is its own small glowing hologram, placed from `FS_StarNode::MapPos`,
  coloured by `Encounter`: cool cyan for none/neutral, amber for hazards, red for hostile threats (the chart
  is not a fleet ship, so the no-warm-colours rule does not apply to markers of danger).
  Each has a floating name label that faces the camera.
- The current star has a slow pulsing ring. Hovering a star brightens it and plays a soft chirp.
- Routes are thin light beams. Charted routes glow cyan with light pulses travelling along them; uncharted
  routes are faint and flicker.
- Selecting a star eases the camera toward it and shows a ring around it that fills to the projected
  instability (the same number the right panel already computes), turning red when the leap would rupture.
- The leap is a sequence of about 1.5 s: a charge sound builds, the hologram folds toward the destination,
  the screen streaks, then the existing leap flow continues (toast, encounter, scene).
- The right panel is restyled: thin frame lines, a short slide-in when the map opens, and number readouts
  that tick to their new values.
- Ambient life: faint drifting particles and a slow scanline over the hologram; the whole chart turns very
  slowly when nothing is selected.

## Non-goals

- No change to leap rules, costs, ruptures, encounters, councils, supply orders or which buttons exist.
- No new stars or routes; the data tables are untouched.
- No gamepad support (no other screen has it). Mouse picks stars; the existing keyboard focus on the right
  panel stays.

## Anti-goals

- A chart that is pretty but harder to read than today: names, current star, charted routes and the
  rupture warning must be at least as legible.
- Any change to what a leap does, or a leap that can be triggered twice by clicking during the sequence.
- Motion that never settles: when nothing is happening, only slow ambient movement.

## Approaches considered

1. **3D hologram on the holotable** (chosen by the user). Stars, labels and beams are components of one new
   actor built from the act's tables at runtime; its own cine camera frames the chart. Most immersive; adds
   one C++ actor class, so the editor restarts once.
2. **Richer flat overlay.** Same UMG chart with animated icons, travelling route light and a better leap
   effect. Cheaper and no restart, but still sits in front of the bridge rather than in it — rejected by the
   user's pick.
3. **Pre-built hologram per act in the level.** Hand-placed meshes per act. Rejected: ten acts of
   hand-placement, and it drifts from the data tables.

## How it fits the existing code

- `UAetheriaStarMap` keeps all decisions and logic (`SelectNode`, `Refresh`, `HandleLeap`, projections).
  Its left map canvas and 2D node buttons are hidden; selection now arrives from the hologram.
- New `AAetheriaStarChartHolo` (C++, `Source/Aetheria`), one instance placed over the holotable in L_Command:
  - `Rebuild()` reads `GI->GetStarNodes()` / `GetLeapRoutes()` and spawns one node mesh, label and ring per
    star and one beam per route; `MapPos` maps onto a disc of configurable radius above the table.
  - `SetSelected(FName)`, `SetCurrent(FName)`, `SetProjectedInstability(float, bool bRupture)`,
    `PlayLeap(FName Destination, float Duration)` drive the visuals; it broadcasts `OnStarClicked(FName)` and
    `OnStarHovered(FName)`.
  - Owns the chart camera; the command controller views through it when the star map shows (instead of
    `Shot_Chart`) and hands back to the director's shots afterwards.
- `AAetheriaCommandController::ShowStarMap` finds the hologram, enables click events, and wires it to the map
  widget. The leap's existing logic runs unchanged; the hologram's sequence plays alongside it, and the
  existing `bBusy` guard blocks input until it finishes.
- One hologram material `M_Hologram` (emissive, additive, fresnel edge, scanline, time pulse) with
  instances per colour, and a beam material with a panning pulse.

## Fab

Free Fab packs only, installed without asking; anything paid is brought to the user with its price first.
Look for hologram/sci-fi UI materials and ambient particle systems; reuse the Sci-Fi UI SFX pack already in
the project for hover and select chirps.

## Constraints

- C++ only in `Source/Aetheria`; all new headers land together so the editor restarts once.
- Every act's tables must build a valid chart; `validate_star_chart` stays clean.
- Commit only the Fab files actually referenced.

## Left to the builder

Exact radius and height of the chart over the table, label font size, beam thickness, timing curves, particle
density, and how the 3D click is traced (component click events or a line trace from the cursor), as long as
legibility holds and clicks are reliable.

## Tests

- `Aetheria.StarChart.Build`: for each act with data, the hologram makes one node per star row and one beam
  per distinct route pair, and the current star carries the ring.
- `Aetheria.StarChart.Select`: selecting a star raises `SetSelected`, and a leap during the sequence is
  ignored (no double leap).
- PIE: open the star map in Act VI and Act VII, screenshot; select, leap, confirm the encounter flow is
  unchanged.
