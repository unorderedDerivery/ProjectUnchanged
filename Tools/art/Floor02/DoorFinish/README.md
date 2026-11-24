# Door hardware and shared shoes — 2026-11-25

Apply these door assets after the original Floor02 builder. BoardFinish remains the source for the notice board and directory. Do not reapply the older Floor02 door meshes after this finish.

- Floor 2: mechanical knob and separate keyed auxiliary lock on all nine doors. Digital locks are intentionally excluded. Door dimensions and interaction boxes remain unchanged.
- Antique brass uses the reference-guided albedo in textures/, triplanar mapping, and vertex Wear. Existing paint/metal/dark slots remain connected to the existing engine materials.
- Door-gap light: the rectangle light and thin emissive aperture use the original IsDoorLit state. Other floors and rule timing are unchanged.
- Floors 1 and 2 share the LobbyC hall frame, leaves and cabin shell. Car placement, number of cars and elevator gameplay remain unchanged.
- split_shoes.py uses the existing paid GLB. Every source face and original UV is retained across two meshes. Both shoes point -X, have separate bottom-centre origins, and use the original Tripo material. No generation cost.
- Runtime pairs use left/right components; stray pickups use the right mesh with an invisible full-shoe hit target. Never replace these with the one-mesh pair; missing-shoe and reversal rules require independent parts.

Author in Blender with build_doors.py / split_shoes.py, then run the respective import script in the editor while PIE is stopped. The shoe assets live in /Game/Unchanged/Art/SharedProps/Meshes and the brass/door assets in /Game/Unchanged/Art/Floor02.

Verified: Editor C++ build, PIE appearance, and automation tests ProjectUnchanged.Art.SplitShoeInteraction, ProjectUnchanged.Delivery.Day2Rules, ProjectUnchanged.Delivery.LitDoorFloor3. The new regression checks day 5 and day 6 single-shoe visibility, pickup, wrong-door rejection, correct-door return and collision disablement after pickup. Packaged build not run.

Floor 2 follow-up: F2_203 no longer sets bHasShoes. Investigation text says the doorway is empty. Actor creation stays data-driven; the floor 4 shoe rules and independent meshes are unchanged. Verified in PIE: all nine F2 shoe actors hidden, nine F4 shoe actors preserved.
