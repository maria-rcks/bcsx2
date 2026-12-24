<picture>
  <source media="(prefers-color-scheme: dark)" srcset="logo/wordmark-dark.svg">
  <img src="logo/wordmark-light.svg" alt="bcsx2" height="56">
</picture>

A PlayStation 2 emulator written in [Blood](https://blood-lang.org), for Macs with Apple silicon and for Linux.

Early work. A free 2D game, SuperTux, plays from its disc with sound and controller. Commercial games haven't been tried. [DESIGN.md](DESIGN.md) says where it is going and [ORIGINS.md](ORIGINS.md) what it was written from.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/numbers-dark.svg">
  <img src="docs/numbers-light.svg" alt="Draw text: bcsx2 48 µs, Play! 262 µs, PCSX2 4.9 ms. Draw a cube: bcsx2 13 µs, Play! 224 µs, PCSX2 4.6 ms. Draw a large texture: bcsx2 97 µs, Play! 590 µs, PCSX2 4.7 ms. Copy the screen into a texture: bcsx2 219 µs, Play! 933 µs, PCSX2 3.8 ms. 3D scene on the vector unit: bcsx2 621 µs, Play! 837 µs, PCSX2 4.9 ms. Textures with palettes: Play! 257 µs, bcsx2 279 µs, PCSX2 5.0 ms. The same at double resolution: Play! 398 µs, bcsx2 1.1 ms, PCSX2 4.8 ms. A cube on Linux, without a graphics card: bcsx2 196 µs, Ether 2.2 ms, ps2emu 76 ms." width="760">
</picture>

Time for one picture of small test programs on an M2 Mac, not of games. At normal resolution bcsx2 is ahead of [Play!](https://github.com/jpd002/Play-) in 9 of 10, at double resolution in 6. [PCSX2](https://pcsx2.net) seems to spend most of its time on the programs' waiting, which bcsx2 skips, so its bars say little about how fast it draws: [all rows and how they were measured](docs/numbers.md).

It contains no BIOS and no games, and doesn't need a BIOS.

## License

[MIT](LICENSE)
