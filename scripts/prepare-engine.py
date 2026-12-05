"""Stage the pinned published rhwp sources and the Windows SChannel change."""
from pathlib import Path
import hashlib
import os
import subprocess
import tarfile
import tempfile

root = Path("target/upstream")
root.mkdir(parents=True, exist_ok=True)
def prepare(name, version, checksum, patch_name):
    version = f"{name}-{version}"
    patch = Path("toolchain",patch_name).resolve()
    stamp = checksum + ":" + hashlib.sha256(patch.read_bytes()).hexdigest()
    dest = root / version
    if (dest / ".hop-source").exists() and (dest / ".hop-source").read_text() == stamp:
        return
    if dest.exists():
        raise SystemExit(f"Move the previous generated source at {dest} before refreshing it.")
    with tempfile.TemporaryDirectory(dir=root) as temp:
        stage = Path(temp)
        archive = stage / f"{name}.crate"
        subprocess.run(["curl","--fail","--silent","--show-error","--location",
                        f"https://static.crates.io/crates/{name}/{version}.crate","-o",archive],check=True)
        if hashlib.file_digest(archive.open("rb"),"sha256").hexdigest() != checksum:
            raise SystemExit("source archive checksum mismatch")
        with tarfile.open(archive) as f:
            f.extractall(stage, filter="data")
        source = stage / version
        subprocess.run(["patch","-p1","-i",patch],cwd=source,check=True)
        (source / ".hop-source").write_text(stamp)
        os.rename(source, dest)

prepare("rhwp","0.9.1","d97b7c0c1c602dd5cf25907c3dd2db753c78c381cecb129f26b828e349e4a5d0","rhwp-schannel.patch")
prepare("windows-sys","0.61.2","ae137229bcbd6cdf0f7b80a31df61766145077ddf49416a728b02cb3921ff3fc","windows-sys-arm.patch")
prepare("chrono","0.4.45","1aa79e62e7697b8e29b513a68abacf485adcd1fe8284a4316c5ae868e6633327","chrono-arm-timezone.patch")
