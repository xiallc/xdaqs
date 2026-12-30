# Handel Release Infrastructure

We use [CPack](https://cmake.org/cmake/help/latest/module/CPack.html) to deal with the
majority of our release work. This tool comes bundled with CMake. It requires a
minimal amount of additional tools to generate Windows installers, DEB packages, and
source installs. For the full description see the
[Handel Release Procedure](https://xiallc.atlassian.net/wiki/spaces/Handel/pages/1990623239/Handel+Release+Procedure).

## CPack quick and dirty

After you build and compile the code, CMake drops `CPackConfig.cmake` and
`CPackSourceConfig.cmake` into your build directory. You can use those to generate the
various releases.

## Targets

The commands listed below assume you're in the build directory with the project already
built.

### generate_deb

Generates a DEB package that's compatible with `apt` on Debian systems. This installer
is experimental at best. It works, and installs, but its value is questionable.

```
cmake.exe --build ./ --target generate_deb
```

### generate_exe

Generates a Windows executable using the NSIS framework. We've kept this as stock as
possible to minimize the maintenance costs.

```
cmake.exe --build ./ --target generate_exe
```

### generate_src

Generates a zip archive that contains everything needed to compile the software from
scratch on any system. We use this artifact to populate our source release project.

```
cmake.exe --build ./ --target generate_src
```

### generate_zip

Generates a zip archive that contains the pre-compiled assets. It's equivalent to 
zipping up the folder generated when using cmake's `install` command. 

```
cmake.exe --build ./ --target generate_zip
```