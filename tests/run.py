"""Run from a git clone containing the experimental-v1.3 source revision."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
args = argparse.ArgumentParser(description=__doc__)
args.add_argument("sdk", type=Path)
args.add_argument("web", type=Path)
args.add_argument("vl1", type=Path, help="VL-1-Field checkout")
args.add_argument("--bench", action="store_true")
config = args.parse_args()
rev = "dd6cdc1de329f50190b910adbcdaa527dc46898a"
source = "analogbeast_field/analogbeast_field.cpp"
baseline = subprocess.check_output(["git", "show", rev + ":" + source], cwd=root)
with tempfile.TemporaryDirectory(dir=root) as folder:
    tmp = Path(folder)
    (tmp / "reference.h").write_bytes(baseline.split(b"static void int_text")[0])
    exe = tmp / "host"
    cc = ["g++", "-std=c++14", "-O2", "-Wall", "-Werror", "-Wno-unused-variable",
          "-I", config.sdk.resolve() / "module", "-I", tmp, "-I", root / "analogbeast_field",
          root / "tests/host.cpp", "-o", exe]
    subprocess.run(cc, check=True)
    subprocess.run([exe], check=True)
    if config.bench:
        subprocess.run([exe, "bench"], check=True)
    subprocess.run(["node", root / "tests/exchange.mjs", config.web.resolve(), exe], check=True)
    abi = tmp / "card"
    subprocess.run(["g++", "-m32", "-std=c++14", "-O2", "-DOP1F_HOST", "-ffreestanding",
                    "-nostdlib", "-static", "-fno-stack-protector", "-I", config.vl1.resolve() / "field",
                    "-I", config.sdk.resolve() / "module", root / "tests/card.cpp", root / source,
                    root / "analogbeast_field/analogbeast_field_card.s", "-Wl,-z,noexecstack",
                    "-o", abi], check=True)
    emulator = shutil.which("qemu-i386")
    subprocess.run(([emulator] if emulator else []) + [abi], check=True)
    print("32-bit generated card, SDK more and VL-1 OneKey OK", flush=True)
    # The v1.3 reference left-shifts signed negative audio. C++20 defines
    # these operations. The pack itself builds under the SDK's GNU++11.
    subprocess.run([*cc, "-std=c++20", "-Wno-volatile", "-Wno-deprecated-enum-enum-conversion", "-fsanitize=address,undefined",
                    "-fno-sanitize-recover=all", "-no-pie"], check=True)
    subprocess.run([exe], check=True)
