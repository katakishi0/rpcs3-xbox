#!/bin/sh
# Build static FFmpeg 8.1 UWP libraries from an MSYS shell inheriting vcvars64.
# Requires clang-cl, llvm-nm, lld-link and the MSVC lib.exe in PATH.
# Usage: build-ffmpeg-msvc.sh <ffmpeg-src> <build-dir> <install-prefix> [jobs]
set -e
src=$(realpath "$1")
build=$(realpath -m "$2")
prefix=$(realpath -m "$3")
jobs=${4:-4}
mkdir -p "$build"
cd "$build"

"$src/configure" \
    --prefix="$prefix" \
    --toolchain=msvc --target-os=win32 --arch=x86_64 \
    --cc=clang-cl.exe --cxx=clang-cl.exe --ar=lib.exe --nm=llvm-nm.exe --ld=lld-link.exe \
    --pkg-config=false --disable-x86asm \
    --extra-cflags="-MD -DWINAPI_FAMILY=WINAPI_FAMILY_APP -D_WIN32_WINNT=0x0A00" \
	--enable-static --disable-shared --enable-pic --disable-doc --disable-programs \
	--enable-runtime-cpudetect --disable-autodetect --enable-w32threads \
	--disable-avdevice --disable-avfilter --disable-debug \
	--disable-everything --disable-network \
	--enable-decoder=aac --enable-decoder=aac_latm --enable-decoder=atrac3 --enable-decoder=atrac3p --enable-decoder=atrac9 --enable-decoder=mp3 --enable-decoder=pcm_s16le --enable-decoder=pcm_s8 \
	--enable-decoder=h264 --enable-decoder=mpeg4 --enable-decoder=mpeg2video --enable-decoder=mjpeg --enable-decoder=mjpegb \
	--enable-encoder=pcm_s16le --enable-encoder=mp3 --enable-encoder=ac3 --enable-encoder=aac \
	--enable-encoder=ffv1 --enable-encoder=mpeg4 --enable-encoder=mjpeg --enable-encoder=h264 \
	--enable-muxer=avi --enable-muxer=h264 --enable-muxer=mjpeg --enable-muxer=mp4 \
	--enable-demuxer=h264 --enable-demuxer=m4v --enable-demuxer=mp3 --enable-demuxer=mpegvideo --enable-demuxer=mpegps --enable-demuxer=mjpeg --enable-demuxer=mov \
	--enable-demuxer=avi --enable-demuxer=aac --enable-demuxer=pmp --enable-demuxer=oma --enable-demuxer=pcm_s16le --enable-demuxer=pcm_s8 --enable-demuxer=wav \
		--enable-parser=h264 --enable-parser=mpeg4video --enable-parser=mpegaudio --enable-parser=mpegvideo --enable-parser=mjpeg --enable-parser=aac --enable-parser=aac_latm \
		--enable-protocol=file \
		--enable-bsf=mjpeg2jpeg

# Git Bash's native make cannot parse the backslash-normalizing awk command
# emitted by FFmpeg's MSVC dependency generator. Dependency files are not
# required for this one-shot CI build, so keep compilation enabled and make
# only the dependency-generation hooks no-ops.
cat >> ffbuild/config.mak <<'EOF'
CCDEP=:
CXXDEP=:
HOSTCCDEP=:
EOF

make -j"$jobs"
make install
