#!/bin/bash
set -e

echo TAG_VERSION=$TAG_VERSION
echo BUILD_SHA=$BUILD_SHA

dir=$(realpath .)

# build csound

csound_src=$dir/modules/csound
csound_build=$dir/build/csound/windows/release/_build
csound_prefix=$dir/build/csound/windows/release

[ -x "$csound_src/vcpkg/vcpkg" ] || "$csound_src/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
[ -x "$dir/modules/vcpkg/vcpkg" ] || "$dir/modules/vcpkg/bootstrap-vcpkg.sh" -disableMetrics

mkdir -p $csound_build
cd $csound_build

cmake -DCMAKE_TOOLCHAIN_FILE=$csound_src/vcpkg/scripts/buildsystems/vcpkg.cmake \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=$csound_src/vcpkg/scripts/toolchains/mingw.cmake \
    -DCMAKE_MAKE_PROGRAM=gmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_VERBOSE_MAKEFILE=1 \
    -DCMAKE_INSTALL_PREFIX:PATH=$csound_prefix \
    -DVCPKG_CMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_SYSTEM_NAME=MinGW \
    -DVCPKG_TARGET_ARCHITECTURE=x64 \
    -DVCPKG_TARGET_TRIPLET=x64-mingw-static \
    -DVCPKG_DEFAULT_TRIPLET=x64-mingw-static \
    -DCMAKE_CXX_COMPILER=/usr/bin/x86_64-w64-mingw32-g++ \
    -DCMAKE_C_COMPILER=/usr/bin/x86_64-w64-mingw32-gcc \
    -DUSE_VCPKG=1 \
    -DUSE_JACK=0 \
    -DBUILD_JAVA_INTERFACE=OFF \
    -DINSTALL_PYTHON_INTERFACE=OFF \
    -DBUILD_PLUGINS=OFF \
    -DBUILD_UTILITIES=OFF \
    -DBUILD_TESTS=OFF \
    -DCMAKE_SHARED_LINKER_FLAGS="-static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic" \
    -DCMAKE_SYSROOT=/usr/x86_64-w64-mingw32 \
    $csound_src

cmake --build . --parallel "$(nproc)"
cmake --install .

cp $csound_build/csound7_64.dll $csound_prefix/lib/
gendef - $csound_prefix/lib/csound7_64.dll > $csound_prefix/lib/csound7_64.def
x86_64-w64-mingw32-dlltool -d $csound_prefix/lib/csound7_64.def -D csound7_64.dll -y $csound_prefix/lib/libcsound7_64.a

# build csound-distrho

build_dir=$dir/build/windows/release

mkdir -p $build_dir/bin
cd $build_dir

cmake -DCMAKE_TOOLCHAIN_FILE=$dir/modules/vcpkg/scripts/buildsystems/vcpkg.cmake \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=$dir/modules/vcpkg/scripts/toolchains/mingw.cmake \
    -DCMAKE_MAKE_PROGRAM=gmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_VERBOSE_MAKEFILE=1 \
    -DVCPKG_CMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_SYSTEM_NAME=MinGW \
    -DVCPKG_TARGET_ARCHITECTURE=x64 \
    -DVCPKG_TARGET_TRIPLET=x64-mingw-static \
    -DVCPKG_DEFAULT_TRIPLET=x64-mingw-static \
    -DCMAKE_CXX_COMPILER=/usr/bin/x86_64-w64-mingw32-g++ \
    -DCMAKE_C_COMPILER=/usr/bin/x86_64-w64-mingw32-gcc \
    -DCMAKE_SYSROOT=/usr/x86_64-w64-mingw32 \
    -DCSOUND_PREFIX=$csound_prefix \
    $dir

export DISTRHO_PATH=$dir

cmake --build . --parallel "$(nproc)"

# bundle runtime dlls alongside built plugins
cp $csound_prefix/lib/csound7_64.dll $build_dir/bin/
cp /usr/lib/gcc/x86_64-w64-mingw32/*-posix/libstdc++-6.dll $build_dir/bin/
cp /usr/lib/gcc/x86_64-w64-mingw32/*-posix/libgcc_s_seh-1.dll $build_dir/bin/
cp /usr/x86_64-w64-mingw32/lib/libwinpthread-1.dll $build_dir/bin/

cp $build_dir/bin/csound7_64.dll $build_dir/bin/lib*.dll $build_dir/bin/csound-distrho.lv2/
cp $build_dir/bin/csound7_64.dll $build_dir/bin/lib*.dll $build_dir/bin/csound-distrho.vst3/Contents/x86_64-win/
