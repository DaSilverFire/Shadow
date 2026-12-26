"""Look for ground penetration, frame overflow and excursions in evaluated skin."""

import numpy as np
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy, studio, math
from math import pi, sin, cos, tau


def vertices(obj):
    coords = np.empty(len(obj.data.vertices) * 3, dtype=np.float32)
    obj.data.vertices.foreach_get("co", coords)
    return coords.reshape(-1, 3)


def section(scene):
    graph = bpy.context.evaluated_depsgraph_get()
    return {obj.name: vertices(obj.evaluated_get(graph)) for obj in scene.objects if obj.type == "MESH"}


def limits(geo):
    vs = np.concatenate(list(geo.values()))
    an = np.arange(8) * pi / 4
    pitch = math.radians(studio.ELEVATION)
    projected = vs[:, 0:1] * np.cos(an) + vs[:, 1:2] * np.sin(an)
    h = (vs[:, 2:3] - studio.LIFT) * cos(pitch) + (vs[:, 1:2] * np.cos(an) - vs[:, 0:1] * np.sin(an)) * sin(
        pitch
    )
    extreme = max(abs(np.min(projected)), np.max(projected), abs(np.min(h)), np.max(h))
    return {"floor": round(float(vs[:, 2].min()), 4), "margin": round(0.5 - extreme / studio.WIDTH, 4)}


def stat():
    import build, pose, keyposes

    s, rig, rep = build.character(Path(sys.argv[-1]))
    for fn in [
        keyposes.stand,
        keyposes.seated,
        keyposes.low,
        keyposes.sleeping,
        keyposes.wave,
        lambda: keyposes.wave(-1, True),
        keyposes.bow,
    ]:
        p = fn()
        pose.apply(rig, p, verify=True)
        geo = section(s)
        print("Pose", fn.__name__, limits(geo))
        print(
            " ".join(
                [
                    k.split("  ·")[0] + str(round(float(v[:, 2].min()), 3))
                    for k, v in geo.items()
                    if v[:, 2].min() < 0.68
                ]
            )
        )


if __name__ == "__main__":
    import sys

    stat()
