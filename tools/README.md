# Build tools

The Windows build is driven by a bash script, so its few required programs are included in the repository rather than listed as separate installation requirements.

| File | Purpose | Version | Licence | Source |
|---|---|---|---|---|
| `busybox64.exe` | shell and Unix utilities used by the build scripts | BusyBox 1.34.0, busybox-w32 FRP-4264-gc79f13025 | [GPL 2](licences/busybox.txt) | <https://frippery.org/busybox/>, <https://github.com/rmyorston/busybox-w32> at commit `c79f13025` |
| `ccache.exe` | cache for compiler output | 4.4.1 | [GPL 3 or later](licences/ccache.txt) | <https://github.com/ccache/ccache/releases/tag/v4.4.1> |
| `ninja.exe` | build executor | 1.10.2 | [Apache 2.0](licences/ninja.txt) | <https://github.com/ninja-build/ninja/releases/tag/v1.10.2> |
| `innosetup/` | only the runtime files required by the Inno Setup compiler | 6.7.3 | [Inno Setup licence](innosetup/license.txt) | <https://jrsoftware.org/isinfo.php>, <https://github.com/jrsoftware/issrc> |

The `toolchain-clang-*.cmake` files configure CMake to use the clang supplied with Visual Studio, with a separate file for each target architecture.

`ld-classic/` contains Apple's older linker from the Command Line Tools 16.4, under Apple's Xcode licence. A legacy macOS build uses it to link i386, which the linker supplied with Xcode 27 no longer supports.
