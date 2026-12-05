#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 scripts/prepare-engine.py
export HOP_RT_FIXTURES="${HOP_RT_FIXTURES:-$PWD/target/fixtures}"
base=https://raw.githubusercontent.com/edwardkim/rhwp/981ce66b4183b13c1a3b5907e04a8969c8c42034/samples
while read -r hash name; do
    path="$HOP_RT_FIXTURES/$name"
    if ! test -f "$path"; then
        mkdir -p "$(dirname "$path")"
        curl -fsSL "$base/$name" -o "$path"
    fi
    printf '%s  %s\n' "$hash" "$path" | sha256sum -c -
done <<'HASHES'
ee72c16067013e110528375f04b2d123a8c4b0eaa9fee35fb39983614791e7e9 basic/english.hwp
a8c41628c068aa9266c742153aebde21296667235d6569c89c3e8915470e0f3d title-table-then-inline-table.hwpx
59d4bed335b9552fe78fa68d2a56f7cfa3d586bcdeaaba839af80df13f3e08dc hwp3-sample16-hwp5-2024-password-123456.hwp
93e7a62565e0f3efa4feee2812aaf518347dbbcc09d2f26a0d9385f9a4e26060 HWP5-password-123456.hwpx
HASHES
cargo test --release --locked fixture_tests::upstream_documents -- --ignored --exact --nocapture
