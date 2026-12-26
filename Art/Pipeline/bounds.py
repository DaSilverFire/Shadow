"""Measure the control cages over all headings of each authored motion.

blender -b --factory-startup --python Art/Pipeline/bounds.py -- \
    --source Art/Blender/Shadow.blend walk run output
"""

from pathlib import Path
import argparse
import json
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions, build, contact, motions, studio


def audit(folder, which=(), source=None):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    scene, rig = build.preview(folder, source)
    env = contact.Envelope(rig)
    report = {}
    cells = 0
    for c in motions.CLIPS.values():
        if which and c.key not in which:
            continue
        c = actions.for_pet(scene, c)
        cells += c.samples * c.headings
        data = []
        for i in range(c.samples):
            t = c.sample(i)
            p = env.prepare(c.pose(t))
            data.append([i, t, *env.probe(p)])
        points = np.asarray(data)
        floor = points[:, 2]
        radius = points[:, 3]
        vbound = points[:, 4]
        worst = max(max(radius), max(vbound))
        border = (0.5 - worst / studio.WIDTH) * 384
        print(
            f"CHECK {c.key:9s}   floor {min(floor):7.4f} at {np.argmin(floor):2d}    radius {max(radius):6.3f} at {np.argmax(radius):2d}    height {max(vbound):6.3f} at {np.argmax(vbound):2d}    border {border:5.1f}px"
        )
        report[c.key] = data
    (folder / "bounds.json").write_text(json.dumps(report))
    print("CHECK total rendered cells", cells)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="Load an existing editable puppet")
    parser.add_argument("clips", nargs="*", metavar="KEY")
    parser.add_argument("output", type=Path)
    parsed = parser.parse_args(args)
    unknown = set(parsed.clips).difference(motions.CLIPS)
    if unknown:
        parser.error("Unknown clips " + ", ".join(sorted(unknown)))
    audit(parsed.output, parsed.clips, parsed.source)
