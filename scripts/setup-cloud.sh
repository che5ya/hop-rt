#!/usr/bin/env bash
# Install a private cross toolchain into the Debian 13 x86_64 cloud workspace.
set -euo pipefail
root=/workspace/.hop-rt-tools
mkdir -p "$root/downloads" "$root/debs" "$root/apt-lists/partial" "$root/apt-cache/archives/partial"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

archive() {
    local url=$1 expected=$2 name=$3
    if ! test -f "$root/downloads/$name"; then
        curl --retry 2 -fsSL "$url" -o "$work/$name"
        printf '%s  %s\n' "$expected" "$work/$name" | sha256sum -c -
        mv "$work/$name" "$root/downloads/$name"
    else
        printf '%s  %s\n' "$expected" "$root/downloads/$name" | sha256sum -c -
    fi
}

while read -r sha part; do
    name="$part.tar.xz"
    archive "https://static.rust-lang.org/dist/2026-02-12/$name" "$sha" "$name"
    if ! test -f "$root/$part.installed"; then
        tar xf "$root/downloads/$name" -C "$work"
        "$work/$part/install.sh" --prefix="$root/rust" --disable-ldconfig
        touch "$root/$part.installed"
    fi
done <<'RUST'
b9db2636f5a101c4cdaf46a26f8a0c8e4b5767ecdb02ae9c7ccc3ead577732bc rustc-1.93.1-x86_64-unknown-linux-gnu
82c4e41268f1741e4eb68796aeb6ca5042406ae858dd56144155c4ef8d87d8b6 rust-std-1.93.1-x86_64-unknown-linux-gnu
7ade6b2ef03a3b7a614d54df6637a97d18144690bd49daab63bd4b22e0e6bac0 rust-src-1.93.1
dbf12e8fd2a245a6bdd9f6c8df267cb2c25b0c56866ee91d8321337df0a00ddb cargo-1.93.1-x86_64-unknown-linux-gnu
RUST

llvm=llvm-mingw-20261202-msvcrt-ubuntu-22.04-x86_64
archive "https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/$llvm.tar.xz" \
    f3dc5a5eae99d9f4db82caba3905ff2212e1d04d39f84a0c5ce0447608b20917 "$llvm.tar.xz"
if ! test -x "$root/$llvm/bin/armv7-w64-mingw32-clang"; then
    tar xf "$root/downloads/$llvm.tar.xz" -C "$work"
    mv "$work/$llvm" "$root/"
fi

cat > "$root/sources.list" <<'REPOS'
deb [signed-by=/usr/share/keyrings/debian-archive-keyring.gpg] https://deb.debian.org/debian trixie main
REPOS
cat > "$root/apt.conf" <<APT
Dir::Etc::Parts "-";
Dir::Etc::sourceparts "-";
Dir::Etc::sourcelist "$root/sources.list";
Dir::State::lists "$root/apt-lists";
Dir::Cache "$root/apt-cache";
APT
(
    cd "$work"
    export APT_CONFIG="$root/apt.conf"
    apt-get update
    apt-get download nsis nsis-common wixl wixl-data msitools libmsi-1.0-0 libgsf-1-114 libgcab-1.0-0
    for deb in *.deb; do dpkg-deb -x "$deb" "$root/debs"; done
)

cat > "$root/activate" <<'ENV'
export PATH="/workspace/.hop-rt-tools/llvm-mingw-20261202-msvcrt-ubuntu-22.04-x86_64/bin:/workspace/.hop-rt-tools/rust/bin:/workspace/.hop-rt-tools/debs/usr/bin:$PATH"
export LD_LIBRARY_PATH="/workspace/.hop-rt-tools/debs/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export NSISDIR="/workspace/.hop-rt-tools/debs/usr/share/nsis"
export CARGO_HOME="/workspace/.hop-rt-tools/cargo"
ENV
source "$root/activate"
rustc --version
armv7-w64-mingw32-clang --version
wixl --version
makensis -VERSION
