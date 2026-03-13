# Nexus Download Manager (NexusDM)

A high-performance C++ based download manager using libcurl for multi-threaded downloading and SQLite3 for task persistence.

## Features
- Multi-threaded segmented downloading.
- Support for pause/resume.
- Native Windows SSL support (using Windows Certificate Store).
- Interactive command-line interface.

## Quick Setup Guide (Windows / MSYS2)

To get this project running on a fresh Windows machine, follow these steps:

### 1. Install MSYS2
Download and install MSYS2 from [msys2.org](https://www.msys2.org/).

### 2. Install Development Tools
Open the **MSYS2 MinGW64** terminal and run:
```bash
pacman -S --noconfirm mingw-w64-x86_64-toolchain \
                     mingw-w64-x86_64-cmake \
                     mingw-w64-x86_64-curl \
                     mingw-w64-x86_64-sqlite3 \
                     mingw-w64-x86_64-ca-certificates \
                     make
```

### 3. Build & Run
From the project root directory:

```bash
# Create and enter build directory
mkdir build
cd build

# Configure with CMake
cmake .. -G "MinGW Makefiles"

# Build the project
mingw32-make.exe -j8

# Run the executable
# (Ensure the required DLLs are in the bin folder or in your PATH)
./bin/NexusDM_v2.exe
```

### Required DLLs
The following DLLs (from `/mingw64/bin`) are required in the same folder as the `.exe`:
- `libcurl-4.dll`
- `libsqlite3-0.dll`
- `libstdc++-6.dll`
- `libgcc_s_seh-1.dll`
- `libwinpthread-1.dll`
- `zlib1.dll`
- `libzstd.dll`
- `libbrotlidec.dll`

## Usage
Once the `>` prompt appears, use the following commands:
- `add <url>`: Start a new download.
- `list`: Show current downloads.
- `pause <id>`: Stop a download.
- `resume <id>`: Continue a download.
- `exit`: Close the application.
