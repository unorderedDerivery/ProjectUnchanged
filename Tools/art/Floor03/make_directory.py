"""Restore the approved Floor02-derived Floor03 sign; do not regenerate the earlier schematic."""
from pathlib import Path
import hashlib,shutil
root=Path(__file__).resolve().parent
approved=root/'reference/T_F3_DirectoryApproved.png'
assert hashlib.sha256(approved.read_bytes()).hexdigest() == '61d1d25e5534b7975ef692f9bf7e24c9a2fbc665733fac8dd7d11e62b06280d4', 'Approved directory source changed; review before using it.'
(root/'textures').mkdir(exist_ok=True)
shutil.copyfile(approved,root/'textures/T_F3_Directory.png')
print('Restored approved 3F directory: centered stairs, callout and pictogram legend.')
