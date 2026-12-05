"""Collect the notices of the libraries linked into the ARM binary."""
import json
import os
from pathlib import Path
import subprocess


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def emit(path):
    print(f"\n--- {path.name} ---\n")
    print(path.read_text(encoding="utf-8", errors="replace"))


for path in sorted(Path("licenses").glob("*.txt")):
    emit(path)

# cargo metadata resolves the actual versioned crate locations, including on
# machines with a custom registry cache. cargo tree limits the list to this target.
os.environ["RUSTC_BOOTSTRAP"] = "1"
target = "toolchain/armv7-rt.json"
meta = json.loads(output("cargo", "metadata", "--format-version", "1", "--locked", "--filter-platform", target))
used = set(output("cargo", "tree", "--locked", "--target", target, "--edges", "normal",
                  "--prefix", "none", "--format", "{p}").replace(" (*)","").splitlines())
for pkg in sorted(meta["packages"], key=lambda p: (p["name"], p["version"])):
    name = f'{pkg["name"]} v{pkg["version"]}'
    if name not in used and not any(line.startswith(name + " (") for line in used):
        continue
    print(f'\n{name}  {pkg.get("license") or ""}\n{pkg.get("repository") or ""}')
    root = Path(pkg["manifest_path"]).parent
    patterns = ["LICENSE*", "COPYING*", "NOTICE*", "UNLICENSE*", "LICENSES/*", "licenses/*.txt"]
    if pkg["name"] == "rhwp":
        patterns += ["THIRD_PARTY_LICENSES.md", "assets/fonts/licenses/LatinModernMath*.txt", "assets/fonts/licenses/LPPL*.txt"]
    texts = {f for pat in patterns for f in root.glob(pat) if f.is_file()}
    if pkg.get("license_file"):
        texts.add(root / pkg["license_file"])
    for f in sorted(texts):
        emit(f)

sysroot = Path(output("rustc", "--print", "sysroot"))
for path in sorted((sysroot/"share/doc/rust/licenses").glob("*.txt")):
    emit(path)
llvm = Path(output("sh", "-c", "command -v llvm-ar")).resolve().parents[1]
emit(llvm / "LICENSE.TXT")
