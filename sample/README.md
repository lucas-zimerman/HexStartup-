# Sample images

Ready-made inputs for trying HexStartup, in both supported formats:

| File                          | Size    | Lump          |
|-------------------------------|---------|---------------|
| `startup.png` / `startup.ppm` | 640x480 | `STARTUP.DAT` |
| `notch.png` / `notch.ppm`     | 16x23   | `NOTCH.DAT`   |
| `gradient.png`                | 640x480 | `STARTUP.DAT`, thousands of colors reduced to 16 |

The startup image uses exactly 16 colors, and the notch only uses colors from that palette (HexStartup indexes every
lump with the startup palette). All palette values are multiples of 4, so nothing is lost in the 6-bit VGA palette.

```sh
HexStartup sample/startup.png sample/notch.png
HexStartup sample/startup.ppm sample/notch.ppm
```

`tests/test_conversion.cpp` (command line mode) and `tests/test_interactive.cpp` (interactive mode), both run with
`ctest`, convert both sets, decode the resulting `STARTUP.DAT` and `NOTCH.DAT` and check every pixel against these
images, so regenerated images must keep those rules.

`gradient.png` is a smooth sunset with far more than 16 colors, for the color reduction and the DITHER picker
(`tests/test_quantize.cpp`, `tests/test_convert_files.cpp`):

```sh
HexStartup --show-editor sample/gradient.png sample/notch.png
HexStartup --dither=ordered sample/gradient.png
```

To regenerate them (needs Pillow): `python3 sample/generate.py`.
