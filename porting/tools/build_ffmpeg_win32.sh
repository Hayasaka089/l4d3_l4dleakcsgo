#!/usr/bin/env bash
set -e
cd "$(dirname "$0")/../.."
root="$PWD"
mkdir -p thirdparty/ffmpeg/build-Win32
cd thirdparty/ffmpeg/build-Win32
if [ "${TERROR_FFMPEG_SKIP_CONFIGURE:-0}" != 1 ] || [ ! -f ffbuild/config.mak ]; then
/c/Temp/terror-build-tools/ffmpeg-12bd74dcd508af124553116baa9aa2e8dc86bd29/configure --toolchain=msvc --cc="bash ../../../porting/tools/ffmpeg_cl.sh" --host-cc="bash ../../../porting/tools/ffmpeg_cl.sh" --arch=x86 --target-os=win32 --disable-x86asm --disable-programs --disable-doc --disable-debug --enable-shared --disable-static --disable-avdevice --disable-avfilter --disable-network --prefix="$root/thirdparty/ffmpeg/Win32"
fi
make -j4
make install
# FFmpeg's MSVC shared build installs import libraries beside its DLLs.
# The Terror projects deliberately keep link inputs in Win32/lib.
mkdir -p "$root/thirdparty/ffmpeg/Win32/lib"
for lib in avcodec avformat avutil swresample swscale; do
    cp "$root/thirdparty/ffmpeg/Win32/bin/$lib.lib" "$root/thirdparty/ffmpeg/Win32/lib/$lib.lib"
done
