from pathlib import Path
import bpy, sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build, studio, pose, keyposes
from keyposes import *

out = Path(sys.argv[-1])
out.mkdir(parents=True, exist_ok=True)
s, rig, report = build.character(out / "textures")
s.render.resolution_x = s.render.resolution_y = 420
s.cycles.samples = 5


def draw(name, p, views=(0, 1, 2, 5)):
    pose.apply(rig, p, verify=True)
    for v in views:
        studio.orbit(v)
        studio.render(out / f"proof-{name}-{v}.png")


for i, fn in enumerate([stand, seated, low, sleeping, wave, lambda: wave(-1, True), bow]):
    draw(f"{i:02}", fn())
for i, t in enumerate((0, 0.3, 0.58, 0.825, 0.94, 1)):
    p = stand()
    p.lids(t)
    p.jaw = t
    p.gaze.x = 1
    draw(f"X{i}", p, (0, 1))
