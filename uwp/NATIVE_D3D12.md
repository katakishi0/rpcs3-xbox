# Experimental native D3D12 backend

The backend in `rpcs3/Emu/RSX/D3D12` was imported from the supplied
`rpcs3-d3d12-main/D3D12` directory. The current port uses `rsx::render_backend`,
not the donor's retired `GSRender`/RSX-thread inheritance. The existing RSX core,
Vulkan backend and UWP frontend are retained.

## Integration

- `RPCS3_UWP_D3D12=ON` adds the backend to `rpcs3_emu`, links the Windows SDK
  D3D12/FXC libraries and defines `HAVE_D3D12` for the frontend and factory.
- The option requires `RPCS3_UWP=ON`, Windows and MSVC or clang-cl. It is OFF
  by default. The existing Linux/Zig toolchain cannot compile this WRL/C++/WinRT
  backend; the configuration explicitly rejects that combination.
- Native source files compile with `WINAPI_FAMILY_APP`. UWP builds use direct
  SDK imports instead of the donor's desktop `LoadLibrary` branch.
- A native build creates its own feature-level-11_0 device and DIRECT queue.
  It renders offscreen, waits for completion and reads SDR RGBA8 into tightly
  packed BGRA8 rows for `GSFrameBase::present_frame`. The existing XAML/D3D11
  composition shell owns the window, swapchain and final Present.
- Framebuffer binding, texture/program resolution and draw completion use the
  current context/core hooks. Context switches commit watched guest surfaces.
  Surface faults, read/write barriers, semaphore completion and pause/control
  requests are connected to the backend's synchronization queue.
- Native builds select D3D12 at startup. `LocalState/null_renderer` selects Null;
  when Vulkan was also compiled, `LocalState/vulkan_renderer` selects Dozen.

## Build verification on Windows

From a Visual Studio developer shell, with CMake and Ninja available:

```powershell
cmake -S uwp/d3d12-check -B build-d3d12-check -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-d3d12-check --parallel 4
ctest --test-dir build-d3d12-check --output-on-failure
```

The check builds all 19 native source files and the real renderer factory into
`rpcs3_d3d12_check.lib` against the actual core headers and APP-partition SDK.
Its GPU test links and executes the production device/readback implementation.
A second test verifies the MSVC lazy thunk ABI on the initial and cached paths.
It checks six readbacks at 1x1, 17x3 and 257x5: queue ordering, repeated resource
use, SDK row padding and RGBA-to-BGRA channel order.

The integrated core can also be configured with:

```powershell
cmake -S . -B build-native-core -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DRPCS3_UWP=ON -DRPCS3_UWP_D3D12=ON -DUSE_VULKAN=OFF `
  -DWITH_LLVM=OFF -DUSE_FAUDIO=OFF -DUSE_SDL=OFF -DUSE_LTO=OFF `
  -DUSE_SYSTEM_CURL=OFF -DUSE_SYSTEM_ZLIB=OFF `
  -DUSE_SYSTEM_LIBPNG=OFF -DUSE_SYSTEM_OPENAL=OFF
cmake --build build-native-core --target rpcs3_emu --parallel 4
```

`WITH_LLVM=OFF` makes this a core compilation check using the interpreter paths;
it does not verify the PPU/SPU LLVM recompilers. A gameplay build needs compatible
LLVM and UWP FFmpeg libraries, and a working frontend/package toolchain.
The MSVC application build uses generated MASM lazy-import thunks (with x64
unwind metadata), SDK/OneCore import libraries and the Windows SDK packaging
tools. The original GNU assembly path remains available for Zig builds.

## Full MSVC application with LLVM

Build FFmpeg 8.1 in an MSYS shell inheriting the Visual Studio developer
shell environment, with `clang-cl.exe`, `lld-link.exe`, `llvm-nm.exe` and
`lib.exe` on PATH:

```sh
uwp/toolchain/build-ffmpeg-msvc.sh ffmpeg-src build-ffmpeg ffmpeg-install 4
```

In the developer shell, configure the full application using the bundled LLVM:

```powershell
cmake -S . -B build-uwp-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DRPCS3_UWP=ON -DRPCS3_UWP_D3D12=ON -DUSE_VULKAN=OFF `
  -DWITH_LLVM=ON -DBUILD_LLVM=ON -DLLVM_TARGETS_TO_BUILD=X86 `
  -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF `
  -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_DIA_SDK=OFF `
  -DRPCS3_UWP_FFMPEG_LIB_DIR=C:/path/to/ffmpeg-install/lib `
  -DUSE_FAUDIO=OFF -DUSE_SDL=OFF -DUSE_LTO=OFF `
  -DUSE_SYSTEM_CURL=OFF -DUSE_SYSTEM_ZLIB=OFF `
  -DUSE_SYSTEM_LIBPNG=OFF -DUSE_SYSTEM_OPENAL=OFF
cmake --build build-uwp-msvc --target rpcs3_uwp rpcs3_uwp_importcheck --parallel 8
```

`llvm-objdump.exe` must be on PATH for the import-check generator.
The MSVC FFmpeg libraries use `.lib`; the Zig libraries continue using `.a`.
The build does not install the application or the certificate.

