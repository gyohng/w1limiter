# W1 Limiter

![W1 Limiter](design/screenshot.png)

George Yohng's W1 Limiter provides look-ahead peak limiting through four controls: threshold, ceiling,
release and adaptive release. It supports mono and stereo, introduces 64 samples of latency and can
process in single or double precision. Home page: <https://www.yohng.com/software/w1limit.html>

The repository contains the plugin, its macOS and Windows build and packaging scripts, the patched
version of JUCE used to build it, and the limiter in a [single header](#embedding-the-limiter) for use
in other code.

| | Formats | Architectures |
|---|---|---|
| macOS | AudioUnit, AUv3, VST3, VST2, AAX | arm64, x86_64 and, in a legacy build, i386 |
| Windows | VST3, VST2, AAX | x64, ARM64 and, in a legacy build, 32-bit x86 |

Presets and sessions saved by W1 Limiter 3.0 load unchanged, as do those using either of the two older
state formats. The plugin and parameter IDs remain the same, as does the state code.

## Building

A single script controls the build on each platform. It produces every format, signs anything for
which credentials are available and creates an installer.

### macOS

Install Xcode or the Command Line Tools, then run `brew install git ninja cmake ccache`. After that:

```sh
Plugin/build_all_macos.sh
```

Built plugins are placed in `Plugin/build/output`, with the installer at
`Plugin/build/w1limiter-<version>-mac.pkg`. The first run clones
[MacOSX-SDKs](https://github.com/phracker/MacOSX-SDKs) into `~/MacOSX-SDKs`. This is necessary
because the build specifically uses the macOS 11.3 and 10.13 SDKs instead of those supplied by the
installed Xcode.

Expect the linker to warn that some object files target a newer macOS version than the link target.
This is deliberate.

### Windows

Install Visual Studio 2022 or newer, including the *C++ Clang tools for Windows* and *MSVC ARM64
build tools* components. The remaining requirements (a shell, ninja, ccache and the Inno Setup
compiler) are supplied in [`tools/`](tools/README.md). Then run:

```bat
Plugin\build_all_win.bat
```

Built plugins go in `Plugin\build\output`, and the installer is written to
`Plugin\build\w1limiter-<version>-win.exe`. As on macOS, the build uses CMake and clang, driven by a
bash script through the included busybox.

### Legacy builds

The `BUILD_LEGACY` setting controls how far back the resulting binaries can run. It defaults to on.

| | `BUILD_LEGACY=1` (default) | `BUILD_LEGACY=0` |
|---|---|---|
| macOS | an additional build with the 10.13 SDK provides i386 and support back to macOS 10.9; its bundles also receive the main build's arm64 slice | a single build with the 11.3 SDK, containing x86_64 and arm64 |
| Windows | x64, ARM64, 32-bit x86 | x64, ARM64 |

```sh
BUILD_LEGACY=0 Plugin/build_all_macos.sh
```

```bat
set BUILD_LEGACY=0
Plugin\build_all_win.bat
```

Each installer packages whatever was built, so including legacy targets also produces a legacy
installer.

Xcode 27 cannot link i386. For that architecture alone, the build therefore falls back to Apple's
older linker, stored in `tools/ld-classic` from Command Line Tools 16.4. If neither linker supports
i386, the legacy build can still complete without that architecture.

AUv3 requires the macOS 11 SDK and is always produced by the main build.

ARM64EC builds are not produced because JUCE will not compile for that target with clang. An ARM64EC
host can use the x64 plugin.

### AAX

AAX uses the SDK included with JUCE and is built for x86_64 and arm64 on macOS, and x64 on Windows.
Before Pro Tools will load it, it must be signed using PACE's tools, which requires an agreement with
Avid. An unsigned plugin remains in the build output as `*.unsigned.aaxplugin` for developer builds of
Pro Tools, but is excluded from the installer.

### Working in an IDE

CLion can open `Plugin/CMakeLists.txt` directly. To generate Xcode or Visual Studio projects, use
`Plugin/make_xcode_project.sh` or `Plugin\make_msvs_project.bat` respectively. On macOS, run
`build_all_macos.sh` first so that the required SDKs are available.

## Signing and notarisation

Git ignores three credential files in `Plugin/`. Each contains a few shell assignments. If a file is
absent, its associated step is skipped.

| File | Contents | Without it |
|---|---|---|
| `.appleaccount` | `APPLE_ACCOUNT=` Apple ID<br>`APPLE_PASSWORD=` app-specific password<br>`APPLE_TEAM=` team ID | ad-hoc signing only, an unsigned package and no notarisation |
| `.windowsaccount` | `WINDOWS_SIGNID=` SHA-1 thumbprint of the code-signing certificate | binaries and installer remain unsigned |
| `.paceaccount` | `PACE_ACCOUNT=`<br>`PACE_PASSWORD=` | no Pro Tools signing of AAX |

On macOS, the team's *Developer ID Application* certificate signs the plugins, while its *Developer ID
Installer* certificate signs the package; both certificates are found in the keychain. The package is
then notarised and stapled. Windows signing uses the certificate identified by the thumbprint in the
certificate store, applying it to the plugins, installer and uninstaller.

When you use a certificate on a hardware token, it wants the token's password for every file you
sign. To sign without anyone at the keyboard, put `WINDOWS_CSP=` (set to the token's provider) and
`WINDOWS_KEY='[{{password}}]=container'` in `.windowsaccount`; running
`certutil -user -store -v My <thumbprint>` shows you the provider and the key container. These
settings are not used for PACE signing of AAX.

PACE signing also requires a certificate for the platform, so `.paceaccount` must be used alongside
`.appleaccount` or `.windowsaccount`. The wrap configuration GUID near the start of
`Plugin/build_all_macos.sh` and `Plugin/windows-sign_aax.sh` is specific to this product; substitute
your own.

## Installers

Apple's `pkgbuild` and `productbuild` create the macOS installer. There is one component per format,
and each removes the earlier copy before installing its replacement. AudioUnit, VST3 and AAX are
enabled by default; VST2 and AUv3 start disabled. AUv3 is installed as an app in `/Applications` and supersedes the
AudioUnit, which can break hosts that support only AUv2.

On Windows, the installer uses the [Inno Setup](https://jrsoftware.org/isinfo.php) script
`Plugin/installer-win/w1limiter.iss`. It puts the VST3 bundle and AAX in their standard locations and
lets the user choose a folder for VST2. When 32-bit files have been built, they are installed in the
corresponding 32-bit locations.

Each installer displays the MIT licence, then the notices for the fonts and icon.

## Versions

Versions have the form `3.1.N`, with N counting commits since `BUILDNUMBER_OFFSET` in
`Plugin/buildoffset.cmake`. An AudioUnit version field cannot exceed 255; when N reaches that limit,
increase both the offset and the middle version component.

## The patched JUCE

JUCE 9 is kept in `JUCE/` as a git subtree, with local patches. Unmodified JUCE supports
macOS 10.11 and later on x86_64 and arm64, and requires Xcode for AUv3. The patches enable the
following:

- **Old systems.** Builds against the macOS 10.13 SDK and for i386 work again, with deployment back to
  macOS 10.9. This includes polyfills for the audio workgroup and MIDI 2.0 APIs, constants absent from
  older SDKs, an OS version check that works on those systems, and Carbon-era fallbacks for the 32-bit
  build.
- **No Xcode needed.** CMake and ninja can build AUv3 and its app extension.
- **Fast rebuilds.** Two variables hold the plugin version instead of compiler flags, and
  `__DATE__`/`__TIME__` are fixed strings. Consequently, changing the build number does not invalidate
  the ccache. The JUCE helper tool also builds through ccache, and binary resources are dependency
  tracked.
- **Cross-compiling on Windows.** The toolchain file in `tools/` ensures that the JUCE helper tool is
  always built for the x64 host, allowing ARM64 and 32-bit targets to configure on the same machine.
- Smaller things: `getWrapperTypeBeingCreated()`, `String::toStringView()`, `\n` as the default line
  ending, harfbuzz sources without `#line` markers.

To update JUCE, run `JUCE/update-JUCE.sh` to pull upstream into the subtree, then resolve any
conflicts. Commits affecting `JUCE/` should remain separate from commits affecting everything else.

## Embedding the limiter

The same limiter is available as
[`w1fastlimiter/w1fastlimiter.h`](w1fastlimiter/w1fastlimiter.h), a dependency-free, single-precision
C++17 header:

```cpp
#include "w1fastlimiter.h"

W1FastLimiter limiter;
limiter.update(0.5, 0.97, 0.2, sampleRate);   // linear threshold and ceiling; release time in seconds
limiter.process(inL, inR, outL, outR, nsamples);
```

The output lags by `W1FastLimiter::LATENCY` samples. Variants support interleaved buffers and provide
the delayed dry signal and gain curve where needed. Control changes glide smoothly rather than
clicking.

`test.cpp` checks the limiter against itself: all entry points must produce identical bits, the dry
signal and gain curve must agree with the audio, and peaks must remain below the ceiling:

```sh
cd w1fastlimiter && c++ -std=c++17 -O2 test.cpp -o test && ./test
```

## Licences

W1 Limiter is distributed under the [MIT licence](LICENSE), covering the plugin sources, scripts,
artwork and embeddable header.

- **JUCE** (`JUCE/`) retains its separate licence: AGPLv3, or the commercial JUCE licence where
  applicable. The patches made to it here are public-domain material. Binaries that you build and redistribute
  contain JUCE and, when AAX is present, the AAX SDK (GPLv3 or Avid's commercial terms), so the relevant
  terms apply to those binaries. The VST2 headers in the JUCE tree belong to Steinberg and are subject
  to Steinberg's terms; understand those terms before redistributing VST2 builds.
- **Open Sans** (`Plugin/resources/opensans.ttf`) is Open Sans Medium 3.000, with light edits and a
  reduced size, licensed under the [SIL Open Font License 1.1](Plugin/resources/opensans-OFL.txt).
- **`Plugin/resources/ifont.ttf`** derives from MgOpen Cosmetica Regular by Magenta Ltd. It contains a
  Latin subset with modified widths and has been renamed as required by
  [its licence](Plugin/resources/ifont-licence.txt).
- **The link icon** comes from Font Awesome Free 6.5.2, CC BY 4.0.
- **The globe** uses Natural Earth data, which is in the public domain.
- **The build tools** in `tools/` are third-party programs under their respective licences, listed in
  [`tools/README.md`](tools/README.md).

VST is a trademark of Steinberg Media Technologies GmbH. AAX and Pro Tools are trademarks of Avid
Technology, Inc. Audio Units is a trademark of Apple Inc.
