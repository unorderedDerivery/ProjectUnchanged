# Elevator landing finish · 2026-11-25

Empty landings now start shut, open when their hall call button is used, and close after five empty seconds. The departure car remains shut. The doorway sensor reopens an idle closing door; reading the notice while inside holds the car open. Door-open/door-close controls remain available inside. The existing floor teleport, arrival chimes, double-chime retry and day-dependent seals are retained. Hall up/down buttons both call this landing; the cabin's existing destination panel still chooses the permitted journey.

The hall uses a 14.8 × 58 cm brushed-metal panel with physical arrow buttons and an amber floor display. The car keeps its existing geometry and materials except for the actual floor surface, which has a dedicated grey speckled finish. A shadow-casting 74 × 107 cm ceiling rect light supplies 8 cd, culled with distant floor actors and disabled when sealed. No additional paid generation.

Authoring: run `build_assets.py` with Blender 5.2, then `import_assets.py` in the Unreal editor. `geometry.py` and `source_car.blend` supply the previous approved car and geometry helpers. The import replaces only SM_LiftCar_D, creates three hall meshes and six dedicated materials, and validates material slots and bounds. Runtime code owns the numeral, button illumination and light component. Editor preview shows the same hall panel on floors 1 and 2.

Verification:
- Editor build and Live Coding succeeded; final full build recorded separately.
- ElevatorLandings, ElevatorRules, DoubleChimeRetry, Floor4Lamps: all passed.
- PIE: 15 checks passed, including floor 2 → 1 → 2, departure closure, unused east car remaining closed, occupied/blocked doorway holding, automatic closure and repeat calls.
- Actual keyboard E opened the selected west car; east remained shut.
- Screenshots in the review are actual PIE captures. Packaged/cooked build and a complete bot run were not run for this change.
- The existing autoplay floor-2 recording additions were preserved; Goto now aims at the hall call before entering a closed car.

Gameplay saves used for QA are restored from the pre-test backup after stopping PIE. No rule text or delivery conditions were changed.
