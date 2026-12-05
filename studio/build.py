"""Build the original HOP Studio frontend and its Windows ARMNT application host."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HOP = "17dcacfae0a01e5b8ce16b035c2fa9cbc4971d89"
RHWP = "981ce66b4183b13c1a3b5907e04a8969c8c42034"
OUT = ROOT / "dist" / "studio"

def archive(repo, tree, dest, prefix=""):
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryFile() as bundle:
        subprocess.run(["git", "-C", repo, "archive", f"--prefix={prefix}", tree], check=True, stdout=bundle)
        bundle.seek(0)
        with tarfile.open(fileobj=bundle) as tar:
            tar.extractall(dest, filter="data")

def frontend(hop, rhwp, checkout, run_tests=False):
    archive(hop, HOP, checkout)
    submodule = subprocess.check_output(["git", "-C", hop, "ls-tree", HOP, "third_party/rhwp"], text=True)
    if RHWP not in submodule:
        raise ValueError("HOP's pinned rhwp submodule does not match")
    for folder in ["rhwp-studio", "rhwp-shared", "assets/fonts"]:
        archive(rhwp, f"{RHWP}:{folder}", checkout / "third_party/rhwp", prefix=folder + "/")
    studio = checkout / "apps/studio-host"
    source = studio / "src/main.ts"
    text = source.read_text()
    entry = "\ninitialize();"
    if text.count(entry) != 1:
        raise ValueError("Expected HOP's Studio initialization entry")
    shutil.copy2(ROOT / "studio/open-document.ts", source.with_name("rt-open-document.ts"))
    shutil.copy2(ROOT / "studio/file-pickers.ts", source.with_name("rt-file-pickers.ts"))
    source.write_text("import { installWindowsFilePickers } from './rt-file-pickers';\n"
                      "installWindowsFilePickers();\n"
                      "import { openLaunchDocument } from './rt-open-document';\n" +
                      text.replace(entry, "\ninitialize().then(() => openLaunchDocument(loadFile))"
                                          ".catch(error => { sbMessage().textContent = String(error); });"))
    subprocess.run(["git", "apply", ROOT/"studio/pdf-print.patch"], cwd=checkout, check=True)
    subprocess.run(["git", "apply", ROOT/"studio/native-files.patch"], cwd=checkout, check=True)
    for args in [["install", "--frozen-lockfile"], ["--filter", "@golbin/hop-studio-host", "build"]]:
        subprocess.run(["corepack", "pnpm", *args], cwd=checkout, check=True)
    if run_tests:
        subprocess.run(["corepack", "pnpm", "--filter", "@golbin/hop-studio-host", "test"], cwd=checkout, check=True)
    return studio / "dist"

def compile_host(site, work):
    OUT.mkdir(parents=True, exist_ok=True)
    mime = {".js":"text/javascript", ".html":"text/html; charset=utf-8", ".css":"text/css",
            ".wasm":"application/wasm", ".woff2":"font/woff2", ".svg":"image/svg+xml", ".ico":"image/x-icon"}
    rc = [f'1 ICON "{ROOT / "win32/hop.ico"}"', f'1 24 "{ROOT / "win32/hop.manifest"}"']
    rows = []
    for i, p in enumerate(sorted(x for x in site.rglob("*") if x.is_file()), 100):
        name = "/" + p.relative_to(site).as_posix()
        rows.append(f'    {{{json.dumps(name)}, {json.dumps(mime[p.suffix])}, {i}}},')
        rc.append(f'{i} RCDATA "{p}"')
    (work / "studio-assets.h").write_text("static const Asset assets[] = {\n" + "\n".join(rows) + "\n};\n")
    (work / "studio.rc").write_text("\n".join(rc) + "\n")
    subprocess.run(["armv7-w64-mingw32-windres", work/"studio.rc", "-O", "coff", "-o", work/"studio.o"], check=True)
    compiler = ["armv7-w64-mingw32-clang", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Os",
                    "-municode", "-mwindows", "-D_WIN32_WINNT=0x0603", "-I", work,
                    "-Wl,--major-os-version,6,--minor-os-version,3,--major-subsystem-version,6,--minor-subsystem-version,3",
                    ROOT/"studio/launcher.c", ROOT/"studio/file-dialogs.c", work/"studio.o", "-lcomdlg32", "-lws2_32", "-lshell32", "-lole32",
                    "-s"]
    for name, flags in [("HOP.exe", []), ("HOP-thumb2.exe", ["-DHOP_THUMB2_RUNTIME"])]:
        subprocess.run([*compiler, *flags, "-o", OUT/name], check=True)
        subprocess.run(["python3", ROOT/"scripts/verify-pe.py", OUT/name], check=True)

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--hop", type=Path, required=True, help="golbin/hop Git checkout containing v0.5.6")
    parser.add_argument("--rhwp", type=Path, required=True, help="edwardkim/rhwp Git checkout containing v0.9.1")
    parser.add_argument("--web-output", type=Path, help="Also copy the packaged editor assets here for browser testing")
    parser.add_argument("--test", action="store_true", help="Run HOP's Studio unit tests before packaging")
    args = parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        site = frontend(args.hop.resolve(), args.rhwp.resolve(), work/"hop", args.test)
        if args.web_output:
            shutil.copytree(site, args.web_output)
        compile_host(site, work)
        notices = OUT/"notices"
        notices.mkdir(exist_ok=True)
        for source, name in [(work/"hop/LICENSE","HOP-MIT.txt"),(work/"hop/assets/fonts/FONTS.md","HOP-fonts.md"),
                             (work/"hop/apps/studio-host/vendor/rhwp-core/LICENSE","rhwp-MIT.txt"),
                             (ROOT/"licenses/NSIS.txt","NSIS.txt")]:
            shutil.copyfile(source, notices/name)
        shutil.copytree(work/"hop/third_party/rhwp/assets/fonts/licenses", notices/"fonts", dirs_exist_ok=True)
