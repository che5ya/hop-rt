"""Compile NSIS 3.11's Unicode installer runtime for Windows ARMNT."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import uuid
import subprocess
import sys
import tarfile
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("--script", type=Path)
parser.add_argument("--shortcut-target", default=r"%LOCALAPPDATA%\Programs\HOP RT\HOP.exe")
parser.add_argument("--define", action="append", default=[])
args = parser.parse_args()

root = Path(__file__).resolve().parents[1]
work = Path(os.environ.get("CARGO_TARGET_DIR", root / "target")).resolve() / "nsis-arm"
work.mkdir(parents=True, exist_ok=True)
tag = "c4f43c5a7fe2eb717f4e8fb2db7e0b1de4266ba1"
digest = "a9af4585566e4172eb25f1feec2c225f7577925dd23a5f82ccd01848fa582a0b"
src = work / f"nsis-{tag}" / "Source"
if not src.is_dir():
    with tempfile.TemporaryDirectory(dir=work) as temp:
        path = Path(temp, "nsis.tar.gz")
        subprocess.run(["curl", "-fsSL", f"https://codeload.github.com/kichik/nsis/tar.gz/{tag}",
                        "-o", path], check=True)
        with path.open("rb") as archive:
            if hashlib.file_digest(archive, "sha256").hexdigest() != digest:
                raise SystemExit("NSIS archive checksum mismatch")
        with tarfile.open(path) as archive:
            archive.extractall(temp, filter="data")
        Path(temp, src.parent.name).rename(src.parent)

# Match the host compiler's bytecode and header layout. The directory slot
# used by makensis for Unicode 32-bit stubs is named x86-unicode in 3.11.
info = subprocess.check_output(["makensis", "-HDRINFO"], text=True)
symbols = dict(field.partition("=")[::2] for field in
               info.split("Defined symbols: ")[1].strip().split(","))
version = symbols["NSIS_VERSION"].split("-")[0]
if version not in ("v3.11", "3.11") or symbols.get("NSIS_PTR_SIZE") != "4":
    raise SystemExit("Use NSIS 3.11 with its 32-bit Unicode default target.")
data = work / "data"
for folder in ["Stubs", "Contrib/Language files"]:
    (data / folder).mkdir(parents=True, exist_ok=True)
nsis_home = Path(symbols["NSISDIR"])
shutil.copyfile(nsis_home / "Stubs/uninst", data / "Stubs/uninst")
for name in ["English.nlf", "Korean.nlf"]:
    shutil.copyfile(nsis_home / "Contrib/Language files" / name,
                    data / "Contrib/Language files" / name)
header = [f"#define {key} {value}" for key, value in symbols.items()
          if key.startswith(("NSIS_CONFIG_", "NSIS_SUPPORT_", "NSIS_MAX_", "NSIS_LOCKWINDOW_"))]
header += ['#define NSIS_DEFAULT_LANG 1033', '#define NSIS_VARS_SECTION ".ndata"']
(work / "nsis-sconf.h").write_text("\n".join(header) + "\n")
cc = os.environ.get("HOP_REAL_CC") or shutil.which("armv7-w64-mingw32-clang")
defs = ["-DUNICODE", "-D_UNICODE", "-D_WIN32_IE=0x0500", "-DEXEHEAD", "-DNSISCALL=",
        "-DNSIS_COMPRESS_USE_ZLIB", "-DZEXPORT=__stdcall", "-DWIN32_LEAN_AND_MEAN",
        "-D_WIN32_WINNT=0x0603", "-I", str(work), "-I", str(src), "-I", str(src / "exehead")]
sources = [src / "exehead" / f"{name}.c" for name in
           ("bgbg", "components", "exec", "fileform", "Main", "plugin", "Ui", "util")]
sources += [src / "crc32.c", src / "zlib/INFBLOCK.C"]
objects = []
for source in sources:
    obj = work / (source.stem + ".o")
    subprocess.run([cc, "-x", "c", "-Os", "-Wno-incompatible-pointer-types",
                    "-Wno-string-plus-int", *defs, "-c", source, "-o", obj], check=True)
    objects.append(obj)
# NSIS edits the last two sections of its PE at package time. Reserve a
# stable section for Thumb base relocations before those sections.
reserve = work / "reloc-slot.s"
reserve.write_text('.section .hfixup,"dr"\n.space 8192\n')
reserve_object = work / "reloc-slot.o"
subprocess.run([cc, "-c", reserve, "-o", reserve_object], check=True)
objects.append(reserve_object)
res = work / "resources.o"
subprocess.run(["armv7-w64-mingw32-windres", *defs, src / "exehead/resource.rc", "-o", res], check=True)
stub = data / "Stubs/zlib-x86-unicode"
subprocess.run([cc, "-mwindows", "-nostartfiles", "-Wl,-e,NSISWinMainNOCRT,--major-os-version,6,"
                "--minor-os-version,3,--major-subsystem-version,6,--minor-subsystem-version,3",
                "-s", "-o", stub.with_suffix(".exe"), *objects, res, "-ladvapi32", "-lshell32", "-lole32", "-lcomdlg32",
                "-lcomctl32", "-luser32", "-lgdi32", "-lkernel32", "-luuid"], check=True)
stub.with_suffix(".exe").replace(stub)
subprocess.run([sys.executable, root / "scripts/nsis-relocations.py", stub], check=True)
# MS-SHLLINK environment-target link for trimmed systems that lack the
# ShellLink COM class. Normally Windows creates the Start menu link itself.
link = work / "start-menu.lnk"
target = args.shortcut_target
header = struct.pack("<I16sIIQQQIiIHHII", 76,
                     uuid.UUID("00021401-0000-0000-c000-000000000046").bytes_le,
                     0x02000280, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0)
environment = struct.pack("<II260s520sI", 0x314, 0xa0000001,
                          target.encode("ascii"), target.encode("utf-16le"), 0)
link.write_bytes(header + environment)
subprocess.run(["makensis", "-V2", "-NOCONFIG", f"-DLINK_TEMPLATE={link}",
                *["-D" + item for item in args.define], args.script or root / "win32/setup.nsi"],
               env=dict(os.environ, NSISDIR=str(data)), check=True)