To package completed executables, use `uwp/package/package-msvc.ps1` with
`-BuildDirectory`, `-OutputPath`, `-CertificatePath`, `-UwpCrtPackage` (the SDK's signed x64 `Microsoft.VCLibs.x64.14.00.appx`)
`-WinUiNuget` (the official Microsoft.UI.Xaml 2.8.7 NuGet archive), and
`-Python`. Alternatively, `-CrtDirectory` can point to extracted UWP
`*_app.dll` files; the ordinary OneCore CRT DLLs do not replace the App CRT.
The script stages a new layout, sets the manifest Publisher from the PFX,
copies the UWP App CRT and SDK FXC DLL, audits PE imports, runs MakeAppx and
SignTool, and verifies the CMS signature without trusting/installing the cert.
It refuses to overwrite an existing output package. Password-protected keys
can be supplied using the optional SecureString `-CertificatePassword`.

## Validation boundaries

The GPU test is a standalone Windows process. It does not install a package,
launch the emulator, send telemetry, execute a PS3 game or validate Xbox hardware.
No performance or game-compatibility claim follows from compilation.

Presentation currently performs a synchronous GPU-to-CPU copy per frame and
allocates readback resources per call. A shared GPU presentation path is future
work. The shell consumes SDR BGRA8; HDR output is not supported by this bridge.
The experimental donor's RSX/shader, tiled-surface and partial-clear limitations
still require game testing. Its historical `PORTING.md` and
`PSO-DRED-INTEGRATION.md` describe a different host and are not current test
results for this repository.

## Local full-package verification (2026-12-06)

The Release x64 application and import-check executable linked successfully
with `RPCS3_UWP_D3D12=ON`, `WITH_LLVM=ON`, bundled LLVM 22.1.8 and static FFmpeg
8.1 UWP libraries (clang-cl, `HAVE_UWP=1`, `HAVE_WINRT=1`). Vulkan was disabled.
The final layout passed the static dependency check for 14 x64 PE files.
An additional comparison verified 409 imports against the exports of the
packaged DLLs, including the SDK's UWP CRT 14.0.33519.0.

MakeAppx produced `RPCS3Xbox-D3D12-LLVM-x64-0.1.35.19.msix`; SignTool signed it
using the supplied PFX (`CN=rodri`). CMS signature verification succeeded
without installing/trusting the certificate. The public certificate was
exported alongside the package. No package, certificate or application was
installed or launched during this verification. Xbox/game execution and WACK
were not tested. The existing Microsoft.UI.Xaml.2.8 framework dependency in
the manifest remained required in that initial package.

The subsequent `SelfContained.msix` layout embeds WinUI 2.8.7, its assets,
license, and 136 activatable classes alongside the App CRT and FXC DLLs.
`embed_winui.py` omits the framework detector registrations so WinUI uses
app-local URIs, and merges the original PRI into the RPCS3Xbox main map.
The merge checks all 190 resource names and 13,875 candidates, including
26 embedded resources, against the original. No PackageDependency remains;
Windows.Universal platform APIs still come from the operating system.
This is static packaging validation, without installing or running the app.
## Startup splash hang fix (2026-12-07)

The installed 0.1.35.19 process was sampled noninvasively with CDB. Its main
thread was sleeping inside `report_fatal_error`, called by the static
`s_exception_handler_set` initializer before CRT initialization completed.
The caller's failure branch and string identified
`SetUnhandledExceptionFilter() failed.` The API returns the previous filter;
a null previous filter is normal and must not be treated as registration
failure. `Utilities/Thread.cpp` now registers it without this invalid check.
The checked return from `AddVectoredExceptionHandler` remains unchanged.

Version 0.1.35.20 includes this fix. Linker maps are generated alongside the
MSVC executable to resolve startup failures even in Release builds. Startup
validation stops a separate unpackaged copy at `wWinMain`; it does not
establish packaged XAML, gameplay or Xbox behavior. No package or certificate
is installed by this validation.

The next startup check exposed an additional initialization-order bug:
`vm::g_base_addr` called `utils::VirtualAlloc2` before its imported-function
pointer was initialized. The UWP memory API aliases in `vm_native.cpp` now
use direct wrappers, avoiding cross-translation-unit initialization order.
The complete corrected executable reached the `wWinMain` breakpoint
(`STARTUP_REACHED_WWINMAIN_PASS`, `build-native-d3d12/startup-fixed2.log`).
The final artifact has the suffix `SelfContained-StartupFix.msix`.
## Renderer selection

Settings > Renderer selects Default (Vulkan / Dozen) or D3D12 native when
both backends are compiled. The Renderer entry is saved in config.yml and
is preserved on application startup. The selection takes effect at the next
game boot; the running backend is not replaced. Single-backend builds only
list the backend they provide. LocalState/null_renderer and vulkan_renderer
remain explicit diagnostic overrides.

For an MSVC dual-backend build configure `USE_VULKAN=ON` and
`RPCS3_UWP_D3D12=ON`, and set `RPCS3_UWP_VULKAN_INCLUDE_DIR` to Vulkan-Headers
include. The Vulkan shim generator supports MASM thunks on MSVC. Package the
UWP `vulkan_dzn.dll`, `dxcompiler.dll`, `dxil.dll` and their redistribution
licenses using `package-msvc.ps1 -VulkanRuntimeDirectory` alongside the native
backend dependencies. This directory must contain `Mesa-LICENSE.rst`,
`Mesa-MIT-LICENSE.txt` and `DXC-LICENSE.txt` as well as those three DLLs.

The local 0.1.35.21 MSVC Release build linked both D3D12GSRender and VKGSRender
with LLVM enabled. A separate unpackaged copy again reached wWinMain under
CDB (`startup-dual.log`). The Dozen DLL and global version entry point loaded
in an unpackaged smoke check; creating an instance in that context returned
VK_ERROR_INITIALIZATION_FAILED. Packaged Vulkan device creation, switching
through the UI, games and Xbox hardware have not been validated. The runtime
DLLs used for the package were copied from the local Shadps4-UWP UWP runtime
(Release) and are included directly, with their licenses and the App CRT.
