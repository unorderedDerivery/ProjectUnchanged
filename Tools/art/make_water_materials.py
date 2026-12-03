# Floor 5's water, without any texture of our own:
#   M_Water        dark, still water over the corridor floor, with the engine's Single Layer Water shading: the floor
#                  shows through bent and dimmer the deeper the water is, and the corridor reflects in it. Two layers of
#                  the engine's water normal map drift across it by world position, so every piece lines up with its neighbours
#   M_WaterRipple  rings that spread from the centre of a plane laid at the foot of a door. Strength 0 hides them
# Editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
# Check that WATER_SAVED=True is logged.

import unreal

DIR = "/Game/Unchanged/Art/Materials"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

WATER_N = unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n")
if not WATER_N:
    raise RuntimeError("the engine's water normal map is missing")


def make(name):
    path = DIR + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())


class Graph:
    def __init__(self, material):
        self.m = material
        self.x = -1600

    def node(self, cls, **props):
        e = mel.create_material_expression(self.m, cls, self.x, 0)
        self.x += 60
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def wire(self, src, dst, pin="", out=""):
        if not mel.connect_material_expressions(src, out, dst, pin):
            raise RuntimeError("could not wire %s.%s -> %s.%s" % (src.get_name(), out, dst.get_name(), pin))

    def out(self, src, prop, pin=""):
        if not mel.connect_material_property(src, pin, prop):
            raise RuntimeError("could not wire %s to %s" % (src.get_name(), prop))

    def const(self, value):
        return self.node(unreal.MaterialExpressionConstant, r=value)

    def mul(self, a, b):
        e = self.node(unreal.MaterialExpressionMultiply)
        self.wire(a, e, "A")
        if isinstance(b, (int, float)):
            e.set_editor_property("const_b", b)
        else:
            self.wire(b, e, "B")
        return e


def finish(material):
    mel.layout_material_expressions(material)
    mel.recompile_material(material)
    return eal.save_loaded_asset(material, False)


# --- M_Water ---
water = make("M_Water")
# opaque blend with the water shading model: the engine draws what is under the surface itself, by depth
water.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
g = Graph(water)

world = g.node(unreal.MaterialExpressionWorldPosition)
xy = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
g.wire(world, xy)


def layer(scale, speed_x, speed_y):
    uv = g.mul(xy, scale)
    pan = g.node(unreal.MaterialExpressionPanner, speed_x=speed_x, speed_y=speed_y)
    g.wire(uv, pan, "Coordinate")
    tex = g.node(unreal.MaterialExpressionTextureSample, texture=WATER_N, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.wire(pan, tex, "UVs")
    return tex


# one slow wide swell and one finer layer crossing it, so the surface never repeats in step
a = layer(1.0 / 380.0, 0.012, 0.007)
b = layer(1.0 / 170.0, -0.009, 0.015)
both = g.node(unreal.MaterialExpressionAdd)
g.wire(a, both, "A", "RGB")
g.wire(b, both, "B", "RGB")
# flatten it: ankle-deep water in a corridor is nearly still
flat = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 3.0, 0.0))
calm = g.node(unreal.MaterialExpressionAdd)
g.wire(both, calm, "A")
g.wire(flat, calm, "B")

