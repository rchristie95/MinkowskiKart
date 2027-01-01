#!/usr/bin/env bash
set -eo pipefail

source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
build_dir="$source_dir/cmake_build"
version=${PROJECT_VERSION:-git}
: "${DEVKITPRO:?Set DEVKITPRO to the devkitPro installation directory}"

if command -v dkp-pacman >/dev/null; then
    pacman=dkp-pacman
else
    pacman=pacman
fi
sudo "$pacman" -S --needed --noconfirm switch-dev switch-cmake \
    switch-curl switch-mbedtls switch-freetype switch-harfbuzz \
    switch-libogg switch-libvorbis switch-libjpeg-turbo switch-libpng \
    switch-zlib switch-bzip2 switch-sdl2 switch-openal-soft \
    switch-mesa switch-libdrm_nouveau

export PATH="$DEVKITPRO/tools/bin:$PATH"
cmake -S "$source_dir" -B "$build_dir" \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_STANDARD=11 -DUSE_SWITCH=ON -DNO_SHADERC=ON \
    -DCHECK_ASSETS=OFF -DSTK_RELEASE_VERSION="$version" -DCMAKE_INSTALL_PREFIX=/
cmake --build "$build_dir" --parallel "${BUILD_JOBS:-4}"

package_dir=$(mktemp -d)
trap 'rm -rf -- "$package_dir"' EXIT
DESTDIR="$package_dir/install" cmake --install "$build_dir"
mkdir -p "$package_dir/sdcard/switch"
mv "$package_dir/install/share/supertuxkart/data" "$package_dir/sdcard/stk-data"
data_dir="$package_dir/sdcard/stk-data"
if [[ $version != git ]]; then
    cp "$data_dir/supertuxkart.git" "$data_dir/supertuxkart.$version"
fi
mkdir -p "$data_dir/replay"
cp "$source_dir/COPYING" "$source_dir/ATTRIBUTION.md" "$data_dir/"

cp -a "$source_dir/../stk-assets/." "$data_dir/"
cp -a "$source_dir/stk-assets/." "$data_dir/"
test -f "$data_dir/tracks/mobius_track/track.xml"
test -f "$data_dir/karts/minkowski/kart.xml"
test -f "$data_dir/tracks/spontaneous_breakdown/track.xml"

"$source_dir/switch/package.sh" "$package_dir/install/bin/MinkowskiKart.elf" "$package_dir/sdcard/switch/stk.nro" "$version"
test -s "$package_dir/sdcard/switch/stk.nro"
archive="$build_dir/bin/MinkowskiKart-$version-switch.zip"
(
    cd "$package_dir/sdcard"
    zip -q -r "$package_dir/switch.zip" .
)
mv -f "$package_dir/switch.zip" "$archive"
unzip -tq "$archive"
