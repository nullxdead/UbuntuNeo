#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
project=$PWD
mkdir -p build
cd "${WORK:-$project/build}"
export CARGO_HOME=$PWD/cargo RUSTUP_HOME=$PWD/rustup PATH="$PWD/cargo/bin:$PATH"
fetch() {
    if [ ! -d "$1/.git" ]; then
        git init -q "$1"
        git -C "$1" fetch --depth=1 "https://github.com/$2.git" "$3"
        git -C "$1" checkout -q --detach FETCH_HEAD
    fi
    test "$(git -C "$1" rev-parse HEAD)" = "$3"
}
fetch m1n1_windows NT-for-ASi/m1n1_windows 6dcca4760cd5b1634f3b52f8f741322d6866d991
fetch m1n1 AsahiLinux/m1n1 1c6e5d8914628250709350418546f6bdc426f8cd
test -x zig/ziglang/zig || python3 -m pip install --target zig ziglang==0.14.1
if ! test -x cargo/bin/rustup; then
    curl -fsSL https://static.rust-lang.org/rustup/dist/aarch64-apple-darwin/rustup-init -o rustup-init
    chmod +x rustup-init
    ./rustup-init -y --no-modify-path --profile minimal --default-toolchain 1.94.0 --target aarch64-unknown-none-softfloat
fi
export RUSTUP_TOOLCHAIN=1.94.0
rustup component add llvm-tools
obj="$(rustc --print sysroot)/lib/rustlib/aarch64-apple-darwin/bin/llvm-objcopy"
zig=$PWD/zig/ziglang/zig
cd m1n1_windows
git apply -R --check "$project/neo.patch" 2>/dev/null || git apply "$project/neo.patch"
cp ../m1n1/src/mcc.c src/
cp "$project/route.h" src/
make -j6 TOOLCHAIN=/usr/bin/ LLDDIR=/usr/bin/ LD="$zig ld.lld" OBJCOPY="$obj" EXTRA_CFLAGS="-DTARGET=T8140 -DT6032=0x6032"
cp build/m1n1.macho "$project/build/"
