#!/bin/bash
set -e

echo TAG_VERSION=$TAG_VERSION
echo BUILD_SHA=$BUILD_SHA

$(eval /osxcross/tools/osxcross_conf.sh)

export MACOSX_DEPLOYMENT_TARGET=11.0

dir=$(realpath .)
csound_src=$dir/modules/csound
export DISTRHO_PATH=$dir

[ -x "$csound_src/vcpkg/vcpkg" ] || "$csound_src/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
[ -x "$dir/modules/vcpkg/vcpkg" ] || "$dir/modules/vcpkg/bootstrap-vcpkg.sh" -disableMetrics

for ARCH in x86_64 arm64; do
    # build csound
    csound_build=$dir/build/csound/osxcross-$ARCH/release/_build
    csound_prefix=$dir/build/csound/osxcross-$ARCH/release

    mkdir -p $csound_build
    cd $csound_build

    cmake -DCUSTOM_CMAKE=$dir/platform/osxcross/csound_custom.cmake \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_VERBOSE_MAKEFILE=1 \
        -DCMAKE_INSTALL_PREFIX:PATH=$csound_prefix \
        -DCMAKE_SYSTEM_NAME=Darwin \
        -DUSE_VCPKG=1 \
        -DOSXCROSS_TARGET_DIR=${OSXCROSS_TARGET_DIR} \
        -DOSXCROSS_SDK=${OSXCROSS_SDK} \
        -DOSXCROSS_TARGET=${OSXCROSS_TARGET} \
        -DCMAKE_OSX_ARCHITECTURES=${ARCH} \
        -DBUILD_PLUGINS=OFF \
        -DBUILD_UTILITIES=OFF \
        -DBUILD_TESTS=OFF \
        $csound_src

    cmake --build . --parallel "$(nproc)"
    cmake --install .

    # build csound-distrho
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
        -DCSOUND_PREFIX=$csound_prefix \
        $dir

    cmake --build . --parallel "$(nproc)"
done

rm -rf $dir/build/macos/release
mkdir -p $dir/build/macos/release

$dir/scripts/lipo-dir.py \
    $dir/build/osxcross-arm64/release/bin \
    $dir/build/osxcross-x86_64/release/bin \
    $dir/build/macos/release/bin

if [ -f "$dir/build/osxcross-arm64/release/lv2_ttl_generator" ] && [ -f "$dir/build/osxcross-x86_64/release/lv2_ttl_generator" ]; then
    lipo -create \
        $dir/build/osxcross-arm64/release/lv2_ttl_generator \
        $dir/build/osxcross-x86_64/release/lv2_ttl_generator \
        -output $dir/build/macos/release/lv2_ttl_generator
    zsign -a $dir/build/macos/release/lv2_ttl_generator
    chmod +x $dir/build/macos/release/lv2_ttl_generator
fi

$dir/scripts/lipo-dir.py \
    $dir/build/csound/osxcross-arm64/release/Library/Frameworks/CsoundLib64.framework \
    $dir/build/csound/osxcross-x86_64/release/Library/Frameworks/CsoundLib64.framework \
    $dir/build/macos/release/bin/CsoundLib64.framework

zsign -a $dir/build/macos/release/bin/CsoundLib64.framework/Versions/Current/CsoundLib64
for dylib in $dir/build/macos/release/bin/CsoundLib64.framework/Versions/Current/Resources/Opcodes64/*.dylib; do
    if [ -f "$dylib" ]; then
        zsign -a "$dylib"
        chmod +x "$dylib"
    fi
done
zsign -a $dir/build/macos/release/bin/csound-distrho.lv2/csound-distrho_dsp.dylib
zsign -a $dir/build/macos/release/bin/csound-distrho.lv2/csound-distrho_ui.dylib
zsign -a $dir/build/macos/release/bin/csound-distrho.vst3/Contents/MacOS/csound-distrho
zsign -a $dir/build/macos/release/bin/csound-distrho.clap/Contents/MacOS/csound-distrho
zsign -a $dir/build/macos/release/bin/csound-distrho.component/Contents/MacOS/csound-distrho

chmod +x \
    $dir/build/macos/release/bin/CsoundLib64.framework/Versions/Current/CsoundLib64 \
    $dir/build/macos/release/bin/csound-distrho.lv2/csound-distrho_dsp.dylib \
    $dir/build/macos/release/bin/csound-distrho.lv2/csound-distrho_ui.dylib \
    $dir/build/macos/release/bin/csound-distrho.vst3/Contents/MacOS/csound-distrho \
    $dir/build/macos/release/bin/csound-distrho.clap/Contents/MacOS/csound-distrho \
    $dir/build/macos/release/bin/csound-distrho.component/Contents/MacOS/csound-distrho

cp -f $dir/templates/au/macos/Info.plist $dir/build/macos/release/bin/csound-distrho.component/Contents/Info.plist

cp -a $dir/build/macos/release/bin/CsoundLib64.framework $dir/build/macos/release/bin/csound-distrho.lv2/
mkdir -p $dir/build/macos/release/bin/csound-distrho.vst3/Contents/Frameworks
cp -a $dir/build/macos/release/bin/CsoundLib64.framework $dir/build/macos/release/bin/csound-distrho.vst3/Contents/Frameworks/
mkdir -p $dir/build/macos/release/bin/csound-distrho.clap/Contents/Frameworks
cp -a $dir/build/macos/release/bin/CsoundLib64.framework $dir/build/macos/release/bin/csound-distrho.clap/Contents/Frameworks/
mkdir -p $dir/build/macos/release/bin/csound-distrho.component/Contents/Frameworks
cp -a $dir/build/macos/release/bin/CsoundLib64.framework $dir/build/macos/release/bin/csound-distrho.component/Contents/Frameworks/
