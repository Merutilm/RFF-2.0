# RFF2


## What is RFF?

**RFF** is an abbreviation for <u>**Ridiculously Fast Fractal**</u>.

- As the name suggests, This program is prioritized the speed over stability or accuracy.

## Overview
### Important : This program is **NOT COMPATIBLE** with **RFF(Java)** file extensions!

- A program that achieves extremely fast `Power-2 MB set`.

- The application is built with the `Vulkan`.

- This program uses `FPG(Fast-period-guessing)` which I developed. It automatically generates the `longest period` of the selected location.
This value is unmodifiable.

- This program uses `MPA(Multi-Periodic Approximation)` which I developed.
It is derived from `BLA` but completely replaces traditional `BLA`, achieving speedups of more than 2 times. \
To put it simply, it skips to the `Periodic point` directly.

- This program uses `SRPC(Segment-based Recursive Pattern-approximate Compression)` which I developed.
This algorithm significantly reduces the lookup time for compressed references. 
Although it is less efficient than zhuoran's existing waypoint-based reference compression,
it is very fast.

- This program uses `HNRE(Hierarchical Nested Reference Estimation)` which I developed.
Drawing inspiration from the Nested Minibrot calculation in the `Lavaurs` algorithm. 
However, the approach is entirely different and can be generalized.
See [HNRE-General](#hnre-general) for the generalized version.

- You can specify a compressor to render even extremely long period using less memory. \
Of course, the approximation table can also be compressed using this algorithm, and jumps a <u>**HUGE**</u> process! \
Therefore, If you are trying to render long periods (over `10,000,000` or so), You should compress the references. \
This will be <u>**SIGNIFICANTLY**</u> faster because it <u>**SUPERJUMPS**</u> process of table creation. 

- If it is still slow, Try using a Compute Shader! it is extremely powerful for Spiral patterns like `Seahorse Valley`, `Elephant Valley`.

- Save amazing images using shaders!

### HNRE-General
`HNRE` captures the period of a Minibrot and uses it as a single step of the next level.

- `HNRE-Special` only goes up the levels, so every period must be a multiple of the captured period.
- `HNRE-General` can also go down, so it can express **any** period, including prime numbers.

#### Period Matrix
Each period is a polynomial of the lower periods. The coefficients form a lower triangular matrix:
```text
P_0 = m_00
P_i = m_i0 + m_i1 * P_0 + m_i2 * P_1 + ... + m_ii * P_(i-1)
```
If only the diagonal is non-zero, it is the same as `HNRE-Special`.

For example, when `17024` is captured, the period `393072 = 1520 + 23 * 17024` becomes the row `[1520, 23]`.
The reference of this period needs only `18,566` steps instead of `393,072`.

#### Push and Pop
Before each step of an upper level, the program checks whether something important exists inside the step.
If one of them is detected, it pops to the lower level. When the step is safe again, it pushes back to the upper level.

1. **Periodic point interference** : a periodic point exists inside the step.
2. **FPG escape** : the period ends inside the step.

#### Usage
These options are in `HNRE` in `Fractal` menu.

1. Find a Minibrot with `Locate Minibrot`, and press `Capture Period`. \
The period must be at least `1000`, and at least `1000` times longer than the previous captured period.
2. Keep zooming **inside the area of the captured Minibrot**. The matrix is generated automatically. \
If you zoom out far from the captured Minibrot, the last captured period is ignored automatically, and `Reuse Reference` is turned off.
3. `Interference Tolerance` is the strictness of the interference check. `2` means `1e-2`, and it is the default value. \
`0` disables the check, which means `HNRE-Special`.

- Set the tolerance **before** zooming. If you change it at a deep location, the location will be shifted.
- Location files of older versions which contain captured periods are opened with `0`, because they were located with `HNRE-Special`.
- `HNRE` is an approximation and still experimental. The Compute Shader supports both `HNRE-Special` and `HNRE-General`.

## Get Started

- It's very simple. Just go into the `releases`, 
download the zip,
unzip it and run it.

- Or you can build manually.

### Requirements
*IMPORTANT : To use this application, the GPU must support `Vulkan`.*

If the following error occurs even though `Vulkan` is installed correctly, it is caused by the GPU not supporting `Vulkan`. 
In this case, use version `2.0.12.1`. Supported OS of this version is only Windows.
```terminaloutput
- [INITIALIZE] No suitable physical device found 

- registry lookup failed to get layer manifest file 
```

### Launch Application
#### installation
Go release, Install the .zip file that is compatible with your operating system.
Unzip and run it.

The application requires `opencv 4.11.0` and `vulkan`.

**It is configured to run on all 64-bit CPUs. If you want faster performance, build it yourself.**


#### for Windows

1. Install [MSYS2](https://www.msys2.org/)
2. Launch `clang64.exe`
3. Update MSYS2 packages:
```bash
pacman -Syu
```

4. Restart `clang64.exe`

5. Install required packages:
```bash
pacman -S mingw-w64-clang-x86_64-gmp  # If you want to build gmp manually, do not run that command.
pacman -S mingw-w64-clang-x86_64-make
pacman -S mingw-w64-clang-x86_64-cmake
pacman -S mingw-w64-clang-x86_64-ninja
pacman -S mingw-w64-clang-x86_64-clang
pacman -S mingw-w64-clang-x86_64-ffmpeg
pacman -S mingw-w64-clang-x86_64-vulkan
pacman -S mingw-w64-clang-x86_64-glm
pacman -S mingw-w64-clang-x86_64-glfw
```

6. Add the following directory to your Windows environment variable:
```text
MSYS2_ROOT : your-installed-msys2-path
Path : %MSYS2_ROOT%\clang64\bin
```

7. Restart the terminal or your PC after updating the environment variables.


#### for Linux (Ubuntu 24.04)


```bash
sudo apt update
sudo apt install -y clang clang-tools build-essential make cmake libopencv-dev libvulkan-dev libglm-dev ninja-build libgtk-3-dev git wget xz-utils libglfw3-dev
sudo apt install -y libavcodec-dev libavformat-dev libavutil-dev  # Optional, required by NVENC

wget https://gmplib.org/download/gmp/gmp-6.3.0.tar.xz
# You can get any version from https://gmplib.org/download/snapshot/gmp-next/
tar -xf gmp-6.3.0.tar.xz
cd gmp-6.3.0
mkdir build
cd build


../configure CFLAGS="-O3 -march=native"
make -j$(nproc)
sudo make install
cd ~

sudo ldconfig

```


### Build
The dependency [libgmp](https://gmplib.org/download/snapshot) must be built separately.  
**Static library** is required.

The dependency [opencv](https://github.com/opencv/opencv/tree/4.11.0) must be built separately.  
**Dynamic library** is required.

The dependency [vulkan-headers](https://github.com/KhronosGroup/Vulkan-Headers) must be built separately.  
The dependency [vulkan-loader](https://github.com/KhronosGroup/Vulkan-Loader) must be built separately.  
**Dynamic library** is required.

The dependency [FFmpeg](https://ffmpeg.org/) is optional. The video is encoded by the CPU without it.  
For the cross-compilation, set `FFMPEG_ROOT` to a shared build which contains `bin`, `include` and `lib`. \
The FFmpeg of OpenCV for Windows cannot be used, because it is built without `NVENC`. \
`win64-lgpl-shared` of [FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) is available. The version `8.1` requires the NVIDIA driver `570` or newer.


```bash

git clone https://github.com/Merutilm/RFF-2.0
cd RFF-2.0
cmake -G "Ninja" -B build 
```
Then follow the instructions displayed in the shell.




### Troubleshooting
#### for Windows
If the built application does not launch:

- Make sure `clang64\bin` is added to your `Path`
- Restart the terminal or your PC
- Launch the application from `clang64.exe`
- Verify required DLLs exist in `clang64\bin`

```bash
mkdir build

cmake -B build -G "Ninja" -S . \
-DCMAKE_TOOLCHAIN_FILE=cmake/windows-x86_64.cmake
-DRFF_BUILD_PROFILE=Native
-DMSYS2_CLANG="C:/msys64/clang64"

cmake --build build
```


## Features
- The status bar on the window means the following (from left to right):

1. The iterations of the pixel pointed to by the mouse cursor
2. The zoom of current location.
3. The estimated period of this location. (The number in parentheses is the length of the Reference and `MPA` array.)
4. The elapsed time since the calculation started
5. The Process

- Video renderer is built-in!
1. Use `Dynamic Map` or `Static Map` to generate video `keyframes`. \
This option is in `Data Settings` in `Video` menu.
2. `Dynamic Map` stores whole iteration data each pixel. It is losslessly compressed, but still requires large capacity. \
the extension is `.rfm`.
3. `Static Map` stores as `image` and `info` files. It requires less capacity but also the most `shaders` are disabled. \
the extension of `info` file is `.rfsm`.
4. Export your own Video using existing `keyframes`. \
The video is encoded by `NVENC` if an NVIDIA GPU is available, otherwise by the CPU. \
`Quality` in `Export Settings` is in the range of `1` to `51`, and the lower is the better. It is used by `NVENC` only.


- Find the nearest Minibrot with `Locate Minibrot` in `Explore` menu.
- More features will be added soon.

## Uses of AI
### Before 3.0
`AI-generated code` accounted for approximately `0.5%` of the total source code.

- `GPT-6 Luna` was used to generate `math.glsl` to calculating log and exp.
- `Claude Sonnet 5.5` was used solely to validate and benchmark my `HNRE` algorithm.
- `Claude Opus 5.5` proposed new optimized algorithm: `HNRE+STMS` for `Locate Minibrot`.
- `GPT-6 Astra` proposed new optimized algorithm: `STMS` for `Locate Minibrot`. 

### Since 3.0
The code and some shaders have been rewritten based on `AI-generated code`. 
`Implemented by me` includes every line I have written, even if the AI modified or deleted it later. The lines which are only moved to another file are not counted as the AI.

| | Lines | Ratio |
|---|---:|---|
| Implemented by me | 23,921 | `59.8%` of all written lines |
| Added by AI | 16,076 | `40.2%` of all written lines |
| Modified by AI | 1,651 | `6.9%` of my lines |
| Deleted by AI | 2,197 | `9.2%` of my lines |

All of the following were implemented with `Claude Opus 5.6`.

#### Based on my theory, design or idea
- `HNRE-General` : The period matrix, push/pop of the levels, and the conditions that detect interference and FPG escape are my own work.
The AI wrote the code and filled in the parts that my design had left open, such as the exact rule for returning to the upper level
and the extension of `Locate Minibrot`.
- `Modular Iteration` : Based on my `HNRE` period matrix. It connects the renderer, shaders, map files and video, to get accurate colors at extremely high iterations.
- Automatic interval of the palette, stripe and slope : Based on my idea of real-time min/max iteration and the difference of iteration vectors.
- Color continuity of the video between the keyframes : Based on my ideas of using the minimum iteration of the next keyframe as the reference pixel, and changing the color itself instead of the iteration.
- Palette with multiple levels : Based on my ideas of storing all levels in a single color list with offsets, using integer multiples of the lower period,
weakening the higher levels if the range of the iterations is small, and repeating a palette with the powers of its period,
repeating the levels infinitely, and searching the visible level of each pixel from the difference of the adjacent pixels.
- Lossless compression of `.rfm` : Includes my idea of storing the same iteration arrays only once.

#### Proposed by the AI
- Solver of `Locate Minibrot` that processes every row of `HNRE` at once.
- Solver of `Locate Minibrot` that reuses the beginning of the orbit : The idea is from `AOML` ([superfractal/math](https://github.com/superfractal/math)), and the code was newly written for this project.
- Palette that equalizes the area of the colors : It started from my idea of ignoring extreme iterations.

#### Others
- Gradient editor, wave and random generator of the palette.
- 40 palette presets of the themes : Nature, Cosmos & Minerals, Metal & Retro, and Pastel & Patterns.
- Shader effects : Edge Glow, Iridescence, Metallic, Contour and other stripes, Light Rays, Tone Mapping, and their presets.
- Settings panel : pages, cards, search and animations. The contents of the cards are based on the previous menus.
- Port of `HNRE` and `Modular Iteration` to the Compute Shader.
- Exact gradient of the slope, calculated from the iterations of each level.

## Known Issues & Problems
- The program was compiled with -ffast-math, so sometimes results incorrect image at some location.

- This is weak for complex spiral patterns and mandelbrot plane, because there are only formulas for the  recursive julia sets.  
  I will add that formulas in the future.

- Compute shader renders using single precision; it is fast but inaccurate. 
This can lead to trouble in specific high-rotation count locations,
the trouble was found at the following location: `1E20 main-bulb Elephant Valley` and `Elephant² Valley`.

- An issue occurs where the reference calculation slows down unusually at the certain very deep locations.