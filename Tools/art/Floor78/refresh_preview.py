import unreal

actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
actor=next(a for a in actors if a.get_class().get_name()=='UnchangedVilla')
names=[n for n in dir(actor) if 'construction' in n.lower() or 'rebuild' in n.lower()]
unreal.log('F78_REFRESH_METHODS '+str(names))
if hasattr(actor,'rerun_construction_scripts'):
    actor.rerun_construction_scripts()
    unreal.log('F78_PREVIEW_REFRESHED')
else:
    unreal.log_warning('F78_PREVIEW_REFRESH_UNAVAILABLE')
