#!/bin/sh
# builds dist/EnginedLife-<version>-x86_64.AppImage. usage: packaging/appimage.sh 1.0.0
# APPIMAGETOOL may point to appimagetool if it is not in the repository folder
set -e
cd "$(dirname "$0")/.."
version=${1:?give the version, such as 1.0.0}
tool=${APPIMAGETOOL:-$PWD/appimagetool-x86_64.AppImage}
build=build/dist
dir=$build/AppDir

cmake -S . -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLE_NATIVE=OFF -DLE_TESTS=OFF \
    -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
cmake --build $build --target le_app

rm -rf $dir
licences=$dir/usr/share/licenses/enginedlife
mkdir -p $dir/usr/bin $licences
cp $build/src/app/le_app $dir/usr/bin/
strip $dir/usr/bin/le_app
cp packaging/enginedlife.desktop packaging/enginedlife.png packaging/enginedlife.svg $dir/
ln -s usr/bin/le_app $dir/AppRun

cp LICENSE packaging/LICENSE.LifeEngine $licences/
cp $build/_deps/raylib-src/LICENSE $licences/LICENSE.raylib
cp $build/_deps/imgui-src/LICENSE.txt $licences/LICENSE.imgui
cp $build/_deps/rlimgui-src/LICENSE $licences/LICENSE.rlImGui
if [ -f /usr/share/doc/nlohmann-json3-dev/copyright ]; then
    cp /usr/share/doc/nlohmann-json3-dev/copyright $licences/LICENSE.json
else
    cp $build/_deps/nlohmann_json-src/LICENSE.MIT $licences/LICENSE.json
fi

mkdir -p dist
# --appimage-extract-and-run lets the tool run where FUSE is missing, as in containers
ARCH=x86_64 "$tool" --appimage-extract-and-run $dir dist/EnginedLife-$version-x86_64.AppImage
echo "done: dist/EnginedLife-$version-x86_64.AppImage"
