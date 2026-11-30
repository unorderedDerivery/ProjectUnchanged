from pathlib import Path
import bpy
ROOT=Path(r'C:/Users/c9606/Documents/Codex/2026-10-28/a/floor78_1130')
exec((ROOT/'build_assets.py').read_text(encoding='utf-8').split('# Paired conduits')[0])
OUT=ROOT/'rework_h5_h7'/'models'
wood=material('M_F78_WornWood',(.24,.19,.135),0,.88)
darkwood=material('M_F78_PlywoodEdge',(.18,.14,.095),0,.92)
metal=material('M_F78_NailSilver',(.36,.35,.32),.6,.6)
# top origin; closely butted boards; bevels are very fine and the original collision remains underneath.
p=[]
for i in range(5):
 y=-.4+i*.2
 p.append(cube('Plank',(0,y,-.03),(1,.20,.06),wood,.0004))
 for x in [-.42,.42]:
  p.append(cylinder('Recessed nail',(x,y,-.0003),.003,.001,metal,vertices=10))
deck=finish('SM_F78_BridgeDeck100_V2',p)
p=[]
for x in [-.47,.47]:p.append(cube('Upright',(x,0,.55),(.06,.06,1.1),darkwood,.002))
for z in [.54,1.07]:p.append(cube('Rail',(0,0,z),(1,.06,.06),wood,.002))
rail=finish('SM_F78_BridgeRail100_V2',p)
deck.location=(-.7,0,0);rail.location=(.6,0,0)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Floor78_Bridge_V2.blend'))
