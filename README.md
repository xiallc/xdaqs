# XIA Data Acquisition SDK (XDAQS)

This library provides a development platform to customers developing a data acquisition
system for XIA's digitizer platform.

# Prerequisites

## Windows

1. [OpenSSL](https://slproweb.com/products/Win32OpenSSL.html)
    1. When downloading make sure you get the full version and **not** the one labeled "Light".
    2. When installing choose "Copy OpenSSL DLLs to: The OpenSSL binaries (/bin) directory".
2. An internet connection to download `yaml-cpp` and `zlib` sources.

## Debian

1. [yaml-cpp](https://github.com/jbeder/yaml-cpp)
2. [zlib](https://github.com/madler/zlib)
3. [openssl](https://openssl-library.org/)

## FreeBSD

1. [yaml-cpp](https://github.com/jbeder/yaml-cpp)

## Building

Once your dependencies are installed, you can build the XDAQS library and its associated tools (like
`omnitool`). The CMake configuration automatically handles the default options to build the SDK,
tools, and tests. We assume that you'll run these commands from the `xdaqs` root directory.

### Windows

Ensure you are executing these commands from an x64 Native Tools Command Prompt or an x64 Visual
Studio PowerShell terminal.

For a release build:

```bash
cmake -B build-release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

For a Debug build:

```bash
cmake -B build-debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
```

Note on OpenSSL: The CMake configuration automatically looks for OpenSSL in
`C:/Program Files/OpenSSL-Win64` by default. If you installed it to a custom location, you will need
to specify it during the generation step:

```
cmake -B build -S . -DOPENSSL_ROOT_DIR="C:\your\custom\path"
```

### Debian & FreeBSD

For a Release build:

```bash
cmake -B build-release -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel
```

For a Debug build:

```bash
cmake -B build-debug -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
```

## API Update Policy

By necessity, we will be making changes to the public API calls and the SDK. We will
adopt a process of depreciating interfaces then removing them. We will provide notice of

* no less than 3 months before removing an interface, and
* no less than 1 month before changing an interface.

Notices will appear in the source code, documentation, and release notes. We will
notify users via email 30 days prior to the deprecation date.

Deprecated interfaces will receive bug fixes during their deprecation phase, but will
receive no added functionality. This policy may not cover all situations, and will
evolve over time. For situations that don’t fit neatly into this policy, we will
ensure that the information is available in all relevant Release Notes.
