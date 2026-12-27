#!/bin/sh
# Linux : g++-mingw-w64-x86-64, nsis, et llvm-mingw (pour ARM64) dans le PATH.
# Placer libmpv-2.dll de chaque architecture dans build/x64 et build/arm64.
set -e
cd "$(dirname "$0")"
mkdir -p dist
for ARCH in x64 arm64; do
  if [ $ARCH = x64 ]; then T=x86_64-w64-mingw32; CXX=$T-g++; else T=aarch64-w64-mingw32; CXX=$T-clang++; fi
  test -f build/$ARCH/libmpv-2.dll || { echo "Il manque build/$ARCH/libmpv-2.dll"; exit 1; }
  (cd res && $T-windres app.rc -O coff -o ../build/$ARCH/app.res)
  $CXX -Os -s -static -municode -mwindows -D_WIN32_WINNT=0x0A00 src/AZzureVideo.cpp build/$ARCH/app.res \
    -o build/$ARCH/AZzureVideo.exe -lgdiplus -ldwmapi -luxtheme -lcomdlg32 -lshell32 -lgdi32 -ladvapi32
  makensis -V2 -INPUTCHARSET UTF8 -DARCH=$ARCH installer/AZzureVideo.nsi
done
