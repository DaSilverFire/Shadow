"""Copy the approved read-only sound bank. No tool or source material ships at runtime."""
import hashlib
import json
import shutil
import struct
import sys
from pathlib import Path

def stage(directory):
    assets = Path(__file__).resolve().parents[2] / 'Audio'
    file = assets / 'Companion.sfx'
    inventory = json.loads((assets / 'Companion.json').read_text())
    bank = file.read_bytes()
    count = 39 * 3 + 14 * 2
    if (struct.unpack_from('<8sIIII', bank) != (b'SHDWSFX1', 24000, 39, 3, 14)
            or len(bank) != inventory['bytes'] or len(inventory['sounds']) != count
            or hashlib.sha256(bank).hexdigest() != inventory['sha256']):
        raise ValueError('Sound bank does not match the approved version')
    offset = 24 + count * 12
    for i, row in enumerate(inventory['sounds'].values()):
        start, frames, _ = struct.unpack_from('<III', bank, 24+i*12)
        if start != offset or start != row['offset'] or frames != row['frames']:
            raise ValueError('Unexpected recording boundary')
        offset += 2 * frames
    if offset != len(bank):
        raise ValueError('Incomplete sound bank')
    directory.mkdir(parents=True, exist_ok=True)
    target = directory / file.name
    if target.exists() or target.is_symlink():
        raise ValueError('Choose a fresh staging directory')
    shutil.copyfile(file, target)
    if target.read_bytes() != bank:
        raise ValueError('Staged audio differs from approved audio')
    print('Verified 117 effects and 28 animal performances,',len(bank),'bytes',file=sys.stderr)

if __name__ == '__main__':
    stage(Path(sys.argv[1]))
