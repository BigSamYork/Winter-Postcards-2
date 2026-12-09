# Winter Postcards - Build & Environment Setup Guide

## Prerequisites Installation

### Windows (Recommended: Visual Studio 2022 Community)

#### Step 1: Install CMake
```powershell
# Using Chocolatey (if installed)
choco install cmake --version=3.28.0

# OR download manually
# https://cmake.org/download/
# Add CMake to PATH: C:\Program Files\CMake\bin
```

#### Step 2: Install Visual Studio Build Tools
```
Download: https://visualstudio.microsoft.com/vs/community/
Install: Desktop development with C++
  - MSVC v143 C++ compiler
  - Windows 10/11 SDK
  - CMake tools for Visual Studio
```

#### Step 3: Install GLFW and GLM
```powershell
# Option A: Using vcpkg (recommended for Windows)
git clone https://github.com/Microsoft/vcpkg.git C:\vcpkg
cd C:\vcpkg
.\vcpkg integrate install
.\vcpkg install glfw3:x64-windows glm:x64-windows

# Then build with:
# cmake -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake ..

# Option B: Manual installation
# Download GLFW: https://www.glfw.org/download.html
# Download GLM: https://github.com/g-truc/glm/releases
# Extract to C:\LocalLibs\glfw and C:\LocalLibs\glm
# Update CMakeLists.txt with paths
```

#### Step 4: Verify Installation
```powershell
cmake --version          # Should show 3.20+
cl /?                    # Should show MSVC version
```

---

### macOS (Clang + Homebrew)

```bash
# Install Homebrew if needed
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# Install dependencies
brew install cmake
brew install glfw
brew install glm

# Verify
cmake --version
clang --version
```

---

### Linux (Ubuntu/Debian)

```bash
# Update package list
sudo apt update

# Install C++ build tools and CMake
sudo apt install -y build-essential cmake git

# Install graphics libraries
sudo apt install -y libglfw3-dev libglm-dev libgl1-mesa-dev

# Verify
cmake --version
g++ --version
```

### Linux (Fedora/RHEL)

```bash
sudo dnf install -y cmake gcc-c++ git
sudo dnf install -y glfw-devel glm-devel mesa-libGL-devel

cmake --version
g++ --version
```

---

## Building Winter Postcards

### Quick Build (Unified Player - Recommended)

```bash
cd C:\temp\WinterPostcards

# Create build directory
mkdir build
cd build

# Configure CMake
cmake ..

# Build Release
cmake --build . --config Release

# Output
# Windows: build\Release\WinterPostcards.exe
# macOS/Linux: build/WinterPostcards
```

### Individual Builds

```bash
# Just the stylised version
cmake --build . --config Release --target WinterPostcards_Stylised

# Just the miniature version
cmake --build . --config Release --target WinterPostcards_Miniature

# Just the unified player (default)
cmake --build . --config Release --target WinterPostcards
```

### Debug Build

```bash
cmake --build . --config Debug

# Includes symbols, no optimizations, easier to debug
# Output: build\Debug\WinterPostcards.exe
```

---

## Running the Application

### Windows (Command Prompt / PowerShell)

```cmd
# Windowed mode (default)
.\build\Release\WinterPostcards.exe /w

# Fullscreen
.\build\Release\WinterPostcards.exe

# Garage projector mode (black borders at top/bottom)
.\build\Release\WinterPostcards.exe /garage

# Windowed + miniature style
.\build\Release\WinterPostcards.exe /w
# Then press 'S' to toggle to miniature
```

### macOS / Linux

```bash
# Windowed mode
./build/WinterPostcards /w

# Fullscreen
./build/WinterPostcards

# Garage mode
./build/WinterPostcards /garage
```

---

## Keyboard Controls

| Key | Action |
|-----|--------|
| **S** | Toggle between Stylised (Rev01) and Miniature (Rev02) styles |
| **Space** / **Right Arrow** | Fade to next postcard (3.2 sec fade) |
| **N** / **Page Down** | Cut to next postcard (instant, no fade) |
| **P** | Pause animation |
| **A** | Resume / Animate (after pause) |
| **B** | Request bears on current trail (if suitable) |
| **Y** | Request yeti on current trail (if suitable) |
| **G** | Toggle garage mode (black rows on projector) |
| **1** | Hold current postcard for 1 second |
| **2-9** | Hold current postcard for 2-9 seconds |
| **0** | Reset hold timer to 0 |
| **ESC** | Exit application |

---

## Troubleshooting

### "CMake: command not found"
- **Windows**: Add CMake to PATH: `setx PATH "%PATH%;C:\Program Files\CMake\bin"`
- **macOS**: Ensure Homebrew installed correctly: `brew --version`
- **Linux**: Reinstall: `sudo apt install cmake` or `sudo dnf install cmake`

