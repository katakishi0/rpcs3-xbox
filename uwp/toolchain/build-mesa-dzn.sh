#!/bin/sh
# Cross-build Mesa's Dozen Vulkan driver (vulkan_dzn.dll) for the UWP port.
# Usage: build-mesa-dzn.sh <mesa source (tested: 26.2.5)> <build dir>
# Run after the RPCS3 CMake configure step, which creates uwp-implibs (see meson-cross-uwp.ini).
set -e
tc=$(dirname "$(realpath "$0")")
build_dir=$(cygpath -u "$2" 2>/dev/null || printf '%s' "$2")
mkdir -p "$build_dir"
# Port patch (also adds dzn_trace.c to meson.build): expose VK_EXT_shader_uniform_buffer_unsized_array (RPCS3 shader interpreter needs it).
git -C "$1" apply --check "$tc/mesa-dzn-uwp.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-uwp.patch"
# Sampled depth images (D16/D32 + SAMPLED) as typeless resources when D3D12 has no castable-format list (Xbox).
git -C "$1" apply --check "$tc/mesa-dzn-depth-typeless.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-depth-typeless.patch"
# Reuse command buffers' internal D3D12 buffers through a device pool (DZN_NO_BUFPOOL turns it off).
git -C "$1" apply --check "$tc/mesa-dzn-bufpool.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-bufpool.patch"
# Keep D3D12 PSOs across runs in an ID3D12PipelineLibrary file named by DZN_PSO_LIBRARY (RPCS3 sets it per game).
git -C "$1" apply --check "$tc/mesa-dzn-psolib.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-psolib.patch"
# Skip empty image-to-image copies (zero-sized boxes break the D3D12 command list on the Xbox).
git -C "$1" apply --check "$tc/mesa-dzn-empty-copy.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-empty-copy.patch"
# Clip image-to-image copies to the images (RPCS3 overshoots after a resolution scale change; D3D12 on the Xbox then fails Close()).
git -C "$1" apply --check "$tc/mesa-dzn-copy-clamp.patch" 2>/dev/null && git -C "$1" apply "$tc/mesa-dzn-copy-clamp.patch"
# Xbox One Fat rejects Dozen's optional triangle-fan ExecuteIndirect signature.  Keep
# device creation alive and expand triangle fans in RPCS3's UWP Vulkan backend.
git -C "$1" apply --unidiff-zero --recount --check "$tc/mesa-dzn-xbox-one.patch" 2>/dev/null && git -C "$1" apply --unidiff-zero --recount "$tc/mesa-dzn-xbox-one.patch"
# D3D12 command-list call tracer (logs the last calls when a command list fails to close).
cp "$tc/mesa-dzn_trace.c" "$1/src/microsoft/vulkan/dzn_trace.c"
cp "$tc/mesa-dzn_trace_macros.h" "$1/src/microsoft/vulkan/dzn_trace_macros.h"
cross_file="$build_dir/meson-cross-uwp.generated.ini"
bash_path=$(cygpath -m "$(command -v bash)")
sed -e "s|@TOOLCHAIN_DIR@|$tc|g" \
    -e "s|@BASH_PATH@|$bash_path|g" \
    -e "s|@IMPLIB_DIR@|${UWP_IMPLIB_DIR:-$PWD/build/uwp-implibs}|g" \
    "$tc/meson-cross-uwp.ini" > "$cross_file"
meson_args=""
if [ -f "$build_dir/meson-private/coredata.dat" ]; then
	meson_args="--wipe"
fi
meson setup $meson_args "$build_dir" "$1" --cross-file "$cross_file" --buildtype=release \
	-Dvulkan-drivers=microsoft-experimental -Dgallium-drivers= -Dopengl=false -Dgles1=disabled -Dgles2=disabled \
	-Degl=disabled -Dglx=disabled -Dplatforms=windows -Dllvm=disabled -Dzlib=disabled -Dzstd=disabled \
	-Dexpat=disabled -Dbuild-tests=false -Dmicrosoft-clc=disabled -Dspirv-to-dxil=false -Dvideo-codecs=
ninja -C "$build_dir"
