#!/usr/bin/env bash
# LLVM's Windows ARM helper objects export both Microsoft and ARM EABI names.
# Rust's compiler_builtins already defines the EABI names. Retain the Microsoft
# entry points and rename the private calls inside the seven LLVM objects.
set -euo pipefail
out=$1
cc=$2
mkdir -p "$out"
archive=$("$cc" --print-libgcc-file-name)
objects=()
for unit in floatdidf floatdisf floatundidf fixdfdi fixsfdi fixunsdfdi fixunssfdi; do
    input="$out/$unit-original.o"
    object="$out/$unit.o"
    llvm-ar p "$archive" "$unit.S.obj" > "$input"
    aliases=()
    while read -r address kind symbol; do
        case "$symbol" in
            __aeabi_*|__float*|__fix*) aliases+=(--redefine-sym "$symbol=hop_private_$symbol");;
        esac
    done < <(llvm-nm --defined-only --extern-only "$input")
    llvm-objcopy "${aliases[@]}" "$input" "$object"
    objects+=("$object")
done
llvm-ar rcs "$out/libhop_arm_abi.a" "${objects[@]}"
