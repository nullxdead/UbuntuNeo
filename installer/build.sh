#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
app="build/WinNeo Installer.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp build/RamBase.efi build/Probe.efi build/WinNeo.efi "$app/Contents/Resources/"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>WinNeo</string>
<key>CFBundleIdentifier</key><string>io.github.nullxdead.WinNeoInstaller</string>
<key>CFBundleName</key><string>WinNeo Installer</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.2.0</string>
<key>CFBundleVersion</key><string>5</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
</dict></plist>
PLIST
clang -arch arm64 -mmacosx-version-min=13.0 -fobjc-arc -framework Cocoa -framework IOKit installer/main.m -o "$app/Contents/MacOS/WinNeo"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
ditto -c -k --keepParent "$app" build/WinNeo-Installer-macOS-arm64.zip
clang -fobjc-arc -framework Cocoa -framework IOKit installer/test.m -o build/installer-test
build/installer-test "$(mktemp -d "$PWD/build/fat-test.XXXXXX")"
