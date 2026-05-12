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
