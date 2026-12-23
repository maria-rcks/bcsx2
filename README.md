<picture>
  <source media="(prefers-color-scheme: dark)" srcset="logo/wordmark-dark.svg">
  <img src="logo/wordmark-light.svg" alt="bcsx2" height="56">
</picture>

A PlayStation 2 emulator written in [Blood](https://blood-lang.org), for Macs with Apple silicon and for Linux.

Early work. A free 2D game, SuperTux, plays from its disc with sound and controller. Commercial games haven't been tried. [DESIGN.md](DESIGN.md) says where it is going and [ORIGINS.md](ORIGINS.md) what it was written from.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/numbers-dark.svg">
  <img src="docs/numbers-light.svg" alt="Copy the screen into a texture: bcsx2 219 µs, Play! 6.9 ms. Draw a cube: bcsx2 12 µs, Play! 221 µs. Draw text: bcsx2 52 µs, Play! 242 µs. Draw a large texture: bcsx2 103 µs, Play! 599 µs. 3D scene on the vector unit: bcsx2 622 µs, Play! 883 µs. Textures with palettes: Play! 253 µs, bcsx2 290 µs. The same at double resolution: Play! 474 µs, bcsx2 1.2 ms. Size of the Mac app: bcsx2 2.5 MB, PCSX2 115 MB." width="760">
</picture>

Time for one picture of small test programs on an M2 Mac, not of games. At normal resolution bcsx2 is ahead of [Play!](https://github.com/jpd002/Play-) in 9 of 10, at double resolution in 6. PCSX2 needs a console's BIOS and isn't timed yet. [All rows](docs/numbers.md).

It contains no BIOS and no games, and doesn't need a BIOS.

## License

[MIT](LICENSE)
