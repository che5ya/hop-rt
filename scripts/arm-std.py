"""Prepare a private rust-src tree selecting LLVM-MinGW's native ARM SEH ABI."""
from pathlib import Path
import shutil
import subprocess
import sys

source = Path(subprocess.check_output(["rustc","--print","sysroot"],text=True).strip())/"lib/rustlib/src/rust"
dest = Path(sys.argv[1])
patch = Path("toolchain/rust-1.93.1-arm-seh.patch").resolve()
if (dest/"hop-patch").is_file() and (dest/"hop-patch").read_bytes() == patch.read_bytes():
    raise SystemExit(0)
if dest.exists():
    raise SystemExit(f"Move the previous generated rust-src tree at {dest} before rebuilding.")
shutil.copytree(source,dest,symlinks=True)
subprocess.run(["patch","-p1","-i",patch],cwd=dest,check=True)
(dest/"hop-patch").write_bytes(patch.read_bytes())
