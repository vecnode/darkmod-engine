# Cross-platform status and path

Goal: develop on Windows and keep the game runnable on Windows, Linux, and
macOS from one engine codebase and one CMake project. The practical target is
**one shared engine core, a small platform layer per OS, and a common build
interface**, not byte-identical code or identical dependency setup.

## Difficulty

| Target | Current reality | Relative difficulty | Main work |
|---|---|---|---|
| Windows x64, MSVC | Primary; configured, built, and launch-smoke-tested in this working copy | Done | Keep the primary path healthy |
| Linux x64, GCC/Clang | Upstream has a Linux path in the same CMake project. This fork has not yet rebuilt after its recent identity and path changes. | Low to moderate | Install the Linux toolchain and dev packages, use the matching `linux_64` + `tdm_deploy` third-party tree, fix any stale path/case references, run on a Linux desktop |
| macOS, AppleClang | A target only. The legacy pre-CMake Xcode tree was removed as obsolete. The current CMake `UNIX` branch is Linux-shaped. | High | New platform layer plus real Mac hardware/CI-independent testing; packaging and signing come later |

Linux is the next target after Windows because it shares the upstream CMake
project and most POSIX code. Expect packaging and dependency work, plus small
compile fixes, rather than a new engine port.

macOS is different in kind. It is a porting project, not a flag. Do not
describe it as supported or merge a macOS badge into a build claim until a
real Mac build, launch, input, audio, rendering, and packaging smoke test
pass. Until then the macOS badge is a declared target.

## What macOS will need

1. **Platform detection:** a CMake `APPLE` branch distinct from Linux. The
   current UNIX branch adds Linux/X11 libraries (`X11`, `Xext`, `Xxf86vm`) and
   assumes Linux-style files and linker flags.
2. **Window and OpenGL context:** GLFW is already a dependency and the
   Linux GLFW path has a Cocoa hint, but it lives in `sys/linux/glimp.cpp` and
   the surrounding `sys/linux/local.h` uses X11/XF86 headers. Separate the
   portable GLFW window/context code from X11-only input/display code or add a
   dedicated macOS backend. Link Cocoa/IOKit/OpenGL frameworks as needed.
3. **POSIX layer:** dynamic loading (`.dylib`), application paths, thread
   naming, timers, crash handling, and `mach`/POSIX APIs need a macOS audit.
   `sys/posix/` is a useful base but has Linux assumptions.
4. **Renderer:** macOS caps its compatibility OpenGL at 4.1 and marks it
   deprecated. The existing OpenGL 3.x renderer is the shortest route for a
   first boot; a Metal backend would be a separate, much larger project.
5. **Dependencies:** supply third-party artefacts built for macOS/arm64 and
   x86_64 (matching the compiler and architectures), or build them from the
   `thirdparty/` recipes. The checked-in/local prebuilt trees are per-OS.
6. **Packaging:** app bundle layout, dylib install names/rpaths, code signing,
   and notarization for distribution. None of this is needed for a first
   development launch, but all of it is needed for a release.

## Shared build contract

Keep the same commands and target names where possible:

```text
Windows: cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
         cmake --build build/windows --config Release --parallel
Linux:   cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release -DWITH_TOOLS=OFF
         cmake --build build/linux --parallel
macOS:   planned preset once the backend exists; do not advertise a working command yet
```

The target name is `darkmod`; runtime output is `darkmod.x64` (`.exe` on
Windows) and the runtime content stays in the ignored `runtime/` directory.
OpenGL shaders in `glprogs/` are copied to `runtime/glprogs/` on every
platform.

## Recommended order

1. Build and launch on a clean Linux x64 development machine; record compiler,
   packages, renderer, and a working smoke test. Keep Linux paths
   case-sensitive and do not rely on Windows case-insensitivity.
2. Make the platform boundary explicit: shared core, Windows layer, Linux
   layer, and then a macOS layer. Do not sprinkle new `#ifdef __APPLE__`
   branches through gameplay code.
3. Prove one macOS dependency build and one window/OpenGL/input/audio smoke
   path at a time on real hardware.
4. Only then promote macOS in the README and keep a platform test record.

No CI is configured for any of this. Builds and tests run only locally or when
the owner explicitly asks; platform status is a hand-written state, not a
hosted badge claim.
