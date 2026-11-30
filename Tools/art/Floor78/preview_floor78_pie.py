import unreal

world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
if not world: raise RuntimeError('PIE world is not active')
pc=unreal.GameplayStatics.get_player_controller(world,0)
if not pc: raise RuntimeError('No player controller in PIE')
pawn=unreal.GameplayStatics.get_player_pawn(world,0)
if not pawn: raise RuntimeError('No player pawn in PIE')
# Move only this temporary PIE instance. Do not set the story day or save.
pawn.set_actor_location(unreal.Vector(1700,150,2475),False,True)
pc.set_control_rotation(unreal.Rotator(pitch=-8,yaw=90,roll=0))
unreal.log('F78_PIE_PREVIEW_PAWN '+pawn.get_actor_location().__str__())
