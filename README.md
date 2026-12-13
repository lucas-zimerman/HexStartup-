# HexStartup-



<img width="1026" height="651" alt="image" src="https://github.com/user-attachments/assets/c1efb867-1553-4a66-8f35-ce06f3b9aeac" />


A tool for making with custom 16 colors palette the startup,notch and netnotch lumps.
MORE INFO HERE: https://forum.zdoom.org/viewtopic.php?f=44&t=56556

## Building

HexStartup uses the [MT2D](https://github.com/lucas-zimerman/MT2D) engine (4.1.0), included as a git submodule in
`external/MT2D`, and libpng. libpng 1.6.59 and zlib 1.4 are also included as submodules in `external/libpng` and
`external/zlib`; they are only built when no system libpng is found.

```sh
git clone --recursive https://github.com/lucas-zimerman/HexStartup-.git
# or, in an existing clone:
git submodule update --init

cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure   # converts sample/ and checks the generated lumps
```

Dependencies:

- **Linux / macOS**: ncursesw, and libpng if available (e.g. `sudo apt install libpng-dev libncurses-dev`).
- **Windows (MSVC)**: libpng is taken from the system/vcpkg when found, otherwise libpng and zlib are built from the
  submodules.
- `-DHEXSTARTUP_BUNDLED_PNG=ON` always builds libpng and zlib from the submodules, even when a system libpng exists.
- **SDL backend** (optional, a window instead of the terminal): `cmake -S . -B build -DMT2D_SDL=ON`, needs SDL2 and SDL2_image.

## Usage

```sh
HexStartup                                                    # interactive: asks for the image files, then converts them
HexStartup startup.png notch.png netnotch.ppm                 # converts them and closes
HexStartup --show-editor startup.png notch.png netnotch.ppm   # converts them, then opens the editor
HexStartup --dither=fs photo.png notch.png                    # a TITLE with more than 16 colors: none, ordered or fs
HexStartup --help                                             # usage and the image formats this build reads (also -h, -?, /?)
```

Images can be `.png` or `.ppm` (P6). Other formats are handed to MT2D's sprite loader, so
an SDL build (`-DMT2D_SDL=ON`) also reads whatever SDL_image supports (BMP, GIF, JPG, TGA, ...). The terminal, Sixel
and MS-DOS builds only read `.png` and `.ppm`. The size picks the lump:
640x480 -> `STARTUP.DAT`, 16x23 -> `NOTCH.DAT`, 4x16 -> `NETNOTCH.DAT`. When several files are passed, the palette of
the 640x480 image is used for all of them, whatever their order. A NOTCH or NETNOTCH color that is not in the palette of
a TITLE with 16 colors or fewer is replaced by the nearest one, with a warning.

Ready-made images to try it with are in [`sample/`](sample/).

## More than 16 colors

Hexen draws the startup screen with 16 colors. A TITLE image with 16 colors or fewer keeps them exactly. One with more
gets a 16 color palette chosen from it (median cut, then k-means, on the 6 bit colors Hexen stores, with the NOTCH and
NETNOTCH colors weighted in since they share the palette), and its pixels are mapped to it in one of three ways:

| Mode | `--dither=` | |
| --- | --- | --- |
| FLOYD | `fs` | Floyd-Steinberg error diffusion. Settings: serpentine (every other row right to left), error strength 50-100% (80%) |
| ORDERED | `ordered` | Bayer matrix. Settings: matrix 2x2, 4x4 or 8x8 (4x4), amount 10-100% (60%) |
| NONE | `none` | the nearest color |

The NOTCH and NETNOTCH are always mapped to the nearest colors. In interactive mode and with `--show-editor` the
**DITHER picker** opens before the editor, on the builds that draw images: it shows the TITLE with the chosen palette,
and the palette can be changed there before the image is mapped.

| Key | |
| --- | --- |
| TAB | next mode |
| Up / Down | pick a setting |
| Left / Right | change it |
| 0-9, A-F | pick a palette color |
| X | change its RGB (0-63): its pixels show the new color at once, the image is mapped again when you press ENTER |
| R | put back the palette that was computed |
| O | the original image (SDL only) |
| I J K L | move the view |
| + / - | zoom in / out |
| H | help |
| ENTER | use these settings and palette and go on |
| ESC | cancel: nothing is written |

`--dither=` skips the picker. Without it the command line uses `fs` when the editor does not open, so scripts never wait
for a key.

## Editor

After converting in interactive mode (or with `--show-editor` on the command line), HexStartup opens the editor (interactive mode asks first) when the build can draw images (SDL window, Sixel terminal or
MS-DOS VGA) and a 640x480 STARTUP image was given. The TITLE, NOTCH and NETNOTCH views edit their images pixel by
pixel. PREVIEW shows the STARTUP screen with the notches filling in, like Hexen does. H shows the keys:

| Key | |
| --- | --- |
| Arrows | move the cursor (PREVIEW: move the view) |
| Z | arrows move 1 or 10 pixels |
| SPACE | paint the pixel with the current color |
| 0-9, A-F | pick the current color |
| P | take the color of the pixel |
| X | change the RGB of the current color (0-63, as Hexen stores it) |
| + / - | zoom in / out |
| TAB | next view |
| S | save the lumps |
| ESC | leave the editor |

The SDL build draws its text with `msdos_fnt.png`, copied next to the executable by the build.

## Web

The browser version runs the same C++ code, built with Emscripten, and is published on GitHub Pages by
[`.github/workflows/pages.yml`](.github/workflows/pages.yml) on every push to `master` (Settings > Pages > Source:
"GitHub Actions"). Pick the TITLE image (640x480, required) and the NOTCH image (16x23, optional), press play on the
frame and the editor opens. Leaving it (ESC) downloads `hexstartup-lumps.zip` with the `.DAT` files. Nothing is
uploaded: the images stay in the page.

```sh
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
python3 -m http.server 8000 --directory build-web/web   # then open http://localhost:8000
```

The page is [`web/shell.html`](web/shell.html). It writes the chosen images into the browser's file system and runs
`main()` with `--show-editor`, like the command line. The editor waits for keys in blocking loops, so the build uses
ASYNCIFY and [`src/Web.cpp`](src/Web.cpp) lets the browser take its turn while a loop waits.

## Updating MT2D

```sh
git -C external/MT2D fetch --tags
git -C external/MT2D checkout <tag>
git add external/MT2D
```
