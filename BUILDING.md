## Building OpenJKDF2

> **This fork only builds for 32-bit ARMv7 Android 7.0+.** Jump to [32-bit ARMv7 Android 7.0+ (armeabi-v7a)](#android-armv7); for building, it only needs that section. The other platform instructions below are kept from [upstream](https://github.com/shinyquagsire23/OpenJKDF2) for reference only: they are not built, tested or supported here, and CI in this fork only builds the Android ARMv7 APK.

Building is currently tested primarily on Arch Linux, Ubuntu 20.04, and MacOS Monterey. Windows releases are cross-compiled using MinGW, however MSVC/Visual Studio is supported.

### 1) Install dependencies

<details>
  <summary>Arch Linux Dependencies</summary>

```
# All
pacman -S git cmake base-devel make python python-pip bison imagemagick gtk3 openssl protobuf zsh libpng curl
pip3 install cogapp

# Win32/MinGW
pacman -S mingw-w64

# Linux 32-bit
pacman -S multilib-devel lib32-sdl2 lib32-sdl2_mixer lib32-glew lib32-openal

# Linux 64-bit
pacman -S clang sdl2 sdl2_mixer glew openal

# WebAssembly
pacaur -S emscripten
```
</details>

<details>
  <summary>Ubuntu Dependencies</summary>

```
# Make sure everything is up to date before installing new dependencies
sudo apt-get update
sudo apt-get upgrade

# All
sudo apt install git build-essential cmake make python3 python3-pip bison imagemagick libgtk-3-dev protobuf-compiler zsh libpng-dev libcurl-dev
pip3 install cogapp

# On some Ubuntu versions (22.04?)
sudo apt install libstdc++-12-dev

# Win32/MinGW
sudo apt install mingw-w64

# Linux 32-bit
# TODO find equivalents: multilib-devel lib32-sdl2 lib32-glew lib32-openal

# Linux 64-bit
sudo apt install clang libsdl2-dev libsdl2-mixer-dev libopenal-dev libglew-dev libssl-dev libprotobuf-dev

# WebAssembly
# TODO find equivalents: emscripten

# Flatpak
sudo apt install flatpak qemu-user-static
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.freedesktop.Platform/aarch64/22.08 org.freedesktop.Sdk/aarch64/22.08
flatpak install flathub org.freedesktop.Platform/x86_64/22.08 org.freedesktop.Sdk/x86_64/22.08
```

Add the following to the end of ~/.bashrc:
```
export PATH=$PATH:~/.local/bin
```
</details>

<details>
  <summary>MacOS Dependencies</summary>

Before starting, install Xcode. This is required for OpenGL headers, among other things. For packaging a Universal build on ARM64 Macs, all `brew` steps should be done both natively and with an x86_64 prefix (see [here](https://gist.github.com/progrium/b286cd8c82ce0825b2eb3b0b3a0720a0) for how to set that up).
```
# All
brew install git cmake make python3 imagemagick
pip3 install cogapp generate-iconset

# After installing cogapp, make sure the following is in your ~/.zshrc:
# export PATH=$PATH:$HOME/Library/Python/3.8/bin

# Win32/MinGW building
brew install mingw-w64

# MacOS 64-bit
brew install openal-soft sdl2 sdl2_mixer glew openssl@1.1 protobuf libpng libmodplug

# WebAssembly
brew install emscripten
```
</details>

<details>
  <summary>Windows Dependencies</summary>

Download and install [Python 3.8](https://www.python.org/downloads/release/python-380/) (be sure it is added to your PATH when installing).

Install [cog](https://nedbatchelder.com/code/cog/index.html#h_installation) using pip (`pip3 install cogapp`). You may need to specify `pip` instead of `pip3`.

Download and install the OpenAL 1.1 SDK from [here](https://www.openal.org/downloads/). Then, add `OPENALDIR` to your system environment variables as `C:\Program Files (x86)\OpenAL 1.1 SDK`.

Download and install the latest CMake from [here](https://cmake.org/download/), or use Visual Studio 2022 which includes CMake support.

</details>

### 2) Compile the desired target

<details>
  <summary>64-bit Linux/SDL2</summary>

64-bit Linux supports both x86_64 and ARM64 targets, and has been tested on Intel, NVIDIA and V3D (Raspberry Pi 4) graphics cards. **GCC <11.1 is currently not supported due to crashes, use clang instead.**

```
git clone https://github.com/shinyquagsire23/OpenJKDF2.git
cd OpenJKDF2
git submodule update --init

export CC=clang
export CXX=clang++

chmod +x build_linux64.sh
./build_linux64.sh
LD_LIBRARY_PATH=build_linux64 ./build_linux64/openjkdf2
```
</details>

<details>
  <summary>64-bit Windows/SDL2, using MinGW</summary>

64-bit Windows can be cross-compiled from Linux or MacOS, and has been tested on Intel and NVIDIA graphics cards.

```
git clone https://github.com/shinyquagsire23/OpenJKDF2.git
cd OpenJKDF2
git submodule update --init

chmod +x build_win64.sh
./build_win64.sh
```
</details>

<details>
  <summary>MacOS SDL2</summary>

A full, universal MacOS appbundle can be created on ARM64 Macs using
```
git clone https://github.com/shinyquagsire23/OpenJKDF2.git
cd OpenJKDF2
git submodule update --init

./distpkg_macos.sh
```

Otherwise, a plain binary and single-architecture appbundle can be compiled using:
```
chmod +x ./.github/build_macos.sh
./.github/build_macos.sh
```
</details>

<details>
  <summary>iOS SDL3/ANGLE</summary>

iOS renders through [ANGLE](https://chromium.googlesource.com/angle/angle)'s Metal backend, which is **not** built by this repo. Point `ANGLE_ROOT` at a tree that already has `include/` plus `out/ios/` and/or `out/ios-sim/` containing `libEGL.framework` and `libGLESv2.framework`:

```
cd <your angle checkout>
gn gen out/ios --args='is_debug=false target_os="ios" target_cpu="arm64" \
    target_environment="device" ios_enable_code_signing=false \
    angle_enable_vulkan=false angle_enable_swiftshader=false'
autoninja -C out/ios libEGL libGLESv2
# ...and target_environment="simulator" into out/ios-sim for the Simulator slice.
```

Then:

```
git clone https://github.com/shinyquagsire23/OpenJKDF2.git
cd OpenJKDF2
git submodule update --init

export ANGLE_ROOT=<your angle checkout>       # or vendor it at 3rdparty/angle
./build_ios.sh                                # device  -> OpenJKDF2-iOS.app
IOS_PLATFORM=SIMULATOR ./build_ios.sh         # sim     -> OpenJKDF2-iOS-Simulator.app
```

Running in the Simulator:

```
xcrun simctl boot "<device name>"
xcrun simctl install booted OpenJKDF2-iOS-Simulator.app
xcrun simctl launch --console booted org.openjkdf2.openjkdf2
```

Game assets go in the app's `Documents/jk1` (or `Documents/mots`) directory. They can be copied in over Finder file sharing or the Files app.

The default deployment target is **iOS 18.0**, and Signing is ad-hoc by default. For a device build, export `IOS_CODESIGN_IDENTITY` (e.g. `"Apple Development: you@example.com (XXXXXXXXXX)"`), `IOS_BUNDLE_ID` matching your provisioning profile, and `IOS_ENTITLEMENTS` pointing at an entitlements file for that profile. Note that an ad-hoc signature with entitlements is rejected at launch, which is why entitlements are opt-in.

</details>

<a id="android-armv7"></a>
<details>
  <summary>32-bit ARMv7 Android 7.0+ (armeabi-v7a) — this fork</summary>

Targets 32-bit ARM (`armeabi-v7a`, NEON) at Android 7.0 / API 24, e.g. the NVIDIA Shield Tablet K1.

**Easiest: let GitHub build it.** This is the only CI workflow in this fork. Every push to `master` and every pull request runs the *Android ARMv7 (Shield Tablet K1)* workflow (`.github/workflows/android-armv7.yml`). It builds the APK in ARM instruction encoding (Thumb-2 measured the same on the K1; set `OPENJKDF2_ARM_MODE=thumb` to build it). It checks that each APK only contains `armeabi-v7a` code, only links libraries that exist on Android 7, and contains Cortex-A15-generation instructions. The APK is attached to the run as the `OpenJKDF2-armeabi-v7a-arm-apk` artifact (download it from the run's *Summary* page), with a simpleperf profiling kit alongside. The work branch `k1-render-build2b` also builds on every push.

**CPU flags.** All native code, including SDL, SDL_mixer and OpenAL, is compiled with `-march=armv7ve -mfpu=neon-vfpv4 -mtune=cortex-a15` (`cmake_modules/android_armv7_cpu_flags.cmake`, applied through `CMAKE_PROJECT_INCLUDE` so it comes after the NDK's own flags). Set `OPENJKDF2_ARM_MODE=thumb` to build in Thumb-2 encoding.

**Building locally** needs the Android NDK (r27 tested), the Android SDK, JDK 17, CMake, Python 3 with `cogapp`, and a **full** (not shallow) git clone:
```
git clone --recursive https://github.com/dleer/OpenJKDF2_ARMv7-A.git
cd OpenJKDF2_ARMv7-A

export ANDROID_NDK_HOME=/path/to/android-ndk-r27c
export ANDROID_HOME=/path/to/android-sdk
./build_android_armv7.sh            # -> android-OpenJKDF2-armeabi-v7a.apk
./build_android_armv7.sh install    # build, then adb install -r
```
Native libraries land in `packaging/android-project/app/src/main/jniLibs/armeabi-v7a/` and Gradle packages them.

**Versioning.** `versionCode` is the git commit count, so each new commit produces a higher number and Android treats the APK as an update. `versionName` is `<engine version>-armv7.<commit count>+<short sha>`, with the engine version taken from `cmake_modules/version.cmake`. The build refuses to run from a shallow clone, because it would undercount and produce an APK that can't install over an existing one.

**Signing.** Android only installs an update over an existing app if both are signed with the same key. When `OPENJKDF2_KEYSTORE` (path to a keystore), `OPENJKDF2_KEYSTORE_PASSWORD` and optionally `OPENJKDF2_KEY_ALIAS` (default `openjkdf2`) are set, Gradle signs with that key; otherwise it uses the machine's throwaway debug key. CI reads the key from two repository secrets (*Settings → Secrets and variables → Actions*):

| Secret | Value |
| --- | --- |
| `ANDROID_KEYSTORE_BASE64` | the keystore file, base64-encoded |
| `ANDROID_KEYSTORE_PASSWORD` | its password |

To create a keystore: `keytool -genkeypair -keystore openjkdf2.keystore -storetype PKCS12 -alias openjkdf2 -keyalg RSA -keysize 2048 -validity 10950 -dname "CN=OpenJKDF2 ARMv7"`. Keep the file and password backed up: losing them means users have to uninstall (and lose their data) to update. Local builds signed with a different key won't install over CI/release builds.

**Publishing a release.** Push a tag starting with `v` from `master`:
```
git checkout master && git pull
git tag -a v1.0.0 -m "OpenJKDF2 ARMv7 v1.0.0"
git push origin v1.0.0
```
The workflow builds the tagged commit and publishes a GitHub Release named *OpenJKDF2 ARMv7 v1.0.0* with `OpenJKDF2-v1.0.0-armeabi-v7a.apk` attached and auto-generated notes listing the merged changes. Tags with a hyphen (e.g. `v1.1.0-beta1`) are marked as pre-releases. You can also create the tag from the web UI (*Releases → Draft a new release → Choose a tag → create new tag* on `master`, then *Publish*); the workflow then attaches the APK to that release.

**Debugging on device.** `adb logcat` shows engine output under the `OpenJKDF2` tag, SDL under `SDL`, and the controllers Android reports at startup under `OpenJKDF2Input`.

</details>

<details>
  <summary>Emscripten/WebAssembly</summary>

WASM builds are semi-supported, but break often. The last tested tag for WASM is `v0.2.0`.

```
mkdir -p wasm_out
```

Copy your `episode/` and `resource/` directory to `wasm_out`, then

```
chmod +x ./build_run_openjkdf2_wasm.sh
./build_run_openjkdf2_wasm.sh
```
</details>

<details>
  <summary>x86 Linux/SDL2, mmap blobs</summary>

OpenJKDF2 supports an experimental hybrid compilation for Linux/SDL2 which uses `JK.EXE` for any unimplemented functions. Compile using: 

```
mkdir -p build_blobs
cd build_blobs

cmake .. -DOPENJKDF2_USE_BLOBS=true
make -j10
``` 

then copy `openjkdf2` to the same directory as JK.EXE and run it. *JK.EXE version 1.0.0 is required in order to use blobs!*

`mmap` is used to maintain all `.rodata`, `.data`, and `.bss` variables in the same addresses as `JK.EXE`, and if `openjkdf2` invokes an unimplemented function, it will jump to the mapped `JK.EXE` implementation.
</details>

<details>
  <summary>32-bit Linux/SDL2, blobless</summary>

```
mkdir -p build
cd build

cmake .. --toolchain ../cmake_modules/toolchain_linux_32.cmake
make -j10
```
</details>

<details>
  <summary>x86 Win32/MinGW hook DLL</summary>

`./build.sh`
</details>

<details>
  <summary>x86_64 Visual Studio 2022 Project</summary>

Clone the repository using git, then initialize subrepositories (`git submodule update --init`). Then open VS 2022 and select `Open a local folder`. Right click CMakeLists.txt and select `Configure OpenJKDF2` until it succeeds (for some reason it errors a few times initially on SDL2_mixer, etc). Once it succeeds, right click CMakeLists.txt and select `Build`. 

After it builds you can set it as a startup item, from there it should work and debug as expected.

Sometimes if there are significant CMake changes, you may need to right-click `CMakeLists.txt` and select `Delete Cache and Reconfigure`. You may also need to make sure subrepositories are up to date using `git submodule update` before reconfiguring.
</details>

<details>
  <summary>x86_64 Windows MSVC/Visual Studio Project (Legacy, deprecated)</summary>

Run the CMake GUI and select the `OpenJKDF2/` directory for your sources. Create `OpenJKDF2/build` and set it as your build folder. Click `Configure` until it succeeds (for some reason it errors a few times initially), then click `Generate` and `Open Project`.

You'll probably want to set `openjkdf2-64` as the default project, from there it should work and debug as expected.
</details>

<details>
  <summary>Nintendo DSi</summary>

See [here](https://blocksds.skylyrac.net/docs/setup/) for setting up BlocksDS environment, then

`./build_twl.sh`
</details>


<details>
  <summary>Dreamcast</summary>

See [here](https://dreamcast.wiki/Getting_Started_with_Dreamcast_development) for setting up KallistiOS environment, then

`brew install ` TODO I need to catalogue everything

`./build_dreamcast.sh`
</details>

