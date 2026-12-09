# Building nhl27-pc-rc3-plus

Back to [README](../README.md) · [Project status](../PROJECT_STATUS.md)

## Requirements

- Windows 10/11 x64, a CPU with AVX2 (the build targets it).
- Visual Studio 2022 Build Tools or newer (MSVC libraries, Windows SDK, CMake, Ninja).
- **clang-cl 19.1.5** with lld-link. The PGO profile `tools/pgo/nhl27-clang19.profdata` matches exactly this
  version; another clang ignores the profile with a warning and the result is slower.
- Vulkan SDK 1.4.x (1.4.363.0 was used).
- Optional, for DLSS and frame generation: NVIDIA DLSS SDK 310.9.16 and NVIDIA Streamline SDK 2.14.16, downloaded
  from NVIDIA. They are not part of this repository.
- Submodules: `git submodule update --init --recursive`.

## Recipe (same as Matus Riedl's RC3 release)

Run in a "x64 Native Tools" prompt with clang 19.1.5 first on `PATH`:

```
cmake -S . -B _Build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON ^
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_LINKER=lld-link -DKYTY_BUILD_LAUNCHER=OFF ^
  -DKYTY_ARCH_AVX2=ON -DKYTY_PGO=use -DKYTY_PGO_PROFILE=tools/pgo/nhl27-clang19.profdata -DKYTY_PGO_PROFILE_COMPILER=19.1.5 ^
  -DKYTY_ENABLE_DLSS=ON -DDLSS_SDK_DIR=<DLSS SDK> -DKYTY_ENABLE_DLSSG=ON -DSTREAMLINE_SDK_DIR=<Streamline SDK>
cmake --build _Build/release --target kyty_emulator
```

Without the NVIDIA SDKs leave out the four DLSS / DLSSG options. The PGO profile and its recording are described in
`tools/pgo/README.md`.

## Release builds without local paths

The public v0.1.0 binary was built from a short path mapped to a drive letter (`subst X: <work folder>`) with two
extra options, so that no folder names of the build machine end up in the exe or PDB:

```
"-DCMAKE_C_FLAGS_INIT=/clang:-ffile-prefix-map=X:/= /clang:-ffile-prefix-map=X:\="
"-DCMAKE_CXX_FLAGS_INIT=/clang:-ffile-prefix-map=X:/= /clang:-ffile-prefix-map=X:\="
"-DCMAKE_EXE_LINKER_FLAGS_INIT=/PDBALTPATH:%_PDB%"
```

After the build, search the exe for drive letters and user names before publishing. Remaining paths of
third-party packages (built elsewhere) are expected.

## Release package

The v0.1.0 zip contains: `kyty_emulator.exe`, `libwinpthread-1.dll`, `cfgGlobal.json` (= `tools/nhl27/cfgGlobal.json`),
`patches/nhl27-no-login-message.json`, `Play-NHL27.cmd`, `play-nhl27.ps1`, `assets/`, `licenses/`, `LICENSE`,
`README.md`. No NVIDIA DLLs, no PDB, no game data.
