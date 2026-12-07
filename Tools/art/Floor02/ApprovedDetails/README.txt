Floor 2 approved details (2026-11-24)

Use build.py in Blender and import_assets.py in Unreal Python to rebuild these additions.
The parent geometry.py supplies shared centimetre authoring helpers.
T_F2_DirectoryRotated.png is the approved 2F print used by both the wall and tablet.
The central stair is centered schematically, approximately 1 m from its world position.
Keep T_F2_DirectoryApproved.png as the original source used by the 9F print generator.
The world mesh samples its paper region; Slate uses the full image, aspect-preserved.

Mesh origins: cabinet centre at wall surface (+X faces corridor), directory centre.
Cabinet box 36 x 48 cm; full conduit assembly 110 cm tall; depth 8.25 cm.
Directory outer frame 76 x 60.63 cm, depth 2.8 cm.

FBX import MUST enable convert_scene_unit, including the existing asset_import_data
on reimport. The generic MCP FBX importer defaults this to false and produces 1/100 scale.
import_assets.py enforces and verifies the correct dimensions.

Floor 2 uses the already-imported original asset:
/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_19_shoe_pair
Keep its original material. The 203 pair is stationary and intact; F4 rules are unchanged.
Do not regenerate the Tripo shoe or replace it with the older SM_F2_Shoe placeholder.
The older build_assets.py only regenerates legacy SM_F2_MapFrame, not the active SM_F2_MapApproved.

No plants. No paid generations. Current sign schematic does not move the multi-floor stair shaft.
