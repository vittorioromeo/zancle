# Zancle -- Vittorio Romeo's SFML Fork

> *(This is a fork of SFML by Vittorio Romeo.)*

- [**Major changes and design rationale**](DESIGN.md)

- [**Upstream SFML repository**](https://github.com/SFML/SFML)

## How to build

### Windows

1. Get and install [MSYS2](https://www.msys2.org/)

2. Open a MSYS shell (see [MSYS2 Environments](https://www.msys2.org/docs/environments/)) and run the following command:

    ```bash
    pacman -S mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-clang-tools-extra mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake git mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-ccache mingw-w64-clang-x86_64-ccache
    ```

3. Open a UCRT64 shell (see [MSYS2 Environments](https://www.msys2.org/docs/environments/))

4. Clone this repository:

    ```bash
    git clone https://github.com/vittorioromeo/Zancle
    ```

5. Enter the directory and run CMake with one of the presets:

    ```bash
    cd Zancle
    cmake --preset vrdev_clang
    ```

6. Enter the preset build directory and run `ninja`:

    ```bash
    cd build_vrdev_clang
    ninja
    ```

7. If the build succeeded, you should now be able to run examples directly from the build directory using the `run_example.sh` script:

    ```bash
    ../run_example.sh island
    ```

8. For Emscripten support, run the following command:

    ```bash
    pacman -S mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-clang-tools-extra mingw-w64-clang-x86_64-gcc mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-emscripten
    ```

9. Open a CLANG64 shell (UCRT64 is bugged with Emscripten at the moment) (see [MSYS2 Environments](https://www.msys2.org/docs/environments/))

10. In the main repository directory, run:

    ```bash
    cmake --preset vrdev_emcc
    cd build_vrdev_emcc
    ninja
    ```

11. If the build succeeded, you should now be able to run examples directly from the build directory using the `run_example.sh` script (it auto-detects Emscripten build directories by name and uses `emrun`):

    ```bash
    ../run_example.sh island
    ```


### Ubuntu 24.04

> Contributed by @menuet.

```
COMPILER=gcc-14
PRESET=vrdev_gcc

# Install necessary tools and dependencies
sudo apt-get update
sudo apt-get install -y --no-install-recommends nodejs npm git mesa-utils lld
sudo apt-get install -y --no-install-recommends libxrandr-dev libxi-dev libxcursor-dev libxss-dev libxtst-dev libglfw3-dev libudev-dev libfreetype-dev libogg-dev libvorbis-dev libflac-dev
sudo npm install -g setup-cpp@v0.38.3
sudo setup-cpp --compiler ${COMPILER} --cmake true --ninja true --ccache true --make true

# Export env vars for using tools
sudo -s
source .cpprc
exit
source .cpprc

# Verify tools availability
glxinfo | head -n10
git --version
g++ --version
cmake --version
ninja --version
ccache --version

# Create a working directory
mkdir -p work
cd work

# Clone the repo
git clone https://github.com/vittorioromeo/Zancle.git

# Cmake Configure and Build
cd Zancle
cmake --preset ${PRESET}
cmake --build build_${PRESET}
```


### Building with a local SDL

CMake downloads the version of SDL that Zancle is tested with. To build another checkout instead, set the environment variable `ZA_SDL_SOURCE_DIR` to its folder before a build directory is configured for the first time, or pass it to CMake at any time:

```bash
cmake --preset vrdev_clang -DZA_SDL_SOURCE_DIR=/path/to/SDL
```

The configuration prints which SDL is used.


## External dependencies

-   [_stb_image_ and _stb_image_write_](https://github.com/nothings/stb) are [public domain](https://github.com/nothings/stb/blob/master/LICENSE)
-   [_freetype_](https://gitlab.freedesktop.org/freetype/freetype) is under the [FreeType license or the GPL license](https://gitlab.freedesktop.org/freetype/freetype/-/blob/master/LICENSE.TXT)
-   [_libogg_](https://gitlab.xiph.org/xiph/ogg) is under the [BSD license](https://gitlab.xiph.org/xiph/ogg/-/blob/master/COPYING)
-   [_libvorbis_](https://gitlab.xiph.org/xiph/vorbis) is under the [BSD license](https://gitlab.xiph.org/xiph/vorbis/-/blob/master/COPYING)
-   [_libflac_](https://gitlab.xiph.org/xiph/flac) is under the [BSD license](https://gitlab.xiph.org/xiph/flac/-/blob/master/COPYING.Xiph)
-   [_minimp3_](https://github.com/lieff/minimp3) is under the [CC0 license](https://github.com/lieff/minimp3/blob/master/LICENSE)
-   [_miniaudio_](https://github.com/mackron/miniaudio) is [public domain or under the MIT No Attribution license](https://github.com/mackron/miniaudio/blob/master/LICENSE)
-   [_qoi_](https://github.com/phoboslab/qoi) is under the [MIT license](https://github.com/phoboslab/qoi/blob/master/LICENSE)

<!-- only in upstream:

-   [_cpp-unicodelib_](https://github.com/yhirose/cpp-unicodelib) is under the [MIT license](https://github.com/yhirose/cpp-unicodelib/blob/master/LICENSE)
-   [_HarfBuzz_](https://github.com/harfbuzz/harfbuzz) is under the [Old MIT license](https://github.com/harfbuzz/harfbuzz/blob/main/COPYING)
-   [_SheenBidi_](https://github.com/Tehreer/SheenBidi) is under the [Apache license](https://github.com/Tehreer/SheenBidi/blob/master/LICENSE)
-   [_Mbed TLS_](https://github.com/Mbed-TLS/mbedtls) is under the [Apache license or the GPL license](https://github.com/Mbed-TLS/mbedtls/blob/main/LICENSE)

-->
