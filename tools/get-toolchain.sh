#!/bin/sh
# get-toolchain.sh - downloads what building APEX-DOS needs into ./toolchain (Linux x86-64).
#   OpenWatcom v2 (the 16-bit C compiler), JWasm (built from source), UPX.
# NASM, Python 3, gcc and make come from your Linux distribution.
set -e
cd "$(dirname "$0")/.."
mkdir -p toolchain && cd toolchain
if [ ! -x ow/binl64/wcc ]; then
    echo "Downloading OpenWatcom v2..."
    curl -sL -o ow.tar.xz https://github.com/open-watcom/open-watcom-v2/releases/download/Current-build/ow-snapshot.tar.xz
    mkdir -p ow && tar xJf ow.tar.xz -C ow && rm ow.tar.xz
fi
if [ ! -x jwasm/jwasm ]; then
    echo "Building JWasm..."
    rm -rf jwasm-src && git clone -q --depth 1 https://github.com/Baron-von-Riedesel/JWasm jwasm-src
    make -s -C jwasm-src -f GccUnix.mak >/dev/null
    mkdir -p jwasm && cp jwasm-src/build/GccUnixR/jwasm jwasm/ && rm -rf jwasm-src
fi
if [ ! -x upx/upx ]; then
    echo "Downloading UPX..."
    curl -sL -o upx.tar.xz https://github.com/upx/upx/releases/download/v4.2.4/upx-4.2.4-amd64_linux.tar.xz
    tar xJf upx.tar.xz && rm upx.tar.xz && mv upx-4.2.4-amd64_linux upx
fi
echo "Toolchain ready in $(pwd)."