### "GLFW initialization failed"
- **Cause**: GLFW not installed or not in CMake search path
- **Fix Windows**: 
  ```powershell
  vcpkg install glfw3:x64-windows
  # Then rebuild with vcpkg toolchain
  ```
- **Fix macOS**: `brew install glfw`
- **Fix Linux**: `sudo apt install libglfw3-dev`

### "OpenGL 4.5 context creation failed"
- **Cause**: GPU driver doesn't support OpenGL 4.5
- **Fix**: Fall back to OpenGL 4.1
  ```bash
  # Edit CMakeLists.txt or in main.cpp:
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);  // Changed from 5 to 1
  ```

### "Shader compilation error"
- **Cause**: GLSL syntax error or unsupported feature
- **Fix**: Check console output for GLSL error messages
  - Adjust shader version if needed: `#version 410 core` (vs. 450)
  - Verify GPU driver is up-to-date

### "Build fails with linker error"
- **Cause**: Missing library or wrong library version
- **Windows with vcpkg**:
  ```powershell
  vcpkg list
  vcpkg install glfw3:x64-windows glm:x64-windows --recurse
  ```
- **Other platforms**: Verify development headers are installed
  - `apt-file list libglfw3-dev` (Linux)
  - `brew list glfw` (macOS)

### "Build succeeds but application crashes on startup"
- **Cause**: Missing runtime library or incompatible driver
- **Windows**: Install Visual C++ redistributable
  ```
  https://support.microsoft.com/en-us/help/2977003
  ```
- **Other**: Check console for error message

---

## Development Workflow

### Edit Motion Engine
```bash
# Edit this file
vim shared/motion/kinematics.hpp

# Rebuild
cd build
cmake --build . --config Release

# Run and test
./Release/WinterPostcards /w
```

### Edit Stylised Geometry (Rev01)
```bash
# Edit geometry generator
vim rev01-stylised/src/geometry.cpp

# Rebuild
cd build
cmake --build . --config Release

# Run and test with S key to toggle styles
./Release/WinterPostcards /w
```

### Edit Miniature Geometry (Rev02)
```bash
# Edit geometry generator
vim rev02-miniature/src/geometry.cpp

# Rebuild
cd build
cmake --build . --config Release

# Run and test
./Release/WinterPostcards /w
# Press S to switch to miniature
```

---

## Performance Profiling

### GPU Profiling (NVIDIA)
```bash
# Install NVIDIA NSight Systems
# Run with profiler:
nsys profile --trace=cuda,nvtx ./build/Release/WinterPostcards /w
```

### CPU Profiling (Linux/macOS)
```bash
# Profile with perf (Linux)
perf record ./build/WinterPostcards /w
perf report

# Profile with Instruments (macOS)
# Or use Xcode: Product → Profile
```

### Visual Studio Debugger (Windows)
```
# In Visual Studio:
# Open build/WinterPostcards.sln
# Debug → Start Debugging
# Set breakpoints in source code
```

---

## Continuous Integration / GitHub Actions

For future CI/CD, example workflow:

```yaml
# .github/workflows/build.yml
name: Build

on: [push, pull_request]

jobs:
  build:
    runs-on: ${{ matrix.os }}
    strategy:
      matrix:
        os: [windows-latest, ubuntu-latest, macos-latest]
    steps:
      - uses: actions/checkout@v3
      - run: cmake --version
      - run: mkdir build && cd build && cmake .. && cmake --build . --config Release
```

---

## Delivery & Distribution

### Create Standalone Executable

```bash
# After building Release
mkdir WinterPostcards-Release
cp build/Release/WinterPostcards.exe WinterPostcards-Release/
cp README.md WinterPostcards-Release/
# (All other source files are compiled into executable; no assets needed)
zip -r WinterPostcards-Release.zip WinterPostcards-Release/
```

### Create Windows Installer (Optional)

```bash
# Install NSIS
choco install nsis

# Create installer script (WinterPostcards.nsi)
# Then build:
makensis WinterPostcards.nsi
```

### Create macOS App Bundle (Optional)

```bash
# Bundle executable into .app
mkdir -p WinterPostcards.app/Contents/MacOS
mkdir -p WinterPostcards.app/Contents/Resources
cp build/WinterPostcards WinterPostcards.app/Contents/MacOS/
cp README.md WinterPostcards.app/Contents/Resources/
# Create Info.plist
```

---

## Next Steps

1. **Install dependencies** using the guide above for your OS
2. **Clone/download** Winter Postcards source
3. **Build**: Follow "Quick Build" section
4. **Run**: Follow "Running the Application" section
5. **Develop**: Use "Development Workflow" for making changes

For more information:
- [README.md](./README.md) — Project overview
- [DEVELOPMENT.md](./DEVELOPMENT.md) — Development guidelines
- [BUILD-PLAN.md](./BUILD-PLAN.md) — Implementation timeline
- [MOTION-STUDIES.md](./docs/MOTION-STUDIES.md) — Motion validation

---

**Questions?** Check the console output for error messages, or review the files above.
