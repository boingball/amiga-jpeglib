# Amiga JPEGLib

Experimental native JPEG encoding library and IFF/ILBM conversion tools for AmigaOS.

This project contains work on converting Amiga IFF/ILBM images to baseline JPEG, including support for classic Amiga image formats.

## Status

Experimental / preservation state.

This repository is being preserved first and cleaned later. Some files may represent test versions or work-in-progress code.

## Features

- Baseline JPEG encoding
- IFF/ILBM loading
- 8-bit palette image support
- 24-bit ILBM support
- HAM6 support
- HAM8 support
- Extra Half-Brite / EHB support
- RLE BODY decompression
- JPEG quality setting

## Example Build

```bash
m68k-amigaos-gcc -o jpeg-encode JPEG-encode-v2.c JPEGLib.c -lamiga -lm

Usage
jpeg-encode <input.iff> <output.jpg> QUALITY 85

Example:

jpeg-encode RAM:Circles.iff RAM:Circles.jpg QUALITY 85
Target

Classic AmigaOS using m68k-amigaos-gcc / Bebbo GCC.

Notes

The goal of this project was to provide JPEG encoding functionality suitable for AmigaOS tools, including possible use by IPP/AirPrint printing applications.

## Toward an Amiga `jpeg.library`

A small adapter layer has been added in `src/jpeg_library_iface.h/.c` as a first step toward a real Amiga shared library.

Current adapter features:
- Context-based open/close lifecycle (`JPEG_Open` / `JPEG_Close`)
- Row-by-row 24-bit RGB upload (`JPEG_SetPixelRow24`)
- Save-to-file entry point (`JPEG_Save`)

This is not yet an Amiga Exec resident library (no `OpenLibrary()` vector table yet), but it provides a clean API boundary so the next step can wrap these functions in an actual `jpeg.library` implementation.

## Amiga shared-library skeleton (`jpeg.library`)

The repository now includes initial AmigaOS library skeleton sources:
- `src/jpeg_libinit.c` (`LibInit`, `LibOpen`, `LibClose`, `LibExpunge`, resident tag)
- `src/jpeg_vectors.c` (library vector table)
- `src/jpeg_library_api.c` + `src/jpeg_library.h` (exported API wrappers backed by `jpeg_library_iface`)

Example (cross-compile) object build:

```bash
m68k-amigaos-gcc -c src/JPEGLib.c src/jpeg_library_iface.c src/jpeg_library_api.c src/jpeg_libinit.c src/jpeg_vectors.c -Isrc
```

You can then link these objects into a `jpeg.library` binary with your AmigaOS linker script/toolchain conventions.
