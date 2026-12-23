# The console's floats

`src/ee/float.blood` computes them for the main processor's float unit and for both vector units. The rules come from results that real consoles printed: `ee_fpu` and `vu/lower/efu` of ps2autotests, and from 19 products and 5 quotients that were measured on a console and published ([issue 197](https://github.com/libretro/parallel-ps2/issues/197), only its numbers were read).

## Multiplying

The product isn't always the exact one cut off. About 1 in 700 random products is one too small in its last bit, never more, and the order of the operands matters.

- The second operand is recoded into 13 digits from -2 to 2 (radix-4 Booth). Each digit gives one row, and a negative row is written as its complement plus 1.
- Rows without carry chains (3 to 2) bring the 13 rows and the word with the added ones down to two numbers.
- The last adder starts at bit 16. The carry that the low 16 bits would have given it is lost.

The tree has these levels, counted from row 0: `0 (1 2 3) (4 5 6) (7 8 9) (10 11 12) ones`, then `(...) (...) (...) ones`, then `(...) (...) ones`, then `0 (...) ones`, `0 (...)`, `(...)`. It gives all 94 results that show anything about it: 31 products, 16 sines, 48 arctangents and 16 powers of e, some of which are the same.

**Not certain:** 21 of the regular trees that were tried fit too. They fall into four groups, and two groups differ in at most 6 of 10,000 products. More products from a console would decide it.

A cut can only show when bits 16 to 22 of the product are all zero, so all others take the short way.

### Without the published numbers

Both rules were worked out again from ps2autotests alone, without the 19 products and 5 quotients of the issue.

- **Products:** the principle comes out the same, the exact tree doesn't. The recoded second operand and the lost carry are needed to explain ps2autotests, and the rule above gives all 75 of its cases. But 2,356 other functions from regular trees do so too, with the last adder starting anywhere from bit 8 to 21. The published products leave four of them. So the choice of this tree rests on those 19 numbers.
- **Quotients:** the same rule comes out, with the same three misses (41 of 44 instead of 46 of 49).

## Adding

The larger number keeps one more bit than fits, the smaller one is shifted and cut to that, and the result is cut.

## Dividing and roots

The console doesn't round quotients and roots to the nearest: they are off by up to 0.85 of the last place in either direction. A divider does that when it finds one digit of -1, 0 or 1 at a time by a glance at the rest, and never corrects the last one.

| | Digits | Gives 1 from | Gives -1 below | Right |
|---|---|---|---|---|
| Root (`f_root`) | 25 | 0 | -13/16 | all 19 different ones |
| Quotient (`f_quotient`) | 25 | 3/8 | -1/4 | 46 of 49 |

The rest is doubled before each digit. A quotient's rest is kept as a sum and its carries, and compared by its upper bits. A root's is one exact number here. Any limit from -48/64 to -54/64 gives all recorded roots, so -13/16, in the middle, is a choice and not a finding. Divisors lie from 1/2 to 1. `f_rsqrt` divides by the finished root.

**Not solved:** 1 / 0x4096cbe4, 1 / 0x410297f3 and 1 / 0x5eadbeef are one too small. They are the three lines of `vu/lower/efu` that differ. Other widths, starts, signs of the rest, limits that depend on the divisor's upper bits, a last correction, and digits picked in groups of 2 to 4 were tried and don't give all 49 either. Rounding to the nearest is right for about 38.

There is a shorter way to the same result. The digits come to the exact quotient cut off, or one more, and that is decided by the last step that could go either way. Going back from the end, with the exact quotient's lowest bit and the rest of the division: with bit 0, a rest from 3/8 on means one more. With bit 1, a rest more than 1/4 below the divisor means cut off. Otherwise the step before decides, with half the rest, or half of rest and divisor. It takes 1.8 steps on average. Only 1 in 11 divisions comes so close to a limit that the digits have to be worked out.

A root has such a way back as well, and it always decides. `vu_root_part` in `src/vu/emit.blood` uses it.

This also shows why the three are hard: 1 / 0x4096cbe4 and 1 / 0x5f1677e2 have nearly the same divisor (0.589 and 0.588) and nearly the same rest in their last step, but the console gives one more for the first and cuts off the second. So the console's choice hangs on something further back than these rules look.

The main processor divides the same way (`f_quotient`), in the interpreter and in translated code. All 360 recorded lines of its division test agree with that, and so does a quotient measured on a console that rounding to the nearest missed (0x3ecccccd / 0x40400000 = 0x3e088888). It takes roots the same way too (`f_root`). Rounding to the nearest gives 17 of the 19 recorded roots.

## The elementary functions

VU1 computes them with the same multiplier, adder and divider. These orders give what the console printed, for all 16 inputs of each:

- **Sine:** x, then the terms with x³, x⁵, x⁷ and x⁹.
- **Arctangent:** of (y - x) / (y + x). The first term has the coefficient as its first operand. 1.0 × π/4 goes in before the last of 8 terms.
- **Power of e:** 1.0 goes in before the last of 6 terms. The sum is squared twice and turned over.
