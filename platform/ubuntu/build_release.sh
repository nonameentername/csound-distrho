#!/bin/bash
set -e

echo TAG_VERSION=$TAG_VERSION
echo BUILD_SHA=$BUILD_SHA

dir=$(realpath .)

# build csound

csound_src=$dir/modules/csound
csound_build=$dir/build/csound/linux/release/_build
csound_prefix=$dir/build/csound/linux/release

[ -x "$csound_src/vcpkg/vcpkg" ] || "$csound_src/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
[ -x "$dir/modules/vcpkg/vcpkg" ] || "$dir/modules/vcpkg/bootstrap-vcpkg.sh" -disableMetrics

mkdir -p $csound_build
cd $csound_build

cmake -DCUSTOM_CMAKE=$dir/platform/ubuntu/csound_custom.cmake \
    -DCMAKE_INSTALL_PREFIX:PATH=$csound_prefix \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_VERBOSE_MAKEFILE=1 \
    -DUSE_VCPKG=1 \
    -DBUILD_JAVA_INTERFACE=OFF \
    -DINSTALL_PYTHON_INTERFACE=OFF \
    -DBUILD_PLUGINS=OFF \
    -DBUILD_UTILITIES=OFF \
    -DBUILD_TESTS=OFF \
    $csound_src

cmake --build . --parallel "$(nproc)"
cmake --install .

# build csound-distrho

build_dir=$dir/build/linux/release

mkdir -p $build_dir
cd $build_dir

cmake -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_VERBOSE_MAKEFILE=1 \
    -DCSOUND_PREFIX=$csound_prefix \
    $dir

export DISTRHO_PATH=$dir

cmake --build . --parallel "$(nproc)"

# bundle libcsound64 alongside built plugins (dereference symlink to SONAME so zip/ZIPReader works cleanly)
csound_lib_dir=$csound_prefix/lib64
[ -d "$csound_lib_dir" ] || csound_lib_dir=$csound_prefix/lib

cp -L $csound_lib_dir/libcsound64.so.7.0 $build_dir/bin/
cp -L $csound_lib_dir/libcsound64.so.7.0 $build_dir/bin/csound-distrho.lv2/
cp -L $csound_lib_dir/libcsound64.so.7.0 $build_dir/bin/csound-distrho.vst3/Contents/x86_64-linux/
