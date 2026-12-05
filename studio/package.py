"""Make a self-contained original HOP Studio installer for each ARM32 OS."""
import argparse
import hashlib
from pathlib import Path, PureWindowsPath
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "dist/studio"
BUILD = "150.0.7871.226"
RUNTIMES = {
    "windows-rt81": ("win8-8.1-arm32-thumb2", "6e3b4bca28a8a988a567f0a6ef96bb2fc6496ccafa98057836e5585fa51635d1"),
    "windows-15035": ("win-arm32", "35ab7869fbcc2d9e40c93e349628c5ee96e7f97e4cbd5ef1ffa6857dd5946748"),
}
VENETIUM = "f645fa816763cdea32a565b991f2307ab66a3cb5"

def checksum(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def package(target, cache):
    kind, expected = RUNTIMES[target]
    name = f"venetium-{BUILD}-{kind}"
    archive = cache / (name + ".zip")
    if not archive.exists():
        subprocess.run(["curl", "-fLsS", "--retry", "2", "-o", archive,
                        f"https://github.com/hamed7ir/venetium/releases/download/v1.4/{archive.name}"], check=True)
    if checksum(archive) != expected:
        raise ValueError(f"Unexpected Venetium checksum: {archive}")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        payload = work / "payload"
        payload.mkdir()
        with zipfile.ZipFile(archive) as z:
            z.extractall(payload)
        (payload / name).rename(payload / "runtime")
        host = "HOP-thumb2.exe" if target == "windows-rt81" else "HOP.exe"
        shutil.copy(OUT/host, payload/"HOP.exe")
        shutil.copytree(OUT/"notices", payload/"notices")
        for file in ["LICENSE.txt", "NOTICES.md"]:
            dest = payload/"notices"/("Venetium-" + file)
            subprocess.run(["curl", "-fLsS", "--retry", "2",
                            f"https://raw.githubusercontent.com/hamed7ir/venetium/{VENETIUM}/{file}", "-o", dest], check=True)
        (payload/"notices/SOURCES.txt").write_text(
            "HOP 0.5.6: https://github.com/golbin/hop/tree/v0.5.6\n"
            "rhwp 0.9.1: https://github.com/edwardkim/rhwp/tree/v0.9.1\n"
            f"Venetium v1.4: https://github.com/hamed7ir/venetium/tree/{VENETIUM}\n"
            "Chromium and component notices: chrome://credits in Venetium\n"
            "HOP Studio RT source: https://github.com/che5ya/hop-rt\n"
        )
        files = sorted(p for p in payload.rglob("*") if p.is_file())
        install, remove = [], []
        current = None
        for f in files:
            rel = f.relative_to(payload)
            if current != rel.parent:
                relative = "" if rel.parent == Path(".") else "\\" + str(PureWindowsPath(rel.parent))
                install.append('SetOutPath "$0' + relative + '"')
                current = rel.parent
            install.append(f'File "{f}"')
            if rel != Path("HOP.exe"):
                remove.append('Delete "$INSTDIR\\' + str(PureWindowsPath(rel)) + '"')
        for folder in sorted((p for p in payload.rglob("*") if p.is_dir()), key=lambda p:len(p.parts), reverse=True):
            remove.append('RMDir "$INSTDIR\\' + str(PureWindowsPath(folder.relative_to(payload))) + '"')
        for file, lines in [("files.nsh", install), ("remove.nsh", remove)]:
            (work/file).write_text("\n".join(lines)+"\n")
        output = OUT / f"HOP-Studio-0.5.6-{target}-arm32-Setup.exe"
        subprocess.run([sys.executable, ROOT/"scripts/arm-installer.py", "--script", ROOT/"studio/setup.nsi",
                        "--shortcut-target", r"%LOCALAPPDATA%\Programs\HOP Studio RT\HOP.exe",
                        "--define", f"OUTPUT={output}", "--define", f"INSTALL_FILES={work/'files.nsh'}",
                        "--define", f"REMOVE_FILES={work/'remove.nsh'}"], check=True)
        subprocess.run([sys.executable, ROOT/"scripts/verify-pe.py", output], check=True)
        return output

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--runtime-cache", type=Path, required=True)
    args = parser.parse_args()
    args.runtime_cache.mkdir(parents=True,exist_ok=True)
    packages = [package(target, args.runtime_cache.resolve()) for target in RUNTIMES]
    (OUT/"SHA256SUMS").write_text("".join(f"{checksum(p)}  {p.name}\n" for p in packages))