# The surface itself. One function says how the water stands at a point, in cm: how far it is lifted and how far it is
# pushed along the floor. The vertices are moved by it (a flooded floor's water is a net of them 5 cm apart,
# UnchangedVilla.cpp) and the pixels take their slope from it, so whatever is seen leaning has really risen: nothing is
# laid over the water, the water moves. Four things move it:
#   it is never quite still: three low swells cross it all the time
#   whoever wades leaves rings (Ring0..Ring5: x, y where; z when, in game seconds; w strength, 0 for none)
#   water comes out from under some doors (Door0..Door5: x, y the foot of the door; z strength, 0 for none), from three
#   places along the gap that drift in and out of step, so the rings cross and cancel instead of being drawn with a compass
#   a swell runs down a corridor (Surge0..Surge2: x where its crest is along the corridor; y the corridor's centre line
#   across it; z 1 when the corridor runs along world Y, 2 when it runs the other way; w strength): the water draws
#   down ahead of it, rises taller than a person from wall to wall with its lip curling over, and leaves lower waves behind.
#   Before it sets off the water gathers (SurgeGather 0..1, with w still 0): the whole corridor runs back toward the
#   place the swell will come from and sinks, and a mound stands up there. The game starts two back to back in the
#   middle of the corridor, so the water gathers to the middle and the swell spreads from it both ways
RING_NAMES = ["Ring%d" % i for i in range(6)]
DOOR_NAMES = ["Door%d" % i for i in range(6)]
SURGE_NAMES = ["Surge%d" % i for i in range(7)]
SURFACE = """
struct FSurface
{
	float4 R[6];
	float4 D[6];
	float4 S[7];
	float T;
	float G;
	// how far the ring of a swell that spreads from one place has come
	float Rr;
	// how white the water is at the point At() was last asked about, and how much of a swell's thick body it is
	float Froth;
	float Body;
	// where someone stands in the water (x, y; w 0 for nobody), and how much of what the water shows is kept at this point
	float4 Wd;
	float Feet;

	// xy: pushed along the floor, z: lifted
	float3 At(float2 P)
	{
		float h = 0;
		float2 push = 0;
		Froth = 0;
		Body = 0;
		Feet = 1;

		h += 0.50 * sin(dot(P, float2(0.051, 0.027)) - T * 1.3);
		h += 0.36 * sin(dot(P, float2(-0.038, 0.083)) + T * 1.7 + 1.9);
		h += 0.22 * sin(dot(P, float2(0.097, -0.061)) - T * 2.3 + 4.1);

		for (int i = 0; i < 6; i++)
		{
			float age = T - R[i].z;
			if (R[i].w <= 0 || age < 0 || age > 5)
			{
				continue;
			}
			float2 v = P - R[i].xy;
			float d = length(v) + 0.001;
			// a packet of three or four swells running outward at 55 cm a second, flattening as it spreads
			float x = d - age * 55.0;
			float band = exp(-x * x / 1100.0) * saturate(1.0 - age / 5.0) * R[i].w / (1.0 + d * 0.012);
			h += cos(x * 0.26) * band * 1.5;
		}

		const float2 Off[3] = { float2(0.0, 0.0), float2(19.0, 13.0), float2(-15.0, 21.0) };
		const float3 Kn[3] = { float3(0.20, 7.5, 0.0), float3(0.15, 6.0, 2.1), float3(0.26, 9.5, 4.4) };
		for (int j = 0; j < 6; j++)
		{
			if (D[j].z <= 0)
			{
				continue;
			}
			for (int s = 0; s < 3; s++)
			{
				float2 v = P - (D[j].xy + Off[s]);
				float d = length(v) + 0.001;
				// plain to see from the far end of a wing: a hand's width high at the door, gone four metres out
				float fade = pow(saturate(1.0 - d / 400.0), 1.4);
				float gust = 0.7 + 0.3 * sin(T * (1.1 + 0.37 * s) + Kn[s].z + j * 1.7);
				h += sin(d * Kn[s].x - T * Kn[s].y + Kn[s].z) * fade * gust * D[j].z * 4.0;
			}
		}

		for (int k = 0; k < 7; k++)
		{
			if (S[k].w <= 0 && G <= 0)
			{
				continue;
			}
			if (S[k].z > 3.5)
			{
				// A flood, as when a dam lets its water go: the water that has gathered and stood up at x, y falls and
				// runs out from there in a ring, as far as Rr. Not a crest that passes: a steep churned front with the
				// water still high and rushing behind it, falling away slowly back toward where it came from.
				float2 v = P - S[k].xy;
				// How far the water has to run to get here, not how far off it is in a straight line: along the bar to a
				// wing, then up or down the wing. Measured straight, the front came into the wings through the walls and
				// reached a wing's middle and its ends almost together. Every corridor of the floor runs along X or Y, so
				// the way round is the two distances added
				float crow = length(v) + 0.001;
				float r = abs(v.x) + abs(v.y) + 0.001;
				// The tips of the wings turn inward. The way into one is to the wing's end and then back toward the middle, so a
				// place in it is further by the way round than the wing's end is, not nearer: added straight, the water came
				// out of the tip's inner wall before it had reached the end of the wing beside it
				bool tip = abs(v.y) > 1400.0 && abs(v.x) < 1500.0;
				if (tip)
				{
					r = 3000.0 + abs(v.y) - abs(v.x) + 0.001;
				}
				// and it runs the way its corridor runs: along the bar in the bar, along a wing (or out into a lobby) elsewhere
				float2 out2 = (abs(v.x) > 1390.0 || abs(v.y) > 110.0) ? float2(0.0, v.y > 0.0 ? 1.0 : -1.0) : float2(v.x > 0.0 ? 1.0 : -1.0, 0.0);
				if (tip && abs(v.x) < 1400.0)
				{
					// in a tip it runs back toward the middle of the floor
					out2 = float2(v.x > 0.0 ? -1.0 : 1.0, 0.0);
				}
				float ang = atan2(v.y, v.x);
				// the dead ends at the tips of floor 5's wings (the floor is 32 m by 32 m about the place the flood starts):
				// the water dies away within a metre and a half of their mouths
				float shelter = abs(v.y) > 1400.0 ? saturate((abs(v.x) - 1250.0) / 150.0) : 1.0;
				float w = S[k].w;
				// the front is not a drawn circle
				float torn = 10.0 * sin(ang * 7.0 + T * 1.7 + 1.9 * sin(ang * 3.0)) + 6.0 * sin(v.x * 0.021 + v.y * 0.017 + T * 2.2);
				// Across the corridor too. By the way round, every point of a wing's width is as far as the next, and the
				// front came up the wing as flat as a board: here it leads in one place and hangs back in another, and
				// which place changes as it comes
				float crosswise = (abs(v.x) > 1390.0 || abs(v.y) > 110.0) ? v.x : v.y;
				torn += 22.0 * sin(crosswise * 0.041 + T * 2.3 + 1.1) + 12.0 * sin(crosswise * 0.097 - T * 3.7) + 7.0 * sin(crosswise * 0.19 + T * 5.1);
				float dd = r - Rr - torn;
				float level = (dd > 0 ? exp(-dd * dd / (2.0 * 42.0 * 42.0)) : exp(dd / 650.0)) * w;
				// churned water: waves running outward on top of the flood, and cross waves off the walls
				// (low, and of lengths that never fall in step: evenly spaced humps a hand high read as a pattern, not as water)
				float churn = sin(r * 0.047 - T * 5.1 + 2.3 * sin(ang * 5.0 + T * 0.6)) * 0.5 + sin(r * 0.113 - T * 8.3 + 1.7 * sin(v.x * 0.013 - T)) * 0.3
					+ sin(v.x * 0.071 + v.y * 0.029 + T * 3.7) * sin(v.y * 0.083 - v.x * 0.019 - T * 2.9) * 0.35;
				// the front itself is broken water: higher in one place than the next, never the same for long
				float topple = saturate(1.0 - abs(dd) / 90.0);
				float broken = sin(ang * 11.0 + T * 3.1 + 2.0 * sin(ang * 4.0 - T * 1.3)) * 0.6 + sin(v.x * 0.093 - v.y * 0.071 + T * 6.1) * 0.4
					+ sin(crosswise * 0.063 + T * 4.3) * 0.5;
				h += (level * 185.0 * (1.0 + 0.13 * broken * topple) + churn * level * 5.5) * shelter;
				// what it carries goes the way the corridor runs, never at a wall
				push += out2 * (level * level * 5.0 + topple * w * 7.0) * shelter;
				// white all down its face and a little way back, thinning into streaks on the water behind
				// (behind the front only faint streaks: the high water behind it covers the whole floor for seconds)
				Froth += (saturate(1.0 - abs(dd + 25.0) / 95.0) * w * 1.6 + level * (0.12 + 0.12 * churn)) * shelter;
				Body += level * shelter;

				// gathering: the floor's water runs in toward the place and sinks, and stands up there in a mound.
				// G falls away over the first second of the flood, so the mound sinks as the ring widens out of it
				float ahead = saturate((r - 160.0) / 200.0) * saturate((3200.0 - r) / 300.0);
				h += (sin(r * 0.075 + T * 9.0) * 2.2 - 4.5) * ahead * G * shelter;
				push -= out2 * 5.0 * ahead * G * shelter;
				// the mound stands where the water gathered: round, by the straight distance
				float mound = exp(-crow * crow / (2.0 * 130.0 * 130.0));
				h += 105.0 * mound * (1.0 + 0.04 * churn) * G * G;
				Froth += 0.3 * mound * G * G;
				continue;
			}
			if (S[k].w <= 0)
			{
				continue;
			}
			// z says which way the corridor and the swell run: 0 along world X, 1 along Y, 2 along Y the other way,
			// 3 along X the other way; 4 is a ring spreading from x, y, as far out as Rr
			bool radial = S[k].z > 3.5;
			bool alongY = S[k].z > 0.5 && S[k].z < 2.5;
			float way = S[k].z > 1.5 ? -1.0 : 1.0;
			float side = (alongY ? P.x : P.y) - S[k].y;
			// full height from wall to wall of a corridor two metres wide, and nothing beyond it
			float across = saturate((104.0 - abs(side)) / 16.0);
			across = across * across * (3.0 - 2.0 * across);
			// how far ahead of the crest this point is, along the way the swell runs
			float d = ((alongY ? P.y : P.x) - S[k].x) * way;
			float2 dir = (alongY ? float2(0, 1) : float2(1, 0)) * way;
			if (radial)
			{
				// the ring fills whatever water lies around the place it starts from, out to seven metres
				float2 v = P - S[k].xy;
				float r = length(v) + 0.001;
				dir = v / r;
				d = r - Rr;
				side = atan2(v.y, v.x) * 150.0;
				across = saturate((700.0 - r) / 150.0);
			}

			// A breaking wave as it is seen from a beach: one smooth glassy face that keeps its shape as it comes, steep
			// and hollow in front, its lip thrown forward over the hollow, white only along the lip and in the torn water
			// it leaves behind. The crest line wanders a little from wall to wall; it is not ragged
			float ragged = 9.0 * sin(side * 0.043 + T * 1.9 + k * 2.0) + 4.0 * sin(side * 0.105 - T * 3.1);
			float dd = d - ragged;
			float tall = 0.94 + 0.06 * sin(side * 0.061 - T * 1.6 + k);

			// Taller than whoever stands in the corridor, and curling: a steep face and a long back
			float width = dd > 0 ? 48.0 : 260.0;
			float crest = exp(-dd * dd / (2.0 * width * width));
			// the water is drawn down just ahead of the crest, and rolls on in lower waves behind it
			float drawn = exp(-(dd - 190.0) * (dd - 190.0) / 9000.0);
			float train = dd < 0 ? exp(dd / 520.0) * sin(dd * 0.045) : 0.0;
			float up = crest * S[k].w * tall;
			// chop on the face and the back: small quick waves riding the big one
			float chop = sin(side * 0.17 + dd * 0.11 + T * 6.5) * sin(side * 0.07 - dd * 0.19 - T * 4.7);
			h += (up * 195.0 - drawn * 4.5 * S[k].w + train * 22.0 * S[k].w + chop * up * 3.0) * across;
			// The higher the water stands the further it is thrown the way the swell runs: the top is carried a metre
			// and a half past the foot of its own face, so the lip hangs over hollow water like a wave about to break
			float lean = 0.94 + 0.08 * sin(side * 0.052 + T * 2.3 + k * 1.3);
			push += dir * (up * up * up * 175.0 * lean + train * 4.0 * S[k].w) * across;

			// where it is white: the lip that is going over, and the torn water left behind the crest
			float lip = saturate((up - 0.62) / 0.3);
			float wake = dd < 0 ? exp(dd / 260.0) * S[k].w : 0.0;
			Froth += (lip + wake * 0.8) * across;
			// the face itself: thick water with light in it, drawn in fine lines that run up and over with the water
			float lines = sin(side * 0.33 + 3.0 * sin(side * 0.05 + k)) * sin(side * 0.71 + dd * 0.02 + T * 0.7);
			Body += up * across * (0.8 + 0.2 * lines);

			// gathering: ahead of where the swell will start the water sinks and runs back toward that place in quick
			// low waves; once the swell is off (w > 0) the mound is the crest itself and only the sunken water is left to fill
			float ahead = saturate(d / 160.0);
			float run = sin(d * 0.075 + T * 9.0) * saturate(1.0 - d / 2600.0);
			if (!radial)
			{
				h += (run * 2.2 - 4.5) * ahead * across * G;
				push -= dir * 5.0 * ahead * across * G;
			}
			else
			{
				// The water stands up where it has gathered, and the ring starts inside this mound: G falls away over the
				// first second of the swell, so the mound sinks as the ring widens. What stood up falls outward
				h += (run * 2.2 * ahead + 105.0 * exp(-d * d / (2.0 * 130.0 * 130.0)) * (1.0 + 0.1 * chop)) * across * G * G;
				Froth += 0.3 * exp(-d * d / (2.0 * 130.0 * 130.0)) * across * G * G;
			}
		}
		// Legs standing in water part it: a small quick ripple that never stops, a thin line of froth where the surface
		// meets them, and right under the walker the water shows the legs themselves rather than their reflection.
		// Without this, feet in ankle-deep water looked set down on a mirror
		if (Wd.w > 0)
		{
			float dw = length(P - Wd.xy);
			h += sin(dw * 0.42 - T * 5.0) * 1.2 * exp(-dw / 24.0) * Wd.w;
			// a faint ring only: at 0.4 the lantern, a step away, lit it into white crinkles round the legs
			Froth += 0.15 * exp(-(dw - 19.0) * (dw - 19.0) / 36.0) * Wd.w;
			Feet = lerp(1.0, saturate((dw - 10.0) / 34.0), Wd.w);
		}
		// broken up by where on the face a point is (its height too, or a face two metres high comes out in stripes)
		float patch = 0.5 + 0.5 * sin((P.x + P.y) * 0.083 + h * 0.071 + T * 2.6) * sin((P.x - P.y) * 0.037 - h * 0.052 - T * 1.3);
		Froth = saturate(Froth * (0.55 + 0.6 * patch));
		Body = saturate(Body);
		return float3(push, h);
	}
};
FSurface W;
W.R[0] = Ring0; W.R[1] = Ring1; W.R[2] = Ring2; W.R[3] = Ring3; W.R[4] = Ring4; W.R[5] = Ring5;
W.D[0] = Door0; W.D[1] = Door1; W.D[2] = Door2; W.D[3] = Door3; W.D[4] = Door4; W.D[5] = Door5;
W.S[0] = Surge0; W.S[1] = Surge1; W.S[2] = Surge2; W.S[3] = Surge3; W.S[4] = Surge4; W.S[5] = Surge5; W.S[6] = Surge6;
W.T = T;
W.G = G;
W.Rr = Rr;
W.Froth = 0;
W.Body = 0;
W.Wd = Wd;
W.Feet = 1;
"""


