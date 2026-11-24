"""Small, repeatable edits to the existing world-space lobby finishes."""
import json
from pathlib import Path
ml=unreal.MaterialEditingLibrary
root=Path(__file__).resolve().parent
result={}
floor_code='''float2 d=abs(frac(P.xy/60.0+0.5)-0.5)*60.0;
float2 aa=max(fwidth(P.xy),float2(0.025,0.025));
float2 edge=smoothstep(0.22-aa*0.5,0.22+aa*0.5,d);
float joint=1.0-min(edge.x,edge.y);
return lerp(Base,Base*0.34,joint);'''
rough_code='''float2 d=abs(frac(P.xy/60.0+0.5)-0.5)*60.0;
float2 aa=max(fwidth(P.xy),float2(0.025,0.025));
float2 edge=smoothstep(0.22-aa*0.5,0.22+aa*0.5,d);
return lerp(0.40,0.74,1.0-min(edge.x,edge.y));'''
wall_code='''float h=P.z;
// Stone only at the skirting; above it is continuous matte painted plaster.
float3 paint=Base*float3(0.68,0.72,0.68);
return h<7.0 ? Stone*float3(0.12,0.13,0.12) : (h<90.0 ? paint : (h<92.0 ? paint*0.86 : Base));'''
for key,code in [('Floor',floor_code),('Wall',wall_code)]:
    mat=unreal.load_asset('/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_'+key)
    changed=[]
    for i in range(30):
        node=unreal.find_object(mat,'MaterialExpressionCustom_'+str(i))
        if node and 'Base' in node.get_editor_property('code'):
            node.set_editor_property('code',code);changed.append(node.get_name())
    assert changed,key
    if key=='Floor':
        world=next(o for i in range(30) if (o:=unreal.find_object(mat,'MaterialExpressionWorldPosition_'+str(i))))
        rough=next((o for i in range(60) if (o:=unreal.find_object(mat,'MaterialExpressionCustom_'+str(i))) and 'lerp(0.40,0.74' in o.get_editor_property('code')),None)
        if not rough: rough=ml.create_material_expression(mat,unreal.MaterialExpressionCustom,0,600)
        pin=unreal.CustomInput();pin.set_editor_property('input_name','P')
        rough.set_editor_property('inputs',[pin]);rough.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        rough.set_editor_property('code',rough_code)
        assert ml.connect_material_expressions(world,'',rough,'P')
        assert ml.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        for i in range(30):
            rough=unreal.find_object(mat,'MaterialExpressionConstant_'+str(i))
            if rough and abs(rough.get_editor_property('r')-.66)<.01:rough.set_editor_property('r',.77)
    ml.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    result[key]=changed
unreal.log('Lobby finishes updated: '+json.dumps(result))
