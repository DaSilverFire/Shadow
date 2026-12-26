"""Fast pose and contact checks on authored clips, before baking or shipping."""

import argparse, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions, motions, build, studio, pose, contact


def dailies(dst, items, source=None):
    dst.mkdir(exist_ok=True, parents=True)
    s, rig = build.preview(dst, source)
    s.render.resolution_x = s.render.resolution_y = 292
    s.cycles.samples = 3
    bounds = contact.Envelope(rig)
    for i, spec in enumerate(items):
        key, view, steps = spec.split(":")
        c = actions.for_pet(s, motions.CLIPS[key])
        for j in range(int(steps)):
            t = j / (int(steps) if c.loop else max(1, int(steps) - 1))
            p = bounds.prepare(c.pose(t))
            pose.apply(rig, p, verify=True)
            studio.orbit(float(view))
            studio.render(dst / f"proof-{i:02d}-{key}-{j:03d}.png")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="Load an existing editable puppet")
    parser.add_argument("clips", nargs="+", metavar="KEY:VIEW:STEPS")
    parser.add_argument("output", type=Path)
    parsed = parser.parse_args(args)
    dailies(parsed.output, parsed.clips, parsed.source)
