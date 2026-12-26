#!/bin/bash
set -euo pipefail
root=$(cd "$(dirname "$0")" && pwd)
rev=8488d50bbc52ada419f972adb8625a20d0d096a5
mkdir -p "$root/build/linux"
cd "$root/build/linux"
if [ ! -f Makefile ]; then
  curl --retry 3 -fLsS "https://codeload.github.com/AsahiLinux/linux/tar.gz/$rev" | tar -xz --strip-components=1
fi
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- KBUILD_BUILD_USER=ubuntu KBUILD_BUILD_HOST=neo
KCONFIG_ALLCONFIG="$root/j700.config" make allnoconfig
make -j"$(nproc)" Image apple/t8140-j700.dtb
cp .config ../kernel.config
cp arch/arm64/boot/Image arch/arm64/boot/dts/apple/t8140-j700.dtb ../
for opt in ARCH_APPLE ARM64_16K_PAGES APPLE_AIC RD_GZIP BINFMT_ELF BINFMT_SCRIPT DEVTMPFS SERIAL_SAMSUNG_CONSOLE; do
  grep -qx "CONFIG_$opt=y" .config || { echo "Missing $opt"; exit 1; }
done
! grep -q '^CONFIG_NVME_APPLE=y' .config
