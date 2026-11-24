"""1F finish, idempotent; existing textures and UV projection are preserved."""
import unreal,json
from pathlib import Path
ml=unreal.MaterialEditingLibrary
floor_color=r"""float2 cell=floor(P.xy/60.0);
float tile=frac(sin(dot(cell,float2(12.9898,78.233)))*43758.5453);
float2 d=abs(frac(P.xy/60.0+0.5)-0.5)*60.0;
float2 aa=max(fwidth(P.xy),float2(0.025,0.025));
float2 edge=smoothstep(0.22-aa*0.5,0.22+aa*0.5,d);
float joint=1.0-min(edge.x,edge.y);
float border=1.0-smoothstep(0.4,2.4,min(d.x,d.y));
float3 stone=Base*float3(0.86,0.90,0.93)*lerp(0.94,1.04,tile);
return lerp(stone*(1.0-border*0.065),stone*0.34,joint);"""
floor_rough=r"""float2 cell=floor(P.xy/60.0);
float tile=frac(sin(dot(cell,float2(12.9898,78.233)))*43758.5453);
float2 d=abs(frac(P.xy/60.0+0.5)-0.5)*60.0;
float2 aa=max(fwidth(P.xy),float2(0.025,0.025));
float2 edge=smoothstep(0.22-aa*0.5,0.22+aa*0.5,d);
float joint=1.0-min(edge.x,edge.y);
// Slightly burnished centre, dull edges; no new dirt decal over the walking route.
float edgeWear=1.0-smoothstep(0.5,5.0,min(d.x,d.y));
float polish=0.5+0.5*sin(P.x*0.018+sin(P.y*0.027)*0.8);
return lerp(0.27+tile*0.035+edgeWear*0.09+polish*0.025,0.75,joint);"""
wall_color=r"""float h=P.z;
float distanceToCorner=min(min(abs(P.x),abs(P.x-1400.0)),min(abs(P.y-500.0),abs(P.y+500.0)));
float foot=1.0-smoothstep(7.0,24.0,h);
float top=smoothstep(221.0,239.0,h);
float mottled=0.5+0.5*sin(P.x*0.063+P.y*0.057+sin(P.z*0.11)*1.2);
float3 upper=Base*float3(0.98,0.99,1.01)*(1.0-top*(0.035+0.025*mottled));
float3 paint=Base*float3(0.55,0.63,0.59)*(1.0-foot*(0.04+0.025*mottled));
float edge=saturate((h-89.7)/0.6);
float3 finish=lerp(paint,upper,edge);
// Retain a separate stone skirting, matte painted plaster above.
return h<7.0 ? Stone*float3(0.12,0.13,0.12) : finish;"""
wall_rough=r"""return P.z<7.0 ? 0.38 : (P.z<90.0 ? 0.67 : 0.83);"""
result={}
for key,col,rough_code in [('Floor',floor_color,floor_rough),('Wall',wall_color,wall_rough)]:
 mat=unreal.load_asset('/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_'+key)
 assert mat
 world=next(o for i in range(40) if (o:=unreal.find_object(mat,'MaterialExpressionWorldPosition_'+str(i))))
 for i in range(40):
  n=unreal.find_object(mat,'MaterialExpressionCustom_'+str(i))
  if n and 'Base' in n.get_editor_property('code'):n.set_editor_property('code',col)
 rough=next((o for i in range(40) if (o:=unreal.find_object(mat,'MaterialExpressionCustom_'+str(i))) and ('0.74' in o.get_editor_property('code') or '0.75,joint' in o.get_editor_property('code') or o.get_editor_property('desc')=='Lobby finish roughness')),None)
 if not rough:rough=ml.create_material_expression(mat,unreal.MaterialExpressionCustom,0,600)
 pin=unreal.CustomInput();pin.set_editor_property('input_name','P')
 rough.set_editor_property('inputs',[pin]);rough.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 rough.set_editor_property('code',rough_code);rough.set_editor_property('desc','Lobby finish roughness')
 assert ml.connect_material_expressions(world,'',rough,'P')
 assert ml.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
 ml.recompile_material(mat);assert unreal.EditorAssetLibrary.save_loaded_asset(mat), "Material save refused: stop PIE before running this script"
 result[key]=mat.get_path_name()
