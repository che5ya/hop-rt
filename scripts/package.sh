#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../dist"
# wixl uses the 32-bit MSI tables for this pure-file package. Set the ARM
# Template Summary explicitly because wixl 0.106 lacks an ARM switch.
wixl -a x86 -o HOP-RT-arm32.msi ../win32/installer.wxs
msibuild HOP-RT-arm32.msi -s 'HOP RT' 'HOP RT' 'Arm;1033'
msiinfo suminfo HOP-RT-arm32.msi | grep -Fx 'Template: Arm;1033'
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
msiextract -C "$tmp" HOP-RT-arm32.msi
cmp HOP.exe "$(find "$tmp" -type f -name HOP.exe)"
cmp LICENSES.txt "$(find "$tmp" -type f -name LICENSES.txt)"
cmp fonts/NotoSansKR-Regular.ttf "$tmp/HOP RT/fonts/NotoSansKR-Regular.ttf"
python3 -m zipfile -c HOP-RT-arm32-portable.zip HOP.exe LICENSES.txt fonts
sha256sum HOP-RT-arm32-portable.zip HOP.exe HOP-RT-arm32.msi > SHA256SUMS
python3 ../scripts/arm-installer.py
python3 ../scripts/verify-pe.py HOP-RT-arm32-Setup.exe
sha256sum HOP-RT-arm32-Setup.exe >> SHA256SUMS
