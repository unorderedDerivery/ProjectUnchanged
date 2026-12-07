"""Restore the approved Floor02-derived Floor03 sign; do not regenerate the earlier schematic."""
from pathlib import Path
import hashlib,shutil
root=Path(__file__).resolve().parent
approved=root/'reference/T_F3_DirectoryRotated.png'
assert hashlib.sha256(approved.read_bytes()).hexdigest() == '2fe4457e8ff7e2b1408fb5fea8ae5fd2e6c80d8d2277f20e318a889ea99e2df5', 'Approved directory source changed; review before using it.'
(root/'textures').mkdir(exist_ok=True)
shutil.copyfile(approved,root/'textures/T_F3_Directory.png')
print('Restored approved 3F directory: centered stairs, callout and pictogram legend.')
