"""Stage Blender's native project files without absolute user paths."""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
from stage import expected
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Animals"))
from importlib.util import spec_from_file_location, module_from_spec

def stage(folders, dest):
    impl = Path(__file__).resolve().parents[1] / "Animals" / "portable.py"
    spec = spec_from_file_location("portable_scenes", impl)
    writer = module_from_spec(spec)
    spec.loader.exec_module(writer)
    for filename in expected():
        name = Path(filename).with_suffix(".blend")
        original = next((f/name for f in folders if (f/name).is_file()), None)
        if original is None:
            raise FileNotFoundError(name)
        writer.copy(original, dest/name)

if __name__=="__main__":
    dest,*sources=map(Path,sys.argv[1:])
    stage(sources,dest)
