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
if ! git apply -R --check "$project/j700.patch" 2>/dev/null; then
    git apply -R --check "$project/neo.patch" 2>/dev/null || git apply "$project/neo.patch"
    git apply "$project/j700.patch"
fi
git apply -R --check "$project/drivers/ans/m1n1.patch" 2>/dev/null || git apply "$project/drivers/ans/m1n1.patch"
cp "$project/drivers/ans/readback.h" "$project/drivers/ans/j700_ans.h" "$project/aic3.h" "$project/j700.h" src/
cp ../m1n1/src/mcc.c src/
cp "$project/route.h" src/
git apply -R --check "$project/no-payload.patch" 2>/dev/null || git apply "$project/no-payload.patch"
make -j6 TOOLCHAIN=/usr/bin/ LLDDIR=/usr/bin/ LD="$zig ld.lld" OBJCOPY="$obj" EXTRA_CFLAGS="-DTARGET=T8140 -DT6032=0x6032"
cp build/m1n1.macho "$project/build/"
cd "$project"
cd "${WORK:-$project/build}"
if [ ! -d edk2/.git ]; then
    git init -q edk2
    git -C edk2 sparse-checkout set MdePkg/Include
    git -C edk2 remote add origin https://github.com/tianocore/edk2
    git -C edk2 fetch --filter=blob:none --depth=1 origin 09876a7a36445b4ee292264c069fb64ec8590a70
    git -C edk2 checkout -q --detach FETCH_HEAD
fi
test "$(git -C edk2 rev-parse HEAD)" = 09876a7a36445b4ee292264c069fb64ec8590a70
inc=$PWD/edk2/MdePkg/Include
cd "$project"
clang -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c loader.c -o build/loader.obj
"$zig" lld-link /machine:arm64 /subsystem:efi_application /entry:entry /nodefaultlib /timestamp:0 /out:build/WinNeo.efi build/loader.obj
clang -DWINNEO_PROBE -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c loader.c -o build/probe.obj
"$zig" lld-link /machine:arm64 /subsystem:efi_application /entry:entry /nodefaultlib /timestamp:0 /out:build/Probe.efi build/probe.obj
python3 tables.py
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" test.c -o build/test
build/test
file build/m1n1.macho build/WinNeo.efi
clang -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c firmware.c -o build/WinNeoAcpi.obj
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" firmware_test.c -o build/firmware_test
build/firmware_test
shasum -a 256 build/{m1n1.macho,WinNeo.efi,Probe.efi,APIC.bin,GTDT.bin,FACP.bin,DSDT.aml,WinNeoAcpi.obj} >build/SHA256SUMS
python3 tree_test.py
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" map_test.c -o build/map_test
build/map_test
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" trace_test.c -o build/trace_test
build/trace_test
clang -target aarch64-pc-windows-msvc -ffreestanding -fno-stack-protector -O2 -Wall -Werror -c drivers/ans/ans.c -o build/WinNeoAns.obj
clang -O2 -Wall -Werror drivers/ans/{ans,test}.c -o build/ans-test
build/ans-test
shasum -a 256 build/WinNeoAns.obj >>build/SHA256SUMS
for dll in kernel32 advapi32; do
    "$zig" dlltool -m arm64 -d "winpe/$dll.def" -l "build/$dll.lib"
done
clang -target aarch64-windows-gnu -isystem "$(dirname "$zig")/lib/libc/include/any-windows-any" -ffreestanding -fshort-wchar -fno-stack-protector -O2 -c winpe/arrival.c -o build/arrival.obj
"$zig" lld-link /machine:arm64 /subsystem:console /entry:mainCRTStartup /nodefaultlib /timestamp:0 /out:build/WinNeoArrival.exe build/arrival.obj build/kernel32.lib build/advapi32.lib
clang -Wall -Werror winpe/test.c -o build/arrival-test
build/arrival-test
shasum -a 256 build/WinNeoArrival.exe >>build/SHA256SUMS

clang -DWINNEO_RAM -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c loader.c -o build/ram.obj
"$zig" lld-link /machine:arm64 /subsystem:efi_application /entry:entry /nodefaultlib /timestamp:0 /out:build/RamBase.efi build/ram.obj
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" ram_test.c -o build/ram-test
build/ram-test
shasum -a 256 build/RamBase.efi >>build/SHA256SUMS
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" media_test.c -o build/media-test
if [ -n "${WINNEO_MEDIA:-}" ]; then build/media-test "$WINNEO_MEDIA"; fi
clang -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c drivers/ram/disk.c -o build/disk.obj
"$zig" lld-link /machine:arm64 /subsystem:efi_boot_service_driver /entry:entry /nodefaultlib /timestamp:0 /out:build/WinNeoDisk.efi build/disk.obj
clang -DWINNEO_RAM -DWINNEO_SPLIT -target aarch64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -O2 -I"$inc" -I"$inc/AArch64" -c loader.c -o build/lite.obj
"$zig" lld-link /machine:arm64 /subsystem:efi_application /entry:entry /nodefaultlib /timestamp:0 /out:build/WinNeoLite.efi build/lite.obj
shasum -a 256 build/WinNeo{Lite,Disk}.efi >>build/SHA256SUMS
clang -O2 drivers/ram/test.c -o build/fat-check
build/fat-check
clang -fshort-wchar -I"$inc" -I"$inc/AArch64" drivers/ram/efi_test.c -o build/disk-test
if [ -n "${WINNEO_IMG:-}" ]; then build/disk-test "$WINNEO_IMG"; fi

clang -O2 -Wall -Werror irq_test.c -o build/irq-test
build/irq-test

clang -std=c11 -Wall -Werror drivers/ans/readback_test.c -o build/readback-test
build/readback-test
