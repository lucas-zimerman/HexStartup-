# Changelog

## Unreleased

### Features

- A TITLE with more than 16 colors is now reduced to 16 instead of failing, with Floyd-Steinberg, ordered or nearest color mapping, a DITHER picker where the palette can be edited, and a `--dither=none|ordered|fs` option by @lucas-zimerman in [#33](https://github.com/lucas-zimerman/HexStartup-/pull/33)
- Run HexStartup in the browser, published on GitHub Pages by @lucas-zimerman in [#32](https://github.com/lucas-zimerman/HexStartup-/pull/32)
- Pixel editor for the converted TITLE, NOTCH and NETNOTCH images, with a preview of the STARTUP screen, on the SDL, Sixel and MS-DOS VGA builds. Interactive mode now asks for every file before converting them together, the command line closes once converted, and `--show-editor` opens the editor by @lucas-zimerman in [#28](https://github.com/lucas-zimerman/HexStartup-/pull/28) and [#31](https://github.com/lucas-zimerman/HexStartup-/pull/31)
- `-h` / `--help` shows the usage and the image formats the build reads by @lucas-zimerman in [#30](https://github.com/lucas-zimerman/HexStartup-/pull/30)
- SDL builds also read every image format SDL_image supports, such as BMP, GIF and TGA by @lucas-zimerman in [#29](https://github.com/lucas-zimerman/HexStartup-/pull/29)
- Build with CMake on Linux, macOS and Windows by @lucas-zimerman in [#10](https://github.com/lucas-zimerman/HexStartup-/pull/10)

### Fixes

- NOTCH and NETNOTCH colors that are not in the STARTUP palette now use the nearest one, with a warning by @lucas-zimerman in [#34](https://github.com/lucas-zimerman/HexStartup-/pull/34)
- Batch mode no longer reads past the end of the image list by @lucas-zimerman in [#21](https://github.com/lucas-zimerman/HexStartup-/pull/21)
- Black pixels get their own palette entry instead of being able to slip past the 16 color check with a wrong index by @lucas-zimerman in [#20](https://github.com/lucas-zimerman/HexStartup-/pull/20)
- Long file paths no longer overflow a buffer, broken PPM headers are reported, and short writes are detected by @lucas-zimerman in [#19](https://github.com/lucas-zimerman/HexStartup-/pull/19)
- Missing, invalid or truncated PNG files show an error instead of crashing by @lucas-zimerman in [#18](https://github.com/lucas-zimerman/HexStartup-/pull/18)
- Interactive mode now takes the palette from a 640x480 STARTUP image, and converting a NOTCH or NETNOTCH without one no longer crashes by @lucas-zimerman in [#15](https://github.com/lucas-zimerman/HexStartup-/pull/15)
- Use almost 100 MB less RAM when converting by @lucas-zimerman in [58eff24](https://github.com/lucas-zimerman/HexStartup-/commit/58eff24753606f14a6ead61fd355bb28005443c9)

### Dependencies

- Build libpng 1.6.59 and zlib 1.4 from submodules when there is no system libpng, replacing the prebuilt libraries by @lucas-zimerman in [#22](https://github.com/lucas-zimerman/HexStartup-/pull/22)
- Use MT2D 4.1.0 as a submodule by @lucas-zimerman in [#10](https://github.com/lucas-zimerman/HexStartup-/pull/10) and [#28](https://github.com/lucas-zimerman/HexStartup-/pull/28)

## 2.0

### Features

- PNG support by @lucas-zimerman in [25ec607](https://github.com/lucas-zimerman/HexStartup-/commit/25ec607e1188e77092f08f64ae7c6f92f44f90d7)
