# FFmpeg for the 64-bit Windows game

These shared libraries come from the unmodified FFmpeg source at commit
[12bd74dcd508af124553116baa9aa2e8dc86bd29](https://github.com/FFmpeg/FFmpeg/tree/12bd74dcd508af124553116baa9aa2e8dc86bd29).
They use the LGPL 2.1 or later. The license texts are in this directory and
the corresponding source is available at
[FFmpeg source archive](https://github.com/FFmpeg/FFmpeg/archive/12bd74dcd508af124553116baa9aa2e8dc86bd29.tar.gz).

They were built using MSVC v143 for x86-64 and MSYS2 Make, with the following
configure options alongside the MSVC command wrapper used by this repository.

    --toolchain=msvc --arch=x86_64 --target-os=win32 --disable-x86asm
    --disable-programs --disable-doc --disable-debug --enable-shared
    --disable-static --disable-avdevice --disable-avfilter --disable-network

The engine and client use the matching major-version DLL names from their
import libraries. The Win32 build deploys its own DLLs from build-Win32.
