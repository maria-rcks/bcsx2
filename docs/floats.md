# The console's floats

`src/ee/float.blood` computes them for the main processor's float unit and for both vector units. The rules come from results that real consoles printed: `ee_fpu` and `vu/lower/efu` of ps2autotests, and 19 products and 5 quotients that were measured on a console and published ([issue 197](https://github.com/libretro/parallel-ps2/issues/197), only its numbers were read).

## Multiplying

The product isn't always the exact one cut off. About 1 in 700 random products is one too small in its last bit, never more, and the order of the operands matters.

- The second operand is recoded into 13 digits from -2 to 2 (radix-4 Booth). Each digit gives one row, and a negative row is written as its complement plus 1.
- Rows without carry chains (3 to 2) bring the 13 rows and the word with the added ones down to two numbers.
- The last adder starts at bit 16. The carry that the low 16 bits would have given it is lost.

The tree has these levels, counted from row 0: `0 (1 2 3) (4 5 6) (7 8 9) (10 11 12) ones`, then `(...) (...) (...) ones`, then `(...) (...) ones`, then `0 (...) ones`, `0 (...)`, `(...)`. It gives all 94 results that show anything about it: 31 products, 16 sines, 48 arctangents and 16 powers of e, some of which are the same.

**Not certain:** 21 of the regular trees that were tried fit too. They fall into four groups, and two groups differ in at most 6 of 10,000 products. More products from a console would decide it.

A cut can only show when bits 16 to 22 of the product are all zero, so all others take the short way.

## Adding

The larger number keeps one more bit than fits, the smaller one is shifted and cut to that, and the result is cut.
