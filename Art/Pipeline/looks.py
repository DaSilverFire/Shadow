import bpy, os, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio, sculpt, palette, features


def run():
    target = Path(sys.argv[-1])
    target.mkdir(exist_ok=True, parents=True)
    s = studio.setup(500, 5)
    studio.turntable(s, False)
    bank = palette.inks(target / "textures")
    sculpt.primary(bank, studio.group("Shadow  ·  coat"))
    features.details(bank, studio.group("Shadow  ·  face"))
    for view in (0, 1, 2, 3, 4, 5, 6, 7):
        studio.orbit(view)
        studio.render(target / f"proof-{view}.png")


if __name__ == "__main__":
    run()
