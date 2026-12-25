# Third-party notices

The Dissidia 012 PC port is distributed under the MIT License (`Dissidia012-LICENSE.txt`, the port; `PortableKit-LICENSE.txt`,
the framework it is built on, with the port's patches, which are MIT too). The app also contains the
third-party software listed here, each under its own license. The license texts are in this folder, `Dissidia012.app/Contents/Resources/licenses/`.

The port does not include the game, its assets or anything made from them. You provide the disc image of a copy you
own; what the app makes from it (the decrypted executable, the recompiled code and the libraries compiled from it)
stays on your Mac and is for your own use only. The program contains the PSP's published fixed keys, as PortableKit's
ports do, and the published key for the game's executable, so it can read your disc.

## Compiled into the program

### PortableKit

The recompiler (`psp_recomp`), the runtime and the PSP system around the game. MIT License:
`PortableKit-LICENSE.txt`. <https://github.com/TeamGDB/PortableKit>, with the patches in the port's repository
(`port/portablekit-patches`).

### Dear ImGui 1.92.9b

The port's menus. Copyright (c) 2014-2026 Omar Cornut. MIT
License: `DearImGui-LICENSE.txt`.
<https://github.com/ocornut/imgui>

### tiny-AES-c

AES for reading the disc's executable and for save data. Released into the public domain under the Unlicense:
`tiny-AES-c-UNLICENSE.txt`. <https://github.com/kokke/tiny-AES-c>

### stb_truetype 1.26, stb_image 2.30 and stb_image_write 1.16

Text drawing and the PNG images of texture packs. Copyright (c) 2017 Sean Barrett. Used under the public-domain
dedication they offer as an alternative to the MIT License. <https://github.com/nothings/stb>

### xxHash 0.8.3

Texture hashes. Copyright (c) 2012-2021 Yann Collet. BSD 2-Clause License: `xxHash-LICENSE.txt`.
<https://github.com/Cyan4973/xxHash>

### Goudy Bookletter 1911

The serif of the titles on the save, load and keyboard screens. Copyright (c) 2010 Barry Schwartz. SIL Open Font
License 1.1: `GoudyBookletter1911-OFL.txt`. <https://fonts.google.com/specimen/Goudy+Bookletter+1911>

### Cinzel

The menu's titles. Copyright 2020 The Cinzel Project Authors. SIL Open Font License 1.1: `Cinzel-OFL.txt`.
<https://github.com/NDISCOVER/Cinzel>

### Barlow and Barlow Semi Condensed

The menu's text and its small capitals. Copyright 2017 The Barlow Project Authors. SIL Open Font License 1.1:
`Barlow-OFL.txt`. <https://github.com/jpt/barlow>

## Shipped as separate libraries

Dynamically linked, in `Dissidia012.app/Contents/Frameworks/`, and built from the unmodified sources below unless
noted. You may replace them with your own builds of the same or a compatible version.

### SDL3 3.4.16

Window, input and audio output. Copyright (C) 1997-2026 Sam Lantinga. zlib License: `SDL3-LICENSE.txt`.

- Library: `libSDL3.0.dylib`
- Source: <https://github.com/libsdl-org/SDL/releases/download/release-3.4.16/SDL3-3.4.16.tar.gz> (SHA-256 `7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68`)

### FFmpeg 7.1.5

Decodes the game's ATRAC3plus audio and movies, and the music files of battle music mods. GNU Lesser General Public
License, version 2.1 or later: `FFmpeg-COPYING.LGPLv2.1.txt`, with the source and configuration also in
`FFmpeg-SOURCE.txt`. It contains only FFmpeg's LGPL parts. <https://ffmpeg.org/>

- Libraries: `libavcodec.61.dylib`, `libavutil.59.dylib`, `libavformat.61.dylib` and `libswresample.5.dylib`
- Source: <https://ffmpeg.org/releases/ffmpeg-7.1.5.tar.xz> (SHA-256 `de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f`), not modified. The
  same archive is published beside every build of this app.
- Configured with (and `--install-name-dir=@rpath`, which only sets where the libraries expect each other):

  ```text
  ./configure --prefix=<prefix> --enable-shared --disable-static --disable-programs --disable-doc --disable-avdevice --disable-avfilter --disable-swscale --disable-network --disable-autodetect --disable-everything --enable-decoder=atrac3,atrac3p,h264,mp3float,vorbis,opus,flac,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le,pcm_u8,adpcm_thp,adpcm_thp_le --enable-demuxer=wav,mp3,ogg,flac,brstm,bfstm --enable-parser=mpegaudio,vorbis,opus,flac --disable-x86asm --disable-debug
  ```

### Vulkan loader 1.4.357.0

Finds and loads the Vulkan driver, MoltenVK. Copyright (c) 2015-2026 The Khronos Group Inc., Valve Corporation and
LunarG, Inc. Apache License 2.0: `Vulkan-Loader-LICENSE.txt`.

- Library: `libvulkan.1.dylib`
- Source: <https://github.com/KhronosGroup/Vulkan-Loader/archive/refs/tags/vulkan-sdk-1.4.357.0.tar.gz> (SHA-256 `54f2537df22313768da0317dda2abdaaab7711b4081c48c869a79db343d0ae70`)

### MoltenVK 1.4.2

Vulkan on Apple's Metal. Copyright (c) 2015-2026 The Brenwill Workshop Ltd. Apache License 2.0:
`MoltenVK-LICENSE.txt`. The Khronos release build; only its Apple Silicon part is kept.

- Library: `libMoltenVK.dylib`
- Release: <https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar> (SHA-256 `f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e`)

## Font

### Noto Sans CJK JP (Noto CJK Sans 2.004)

A fallback for Japanese text: `Dissidia012.app/Contents/Resources/fonts/NotoSansCJKjp-Regular.otf`. Copyright
2014-2021 Adobe (<http://www.adobe.com/>), with Reserved Font Name 'Source'. SIL Open Font License 1.1:
`NotoSansCJK-OFL.txt`. <https://github.com/notofonts/noto-cjk>

## Not shipped

The compiler that makes the game's code is Apple's own, from the Command Line Tools on your Mac.
