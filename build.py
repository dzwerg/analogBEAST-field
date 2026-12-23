"""Rebuild and verify the checked-in Blackfin pack using a separate SDK."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
src = root / "analogbeast_field"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("sdk", type=Path)
sdk = parser.parse_args().sdk.resolve()
sys.path.insert(0, str(sdk / "tools"))
import pack_build


def tool(*args):
    subprocess.run([sys.executable, "-I", "tools/pack_build.py", *args], cwd=sdk, check=True)


def build(stage):
    recipe = json.loads((src / "recipe.json").read_text())
    recipe["sources"] = [(root / path).as_posix() for path in recipe["sources"]]
    spec = stage / "recipe.json"
    card = stage / "analogbeast_field_card.s"
    recipe["sources"][1] = card.as_posix()
    spec.write_text(json.dumps(recipe))
    for sound in recipe["card"]["asks"][0]["sounds"]:
        shutil.copy(src / sound["file"], stage)
    tool("card", "--recipe", spec, "--out", card)
    # Stabilize the generator's source comment across temporary directories.
    card.write_text(card.read_text().replace(str(spec), "analogbeast_field/recipe.json"))
    output = stage / "analogbeast.pack"
    tool("build3", "--recipe", spec, "--profile", "profiles/op1f-1.7.3.json",
         "--build-dir", stage, "--out", output)
    tool("check", "--pack", output)
    data = output.read_bytes()
    info, body, _ = pack_build.parse3(data)
    base_data = (sdk / "builder/base.pack").read_bytes()
    base, _, _ = pack_build.parse3(base_data)
    missing = set(dict(info["lists"]["imports"])) - set(dict(base["lists"]["exports"]))
    if missing or info["os_id"] != base["os_id"] or info["entries"]:
        raise ValueError(f"Base/OS mismatch or unresolved imports {missing}")
    for sound in recipe["card"]["asks"][0]["sounds"]:
        if (stage / sound["file"]).read_bytes() not in body:
            raise ValueError(sound["name"])
    # Compare loader relocation against a fresh link at the actual position
    # behind this base, including all resolved symbol addresses.
    profile = json.loads((sdk / "profiles/op1f-1.7.3.json").read_text())
    pack_build.use_profile(profile)
    files = [base_data, data]
    places = pack_build.places_of(files)
    exports = pack_build.offered_names([pack_build.parse(f) for f in files], places)
    objects = pack_build.recipe_objects(pack_build.read_recipe(spec), str(stage), compile_them=False)
    imports = dict(info["lists"]["imports"])
    _, linked = pack_build.link3(objects, places[1], str(stage / "placed"), imports,
                                  {key: exports[key] for key in imports}, keep=False)
    if pack_build.image(info, body, places[1], exports.get) != linked + bytes(-len(linked) % 4):
        raise ValueError("Loader and Blackfin linker disagree")
    print("base", base["version"], "SHA256", hashlib.sha256(data).hexdigest())
    return data


with tempfile.TemporaryDirectory(dir=root) as a, tempfile.TemporaryDirectory(dir=root) as b:
    if build(Path(a)) != build(Path(b)):
        raise ValueError("Non-reproducible pack")
    for filename, dest in [("analogbeast_field_card.s", src), ("analogbeast.pack", root)]:
        (Path(a) / filename).replace(dest / filename)
