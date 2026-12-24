# bcsx2 in detail

A PlayStation 2 emulator written in [Blood](https://blood-lang.org), for Macs with Apple silicon and for Linux.

Early work. A free 2D game, SuperTux, plays from its disc with sound and controller. Commercial games haven't been tried. [DESIGN.md](../DESIGN.md) says where it is going and [ORIGINS.md](../ORIGINS.md) what it was written from.



Time for one picture of small test programs on an M2 Mac, not of games. At normal resolution bcsx2 is ahead of [Play!](https://github.com/jpd002/Play-) in 9 of 10, at double resolution in 6. [PCSX2](https://pcsx2.net) seems to spend most of its time on the programs' waiting, which bcsx2 skips, so its bars say little about how fast it draws: [all rows and how they were measured](numbers.md).

It contains no BIOS and no games, and doesn't need a BIOS.
