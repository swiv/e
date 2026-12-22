# e — tiny command-line expression evaluator

`e` evaluates an arithmetic expression given on the command line and prints
the result. It is a single C file with no dependencies beyond the C library.

```
$ e 2^64
18446744073709551616
$ e '3*log(pi+10!)'
19.6792902265865
$ e 700Mi/128k
5734.4
$ e -x 'and(0xdeadbeef, 0xffff)'
0xbeef
$ e -d '10*tan 35'
7.0020753820971
$ e 'mean(12.1, 11.8, 12.4); stddev(12.1, 11.8, 12.4)'
12.1
0.3
```

Features: the usual operators with correct precedence, factorial, implicit
multiplication (`2pi`), comparisons, variables and several statements per
call; hex, binary and octal input and output; size suffixes (`k M G`,
`Ki Mi Gi`); digit grouping; a degree mode; rounding, logarithm,
trigonometric, combinatorics, statistics and bit functions; a test mode and
a meaningful exit status for shell scripts. The signs π, √, ×, ÷ and − from
the Mac keyboard work too (`e 2π`, `e √2`).

## Build and install

```
make            # build e
make test       # build and run the unit tests
make install    # install e and e.1 under ~/.sw (change with PREFIX=...)
```

`e -h` lists all options, operators and functions; `man ./e.1` is the full
manual, including caveats of floating-point arithmetic.

## History

| Version | Date | Who |
|---|---|---|
| 0.02718 | 2001-07-11 | Apostolos Dimitromanolakis (apdim), the original |
| macOS patch | 2018-04-29 | macOS build fixes, `round` and `trunc` |
| Gemini revision | 2026-09-22 | revised with Google Gemini |
| 0.02718281 | 2026-11-16 | rewritten with Claude (Anthropic) |
| 0.027182818 | 2026-12-22 | bug fixes and Mac keyboard signs, with Claude |

The version number follows the digits of *e*. The git log reconstructs
each step from the original release archives; the header of `e.c` describes
every version in detail.

`EXAMPLES` is a runnable collection of examples (`sh EXAMPLES`), and
`GRAMMAR` describes the current grammar. The original README, GRAMMAR and
EXAMPLES from 2001 are in the first commit, tagged `v0.02718`; for example,
`git show v0.02718:GRAMMAR`.

Another copy of the original is at [casey/e](https://github.com/casey/e).

## License

GNU General Public License version 2, as the original (see `COPYING`).
