# Builds the dust that drifts in the air on the dusty floors: a material that is a small soft speck, lit only by the
# lamps it passes (it gives no light of its own, so it shows in a lamp's pool and is gone in the dark), then
# /Game/Unchanged/FX/NS_FloorDust from the engine's HangingParticulates emitter drawn with it.
# Editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended
import unreal

DEST = "/Game/Unchanged/FX"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

def make(MAT, SYSTEM, speck, glow, colour=(1.0, 0.96, 0.9), strength_of=1.0, fall=0.0):
    path = DEST + "/" + MAT
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = tools.create_asset(MAT, DEST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property("used_with_niagara_sprites", True)

    # a speck in the middle of the sprite, an eighth of its width, soft at the edge
    grad = lib.create_material_expression(mat, unreal.MaterialExpressionMaterialFunctionCall, -700, 100)
    grad.set_editor_property("material_function", unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions01/Gradient/RadialGradientExponential"))
    radius = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 160)
    radius.set_editor_property("r", speck)
    lib.connect_material_expressions(radius, "", grad, "Radius")
    density = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 240)
    density.set_editor_property("r", 2.5)
    lib.connect_material_expressions(density, "", grad, "Density")

    pc = lib.create_material_expression(mat, unreal.MaterialExpressionParticleColor, -700, -150)
    strength = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 260)
    strength.set_editor_property("r", strength_of)
    mul = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 100)
    lib.connect_material_expressions(grad, "", mul, "A")
    lib.connect_material_expressions(pc, "A", mul, "B")
    mul2 = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 120)
    lib.connect_material_expressions(mul, "", mul2, "A")
    lib.connect_material_expressions(strength, "", mul2, "B")
    # gone within half a metre of the eye, so no mote swims up the lens as a blurred disc
    depth = lib.create_material_expression(mat, unreal.MaterialExpressionPixelDepth, -800, 380)
    near_off = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -800, 440)
    near_off.set_editor_property("r", 40.0)
    sub = lib.create_material_expression(mat, unreal.MaterialExpressionSubtract, -650, 400)
    lib.connect_material_expressions(depth, "", sub, "A")
    lib.connect_material_expressions(near_off, "", sub, "B")
    near_len = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -650, 480)
    near_len.set_editor_property("r", 60.0)
    div = lib.create_material_expression(mat, unreal.MaterialExpressionDivide, -500, 400)
    lib.connect_material_expressions(sub, "", div, "A")
    lib.connect_material_expressions(near_len, "", div, "B")
    near = lib.create_material_expression(mat, unreal.MaterialExpressionSaturate, -350, 400)
    lib.connect_material_expressions(div, "", near, "")
    mul3 = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -50, 160)
    lib.connect_material_expressions(mul2, "", mul3, "A")
    lib.connect_material_expressions(near, "", mul3, "B")
    opacity = mul3
    if fall > 0.0:
        # Grit settling: each mote slides down a metre and a half at `fall` cm a second, from its own moment, and fades
        # in at the top and out at the bottom so the climb back up is never seen
        span = 150.0
        t = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -1100, 700)
        rate = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -1100, 760)
        rate.set_editor_property("r", fall / span)
        tm = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -950, 720)
        lib.connect_material_expressions(t, "", tm, "A")
        lib.connect_material_expressions(rate, "", tm, "B")
        rnd = lib.create_material_expression(mat, unreal.MaterialExpressionParticleRandom, -950, 800)
        add = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -800, 740)
        lib.connect_material_expressions(tm, "", add, "A")
        lib.connect_material_expressions(rnd, "", add, "B")
        fr = lib.create_material_expression(mat, unreal.MaterialExpressionFrac, -650, 740)
        lib.connect_material_expressions(add, "", fr, "")
        down = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 740)
        lib.connect_material_expressions(fr, "", down, "A")
        neg = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -650, 820)
        neg.set_editor_property("r", -span)
        lib.connect_material_expressions(neg, "", down, "B")
        zero = lib.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -500, 820)
        app = lib.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -350, 760)
        lib.connect_material_expressions(zero, "", app, "A")
        lib.connect_material_expressions(down, "", app, "B")
        lib.connect_material_property(app, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
        wave = lib.create_material_expression(mat, unreal.MaterialExpressionSine, -500, 900)
        wave.set_editor_property("period", 2.0)
        lib.connect_material_expressions(fr, "", wave, "")
        fade = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, 50, 300)
        lib.connect_material_expressions(mul3, "", fade, "A")
        lib.connect_material_expressions(wave, "", fade, "B")
        opacity = fade
    lib.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    # pale grey dust, a little rough, catching the lamp's colour
    tint = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, -200)
    tint.set_editor_property("constant", unreal.LinearColor(colour[0], colour[1], colour[2], 1.0))
    lib.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, -60)
    rough.set_editor_property("r", 1.0)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(path)

    if glow > 0.0:
        # a faint light of its own, so a mote shows a little even out of a lamp's pool
        em = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -300)
        lib.connect_material_expressions(tint, "", em, "A")
        g = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, -320)
        g.set_editor_property("r", glow)
        lib.connect_material_expressions(g, "", em, "B")
        lib.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        lib.recompile_material(mat)
        unreal.EditorAssetLibrary.save_asset(path)
    ok = unreal.UnchangedEditorTools.make_system_from_emitter(
        DEST + "/" + SYSTEM, "/Niagara/DefaultAssets/Templates/Emitters/HangingParticulates.HangingParticulates", path + "." + MAT)
    unreal.log("make_floor_dust: " + SYSTEM + " " + ("saved" if ok else "FAILED"))


# the small speck seen only in a lamp's light, and a larger one with a glimmer of its own (-UnchangedDustLook picks)
make("M_FloorDustMote", "NS_FloorDust", 0.12, 0.0)
make("M_FloorDustMote_Bright", "NS_FloorDust_Bright", 0.2, 0.12)
# fine grey grit that settles, dull, no glimmer: the air of a shut floor rather than a sunbeam
make("M_FloorDustMote_Grit", "NS_FloorDust_Grit", 0.07, 0.0, colour=(0.42, 0.4, 0.37), strength_of=0.8, fall=14.0)
# soft specks everywhere in the air, a little light of their own so they show against a pale wall in the dark too
make("M_FloorDustMote_Soft", "NS_FloorDust_Soft", 0.1, 0.05, colour=(0.9, 0.88, 0.82), strength_of=0.9)
# very fine grey grit, barely a point, sinking slowly: the dust that is breathed, not looked at
make("M_FloorDustMote_Fine", "NS_FloorDust_Fine", 0.045, 0.0, colour=(0.6, 0.58, 0.55), strength_of=0.75, fall=4.0)
# real dust, coarse enough to read as dust but dull: grey-brown, dim, seen only in a lamp's light, sinking slowly
make("M_FloorDustMote_Dull", "NS_FloorDust_Dull", 0.085, 0.0, colour=(0.5, 0.47, 0.42), strength_of=0.65, fall=6.0)