def custom(description, output_type, pin_names, code):
    e = g.node(unreal.MaterialExpressionCustom)
    e.set_editor_property("output_type", output_type)
    e.set_editor_property("description", description)
    pins = []
    for pin_name in pin_names:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", pin_name)
        pins.append(pin)
    e.set_editor_property("inputs", pins)
    e.set_editor_property("code", code)
    return e


# one parameter each, read by the vertices and by the pixels
moved_by = {}
for name in RING_NAMES:
    moved_by[name] = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(0.0, 0.0, -100.0, 0.0))
for name in DOOR_NAMES + SURGE_NAMES:
    moved_by[name] = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
clock = g.node(unreal.MaterialExpressionTime)
gather = g.node(unreal.MaterialExpressionScalarParameter, parameter_name="SurgeGather", default_value=0.0)
ring_radius = g.node(unreal.MaterialExpressionScalarParameter, parameter_name="SurgeRadius", default_value=0.0)
wader = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Wader", default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))

# the pixels: the slope of the lifted surface, with the fine drifting pattern laid over it
slope = custom("SurfaceNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["P", "T", "G", "Rr", "Wd", "N0"] + RING_NAMES + DOOR_NAMES + SURGE_NAMES, SURFACE + """
const float e = 2.0;
float hx = W.At(P + float2(e, 0)).z - W.At(P - float2(e, 0)).z;
float hy = W.At(P + float2(0, e)).z - W.At(P - float2(0, e)).z;
float2 rise = float2(hx, hy) / (2.0 * e);
return normalize(float3(N0.xy / max(N0.z, 0.001) - rise, 1.0));
""")
g.wire(xy, slope, "P")
g.wire(clock, slope, "T")
g.wire(gather, slope, "G")
g.wire(ring_radius, slope, "Rr")
g.wire(wader, slope, "Wd", "RGBA")
g.wire(calm, slope, "N0")
for name, source in moved_by.items():
    g.wire(source, slope, name, "RGBA")
normal = slope
g.out(normal, unreal.MaterialProperty.MP_NORMAL)

# What the water shows. The game keeps a camera under the surface, at the player's own viewpoint mirrored through it
# (UnchangedWaterMirror), and hands its picture over as Mirror. A mirror turns the picture upside down, so it is read
# at this pixel's place on the screen with the height flipped, and pushed about by the surface's own slope: every ring
# and every swell bends what is seen in it. The engine's reflection on water is physically right, which near the feet
# is a few percent; this one is as strong as MirrorStrength says. MirrorOn stays 0 until the game has a picture.
BLACK = unreal.load_asset("/Engine/EngineResources/Black")
screen = g.node(unreal.MaterialExpressionScreenPosition)
screen_u = g.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
screen_v = g.node(unreal.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False)
g.wire(screen, screen_u, "", "ViewportUV")
g.wire(screen, screen_v, "", "ViewportUV")
flipped_v = g.node(unreal.MaterialExpressionOneMinus)
g.wire(screen_v, flipped_v)
mirror_uv = g.node(unreal.MaterialExpressionAppendVector)
g.wire(screen_u, mirror_uv, "A")
g.wire(flipped_v, mirror_uv, "B")
lean_xy = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
g.wire(normal, lean_xy)
bend = g.mul(lean_xy, g.node(unreal.MaterialExpressionScalarParameter, parameter_name="MirrorBend", default_value=0.08))
bent_uv = g.node(unreal.MaterialExpressionAdd)
g.wire(mirror_uv, bent_uv, "A")
g.wire(bend, bent_uv, "B")
# the sampler has to suit the stand-in texture, which is an ordinary colour one; the game's picture is a float target,
# which is read as it is either way
picture = g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Mirror", texture=BLACK,
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
g.wire(bent_uv, picture, "UVs")
# stronger the flatter the surface is looked along, as on any water, but never so weak underfoot that nothing shows.
# Worked out from the level surface, not the moving one: with the ripples' slope every ring, swell and door's ripples
# turned the water to a glance and let the whole picture through at full strength, a pale sheet over the surface. The
# slope still bends what is seen (bend above); it no longer brightens it
glance = g.node(unreal.MaterialExpressionFresnel, exponent=2.5, base_reflect_fraction=0.62)
g.wire(g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), glance, "Normal")
shown = g.mul(g.mul(g.mul(picture, glance), g.node(unreal.MaterialExpressionScalarParameter, parameter_name="MirrorStrength", default_value=1.0)),
              g.node(unreal.MaterialExpressionScalarParameter, parameter_name="MirrorOn", default_value=0.0))

# the vertices: lifted and pushed by the same function, from where each would be without it, or the offset would feed itself
rest = g.node(unreal.MaterialExpressionWorldPosition)
try:
    rest.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
except Exception as error:
    unreal.log_warning("WATER world position offsets: " + str(error))
rest_xy = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
g.wire(rest, rest_xy)
moved = custom("SurfaceMove", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["P", "T", "G", "Rr", "Wd"] + RING_NAMES + DOOR_NAMES + SURGE_NAMES, SURFACE + """
return W.At(P);
""")
g.wire(rest_xy, moved, "P")
g.wire(clock, moved, "T")
g.wire(gather, moved, "G")
g.wire(ring_radius, moved, "Rr")
g.wire(wader, moved, "Wd", "RGBA")
for name, source in moved_by.items():
    g.wire(source, moved, name, "RGBA")
g.out(moved, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

colour = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Color", default_value=unreal.LinearColor(0.012, 0.03, 0.028, 1.0))
# Dark water lifted is still dark water: down a dim corridor a swell was a darker lump among dark ripples. Where the
# surface stands well above its level (a swell's crest, the mound it starts from, never a ring or a door's ripples) it
# turns to foam, pale and rough, which the corridor's lamps light like anything else
foam_node = custom("SurfaceFoam", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["P", "T", "G", "Rr", "Wd"] + RING_NAMES + DOOR_NAMES + SURGE_NAMES, SURFACE + """
W.At(P);
return float3(W.Froth, W.Body, W.Feet);
""")
g.wire(xy, foam_node, "P")
g.wire(clock, foam_node, "T")
g.wire(gather, foam_node, "G")
g.wire(ring_radius, foam_node, "Rr")
g.wire(wader, foam_node, "Wd", "RGBA")
for name, source in moved_by.items():
    g.wire(source, foam_node, name, "RGBA")
foam = g.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
g.wire(foam_node, foam)
thick = g.node(unreal.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False)
g.wire(foam_node, thick)
feet = g.node(unreal.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False)
g.wire(foam_node, feet)
foam_colour = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="FoamColor", default_value=unreal.LinearColor(0.62, 0.70, 0.68, 1.0))
# a flood's body is the same water piled up, the same colour: only thick, so that nothing shows through it
swell_colour = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="SwellColor", default_value=unreal.LinearColor(0.016, 0.04, 0.037, 1.0))
body_colour = g.node(unreal.MaterialExpressionLinearInterpolate)
g.wire(colour, body_colour, "A")
g.wire(swell_colour, body_colour, "B")
g.wire(thick, body_colour, "Alpha")
surface_colour = g.node(unreal.MaterialExpressionLinearInterpolate)
g.wire(body_colour, surface_colour, "A")
g.wire(foam_colour, surface_colour, "B")
g.wire(foam, surface_colour, "Alpha")
g.out(surface_colour, unreal.MaterialProperty.MP_BASE_COLOR)
# Still water at 0.06 rough with full specular caught every lamp and the lantern as needle-bright points that drifted
# with the ripples, read as lights floating on the water. A little rougher and a weaker specular keep the sheen and the
# corridor's reflection soft; the walker's reflection is drawn by the mirror below (emissive), so it is not dimmed
rough = g.node(unreal.MaterialExpressionLinearInterpolate, const_b=0.7)
g.wire(g.node(unreal.MaterialExpressionScalarParameter, parameter_name="StillRoughness", default_value=0.3), rough, "A")
g.wire(foam, rough, "Alpha")
g.out(rough, unreal.MaterialProperty.MP_ROUGHNESS)
g.out(g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Specularity", default_value=0.3), unreal.MaterialProperty.MP_SPECULAR)
# with this shading model Opacity is how much of the surface is a solid film lying on the water (foam, scum): none on
# still water (left at its default of 1 the whole surface is that film and nothing under it shows), and the foam itself
film = g.node(unreal.MaterialExpressionSaturate)
film_sum = g.node(unreal.MaterialExpressionAdd)
g.wire(foam, film_sum, "A")
g.wire(g.mul(thick, 0.85), film_sum, "B")
g.wire(film_sum, film)
g.out(film, unreal.MaterialProperty.MP_OPACITY)
# the lip of a swell catches what little light there is and gives it back: seen white from the far end of a dim corridor
foam_glow = g.mul(g.mul(foam_colour, foam), g.node(unreal.MaterialExpressionScalarParameter, parameter_name="FoamGlow", default_value=0.15))
swell_glow = g.mul(g.mul(swell_colour, thick), g.node(unreal.MaterialExpressionScalarParameter, parameter_name="SwellGlow", default_value=0.35))
glow = g.node(unreal.MaterialExpressionAdd)
g.wire(foam_glow, glow, "A")
g.wire(swell_glow, glow, "B")
lit = g.node(unreal.MaterialExpressionAdd)
g.wire(g.mul(shown, feet), lit, "A")
g.wire(glow, lit, "B")
g.out(lit, unreal.MaterialProperty.MP_EMISSIVE_COLOR)

# How the water swallows light, per cm of depth. Murky and a little green: at floor 5's ankle depth (8 to 15 cm) the floor
# is still plain to see, at floor 6's knee depth it is nearly gone. Seen down a corridor the light crosses several times the depth, hence the small numbers.
body = g.node(unreal.MaterialExpressionSingleLayerWaterMaterialOutput)
absorb = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Absorption", default_value=unreal.LinearColor(0.016, 0.009, 0.010, 0.0))
scatter = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Scattering", default_value=unreal.LinearColor(0.002, 0.004, 0.0035, 0.0))
g.wire(absorb, body, "AbsorptionCoefficients")
g.wire(scatter, body, "ScatteringCoefficients")
g.wire(g.const(0.0), body, "PhaseG")
# The floor under ankle-deep water is as bright as the corridor, and a reflection is light added on top of it: a walker,
# who is darker than the ceiling behind them, was only a faint dimmer patch. What lies under the water is dimmed so
# that what the water shows stands out
g.wire(g.node(unreal.MaterialExpressionScalarParameter, parameter_name="BehindWater", default_value=0.55), body, "ColorScaleBehindWater")
saved_water = finish(water)

# --- M_WaterRipple ---
ripple = make("M_WaterRipple")
ripple.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
ripple.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
g = Graph(ripple)

# the plane is SizeX by SizeY cm with the foot of the door at its centre; distances are worked out in cm so the rings are round
uv = g.node(unreal.MaterialExpressionTextureCoordinate)
door = g.node(unreal.MaterialExpressionConstant2Vector, r=0.5, g=0.5)
offset = g.node(unreal.MaterialExpressionSubtract)
g.wire(uv, offset, "A")
g.wire(door, offset, "B")
size = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="SizeCm", default_value=unreal.LinearColor(320.0, 320.0, 0.0, 0.0))
size_xy = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
g.wire(size, size_xy)
cm = g.mul(offset, size_xy)
dist = g.node(unreal.MaterialExpressionLength)
g.wire(cm, dist)

# low swells 17cm apart moving outward a little under one a second
phase = g.node(unreal.MaterialExpressionSubtract)
g.wire(g.mul(dist, 1.0 / 17.0), phase, "A")
g.wire(g.mul(g.node(unreal.MaterialExpressionTime), 0.8), phase, "B")
wave = g.node(unreal.MaterialExpressionSine, period=1.0)
g.wire(phase, wave)
crest = g.node(unreal.MaterialExpressionSaturate)
g.wire(wave, crest)
sharp = g.node(unreal.MaterialExpressionPower, const_exponent=1.6)
g.wire(crest, sharp, "Base")

# they die out before the edge of the plane
reach = g.node(unreal.MaterialExpressionOneMinus)
g.wire(g.mul(dist, 1.0 / 150.0), reach)
fade = g.node(unreal.MaterialExpressionSaturate)
g.wire(reach, fade)

strength = g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Strength", default_value=0.0)
alpha = g.mul(g.mul(g.mul(sharp, fade), strength), 0.42)
g.out(alpha, unreal.MaterialProperty.MP_OPACITY)
glint = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.34, 0.46, 0.43, 0.0))
g.out(glint, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
saved_ripple = finish(ripple)

unreal.log_warning("WATER_SAVED=" + str(bool(saved_water and saved_ripple)))
