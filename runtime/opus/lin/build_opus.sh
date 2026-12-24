#!/bin/sh
# Build libopus v1.5.2 (BSD-3) as a static lib for Linux. Needs: gcc, make, cmake.
# Result: out/libopus.a -> copy to runtime/opus/lin/
set -e
git clone --depth 1 --branch v1.5.2 https://github.com/xiph/opus.git
cd opus && mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF \
  -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF
make -j"$(nproc)"
mkdir -p ../../out && cp libopus.a ../../out/
echo "done: $(cd ../../out && pwd)/libopus.a"
