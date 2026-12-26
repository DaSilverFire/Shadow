"""Build a neutral shaded turntable proof before facial inlays and rigging."""

import sys
from pathlib import Path
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio, sculpt


def run():
    out = Path(sys.argv[-1])
    out.mkdir(exist_ok=True, parents=True)
    scene = studio.setup(520, 12)
    studio.turntable(scene)
    sculpt.primary(studio.clay(), studio.group("Shadow  ·  study"))
    bpy.context.view_layer.update()
    for o in scene.objects:
        if o.type == "MESH":
            print(
                o.name, len(o.data.vertices), len(o.data.polygons), tuple(round(x, 3) for x in o.dimensions)
            )
    for view in [0, 1, 2, 3, 4, 6]:
        studio.orbit(view)
        studio.render(out / f"clay-{view}.png")


if __name__ == "__main__":
    run()
