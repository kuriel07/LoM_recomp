#!/bin/sh
# Build OpenH264 v2.4.1 (BSD-2) static decoder libs for Linux x86_64.
# Needs: gcc, g++, make, nasm.  Result: libdecoder.a, libcommon.a -> copy to runtime/oh264/lin/
set -e
git clone --depth 1 --branch v2.4.1 https://github.com/cisco/openh264.git
cd openh264
make -j"$(nproc)" OS=linux ARCH=x86_64 BUILDTYPE=Release USE_ASM=Yes CFLAGS_OPT="-O3 -fPIC" libraries
mkdir -p ../out && cp libdecoder.a libcommon.a ../out/
echo "done: $(pwd)/../out"
