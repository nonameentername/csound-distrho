#!/bin/bash
set -e

echo TAG_VERSION=$TAG_VERSION
echo BUILD_SHA=$BUILD_SHA

$(eval /osxcross/tools/osxcross_conf.sh)

export MACOSX_DEPLOYMENT_TARGET=11.0

dir=$(realpath .)
export DISTRHO_PATH=$dir

for ARCH in x86_64 arm64; do
    build_dir=$dir/build/osxcross-$ARCH/release

    mkdir -p $build_dir
    cd $build_dir

    cmake -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_VERBOSE_MAKEFILE=1 \
        -DCMAKE_SYSTEM_NAME=Darwin \
        -DOSXCROSS_TARGET_DIR=${OSXCROSS_TARGET_DIR} \
        -DOSXCROSS_SDK=${OSXCROSS_SDK} \
        -DOSXCROSS_TARGET=${OSXCROSS_TARGET} \
        -DCMAKE_OSX_ARCHITECTURES=${ARCH} \
        $dir

    cmake --build . --parallel
done

$dir/scripts/lipo-dir.py \
    $dir/build/osxcross-arm64/release \
    $dir/build/osxcross-x86_64/release \
    $dir/build/macos/release
