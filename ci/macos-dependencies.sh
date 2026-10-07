#!/bin/sh

set -e

VLCKIT_RELEASE="4.0-20260929-1631"
VLCKIT_SHA256="f37c8dbdd4427d1a3f5d75dc4b8bd1ae863cef4426f9a405a2fd1c5c9012f1fb"

if [ $# -ne 1 ]; then
    echo "usage: $0 dest_folder"
    exit 1
fi

DEPS_DIR=$(mkdir -p "$1" && cd "$1" && pwd)
VLCKIT_DIR=$DEPS_DIR/VLCKit
PKGCONFIG_DIR=$DEPS_DIR/pkgconfig
DOWNLOAD_DIR=$(mktemp -d)
trap 'rm -rf "$DOWNLOAD_DIR"' EXIT

if [ ! -d "$VLCKIT_DIR/VLCKit.framework" ]; then
    curl -fsSL -o "$DOWNLOAD_DIR/VLCKit.zip" \
        "https://download.videolan.org/cocoapods/unstable/VLCKit-$VLCKIT_RELEASE.zip"
    echo "$VLCKIT_SHA256  $DOWNLOAD_DIR/VLCKit.zip" | shasum -a 256 -c
    unzip -q "$DOWNLOAD_DIR/VLCKit.zip" \
        'VLCKit.xcframework/macos-arm64_x86_64/VLCKit.framework/*' -d "$DOWNLOAD_DIR"
    mkdir -p "$VLCKIT_DIR"
    mv "$DOWNLOAD_DIR/VLCKit.xcframework/macos-arm64_x86_64/VLCKit.framework" "$VLCKIT_DIR/"
fi

mkdir -p "$PKGCONFIG_DIR"

cat > "$PKGCONFIG_DIR/libvlc.pc" << EOF
prefix=$VLCKIT_DIR
includedir=\${prefix}/VLCKit.framework/Headers

Name: libvlc
Description: libvlc from the macOS VLCKit framework
Version: 4.0.0
Cflags: -I\${includedir}
Libs: -F\${prefix} -framework VLCKit -Wl,-rpath,\${prefix}
EOF
