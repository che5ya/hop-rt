#!/usr/bin/env bash
# Requires Rust 1.93.1 + rust-src, the msvcrt build of LLVM-MinGW, and msitools.
set -euo pipefail
cd "$(dirname "$0")/.."
case "$(rustc --version)" in
    "rustc 1.93.1 "*) ;;
    *) echo "Rust 1.93.1 is required by the pinned target specification." >&2; exit 1;;
esac
export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-$PWD/target}"
mkdir -p "$CARGO_TARGET_DIR" dist
python3 scripts/prepare-engine.py
python3 scripts/arm-std.py "$CARGO_TARGET_DIR/hop-rust-src"
# Cargo 1.93.1's build-std source override. Scope it to our private rust-src.
export __CARGO_TESTS_ONLY_SRC_ROOT="$CARGO_TARGET_DIR/hop-rust-src/library"
export HOP_REAL_CC
HOP_REAL_CC=$(command -v armv7-w64-mingw32-clang)
export CC_armv7_rt="$HOP_REAL_CC" AR_armv7_rt=armv7-w64-mingw32-ar
scripts/arm-builtins.sh "$CARGO_TARGET_DIR/hop-abi" "$HOP_REAL_CC"
export HOP_ABI_LIB="$CARGO_TARGET_DIR/hop-abi/libhop_arm_abi.a"
mkdir -p "$CARGO_TARGET_DIR/hop-link"
ln -sf "$PWD/scripts/arm-link.sh" "$CARGO_TARGET_DIR/hop-link/armv7-w64-mingw32-clang"
export PATH="$CARGO_TARGET_DIR/hop-link:$PATH"
RUSTC_BOOTSTRAP=1 cargo build --locked --release --target toolchain/armv7-rt.json -Z build-std=std,panic_abort
llvm-strip -o dist/HOP.exe "$CARGO_TARGET_DIR/armv7-rt/release/hop-rt.exe"
python3 scripts/verify-pe.py dist/HOP.exe
mkdir -p dist/fonts
cp assets/NotoSansKR-Regular.ttf dist/fonts/
python3 scripts/notices.py > dist/LICENSES.txt
scripts/package.sh
