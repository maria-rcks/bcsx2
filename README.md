<picture>
  <source media="(prefers-color-scheme: dark)" srcset="logo/wordmark-dark.svg">
  <img src="logo/wordmark-light.svg" alt="bcsx2" height="56">
</picture>

A PlayStation 2 emulator written in [Blood](https://blood-lang.org), for Macs with Apple silicon and for Linux. It needs no BIOS and contains none, and no games.

Early work. The first commercial 3D game plays at full speed on an M2 Mac, with a late picture now and then. Others are untested, and many will need something that is still missing: bcsx2 then says what. The free SuperTux plays too.

On a Mac, `bcsx2.app` keeps your games in a library with covers. It starts them from disc images that you made of your own discs.

## How much faster

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/numbers-dark.svg">
  <img src="docs/numbers-light.svg" alt="Draw text: bcsx2 48 µs, Play! 262 µs, PCSX2 4.9 ms. Draw a cube: bcsx2 13 µs, Play! 224 µs, PCSX2 4.6 ms. Draw a large texture: bcsx2 97 µs, Play! 590 µs, PCSX2 4.7 ms. Copy the screen into a texture: bcsx2 219 µs, Play! 933 µs, PCSX2 3.8 ms. 3D scene on the vector unit: bcsx2 621 µs, Play! 837 µs, PCSX2 4.9 ms. Textures with palettes: Play! 257 µs, bcsx2 279 µs, PCSX2 5.0 ms. The same at double resolution: Play! 398 µs, bcsx2 1.1 ms, PCSX2 4.8 ms. A cube on Linux, without a graphics card: bcsx2 196 µs, Ether 2.2 ms, ps2emu 76 ms." width="760">
</picture>

Time for one picture of small test programs on an M2 Mac, not of games. At normal resolution bcsx2 is ahead of [Play!](https://github.com/jpd002/Play-) in 9 of 10, at double resolution in 6. [PCSX2](https://pcsx2.net) seems to spend most of its time on the programs' waiting, which bcsx2 skips, so its bars say little about how fast it draws. [All numbers](docs/numbers.md)

## Build

```sh
blood build --lto full -o bcsx2     # on Linux, with Blood 0.0.22, clang and lld
./bcsx2 --window --disc game.iso
```

[docs/parts.md](docs/parts.md) says how the Mac app is made.

[In detail](docs/guide.md) · [How it works](DESIGN.md)

## License

[MIT](LICENSE)
