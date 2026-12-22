# RFF 2.0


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

- You can specify a compressor to render even extremely long period using less memory. \
Of course, the approximation table can also be compressed using this algorithm, and jumps a <u>**HUGE**</u> process! \
Therefore, If you are trying to render long periods (over `10,000,000` or so), You should compress the references. \
This will be <u>**SIGNIFICANTLY**</u> faster because it <u>**SUPERJUMPS**</u> process of table creation. 

- If it is still slow, Try using a Compute Shader! it is extremely powerful for Spiral patterns like `Seahorse Valley`, `Elephant Valley`.

- Save amazing images using shaders!

## Get Started

- It's very simple. Just go into the `releases`, 
download the zip,
unzip it and run installer.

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
2. `Dynamic Map` stores whole iteration data each pixel. It requires large capacity. \
the extension is `.rfm`.
3. `Static Map` stores as `image` and `info` files. It requires less capacity but also the most `shaders` are disabled. \
the extension of `info` file is `.rfsm`.
4. Export your own Video using existing `keyframes`.


- Find the nearest Minibrot with `Locate Minibrot` in `Explore` menu.
- More features will be added soon.

## Uses of AI
- The installer and some shaders have been rewritten based on `AI-generated code`. 
This accounts for approximately `11.2%` of the total source code.

- `GPT-6 Luna` was used to generate `math.glsl` to calculating log and exp.

- `Claude Sonnet 5.5` was used solely to validate and benchmark my `HNRE` algorithm.

- `Claude Opus 5.5` proposed new optimized algorithm: `HNRE+STMS` for `Locate Minibrot`.

- `GPT-6 Astra` proposed new optimized algorithm: `STMS` for `Locate Minibrot`. 

- `Claude Opus 5.6` was used to implement the `Modular Iteration` pipeline, based on my `HNRE` period matrix. 
It connects the renderer, shaders, map files and video, to get accurate colors at extremely high iterations.

## Known Issues & Problems
- The program was compiled with -ffast-math, so sometimes results incorrect image at some location.

- This is weak for complex spiral patterns and mandelbrot plane, because there are only formulas for the  recursive julia sets.  
  I will add that formulas in the future.

- Compute shader renders using single precision; it is fast but inaccurate. 
This can lead to trouble in specific high-rotation count locations,
the trouble was found at the following location: `1E20 main-bulb Elephant Valley` and `Elephant² Valley`.

- An issue occurs where the reference calculation slows down unusually at the certain very deep locations.