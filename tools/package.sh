#!/bin/sh
# Assembles out/GVidra-<version>.levipack from the build. Signs it when
# GVIDRA_KEY points to the private key.
set -e
cd "$(dirname "$0")/.."
NDK="${ANDROID_NDK:-${ANDROID_NDK_LATEST_HOME:-$ANDROID_NDK_HOME}}"
VERSION=$(sed -n 's/.*"version": *"\([^"]*\)".*/\1/p' manifest.json | head -1)
rm -rf out/package && mkdir -p out/package/assets/video/menu out/package/assets/image out/package/config
"$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip --strip-unneeded -o out/package/libGVidra.so build/libGVidra.so
cp manifest.json icon.png LICENSE NOTICE CHANGELOG.md README.md gvidra_public.pem out/package/
cp -r override layouts out/package/
cp videos/aurora.mp4 out/package/assets/video/menu/
cp config/config.schema.json out/package/config/
[ -n "$GVIDRA_KEY" ] && tools/sign.sh out/package "$GVIDRA_KEY"
rm -f "out/GVidra-$VERSION.levipack"
(cd out/package && zip -qr "../GVidra-$VERSION.levipack" .)
echo "out/GVidra-$VERSION.levipack"
