# Floor 3 — approved dark concept, 2026-11-25

Approved reference: `reference/floor3_A_dark_v2.png`. The illustration is a lighting/finish reference; the real H-shaped footprint and all gameplay clue locations remain intact.

- Isolated, weak ceiling-fluorescent pools and unlit intervals. No blanket corridor fill. Local manual exposure prevents eye adaptation lifting the dark gaps.
- Uses the approved keyed apartment doors, profiled skirting, ceiling trims and service cabinets from Floor02 without changing those shared assets. Floor03 owns its wall, ceiling, dry floor, door-paint and fluorescent materials.
- Working tube emission follows the same factor as its light during the real blackout. Broken fixtures are separate from the blackout event.
- Physical torn edges on detached records; 11 notes/pages are printed verbatim from `DT_UnchangedEvidence.json`. No clues, dates or judgement thresholds changed.
- The notice-board print follows `ResolveBoard`: normal on day 3, damaged on day 4. The directory uses the approved Floor02 finished sign, with only 3F and 301–309 labels changed. Its centered stair diagram, current-location callout and pictogram legend must stay unchanged.
- Rounded 70 × 100 cm mat preserves the existing hazard footprint. A `Wet` material parameter follows `IsMatWet`; the surrounding floor stays dry.

Rebuild: run `make_prints.py` and `make_directory.py` with Python/Pillow, then `build_details.py` with Blender 5.2. Run `import_assets.py`, followed by `import_directory.py`, in Unreal **outside PIE**. Imports write only `/Game/Unchanged/Art/Floor03`.

Source hooks: `UnchangedVillaFloorThree.cpp`; floor-3 branches in `UnchangedVilla.cpp` and `UnchangedInteractables.cpp`. No paid generation service was used for implementation.

## Directory correction — 2026-11-29

`reference/T_F3_DirectoryApproved.png` is the approved directory master. `make_directory.py` copies this reviewed image into the stable texture import path; it no longer redraws the rejected earlier schematic. Keep the existing `/Game/Unchanged/Art/Floor03/Textures/T_F3_Directory` asset path. This replacement changes the texture only.
