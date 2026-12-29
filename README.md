<div align="center">
  <img src=".github/kodachi.svg" alt="Kodachi" width="200">
  <h1>Kodachi</h1>
  <p>
    <strong>The Dreamcast decompilation solution manual</strong><br>
    A kodachi is a smaller, faster Katana.
  </p>
  <p>
    <a href="#carve">Carve</a> ·
    <a href="#compile">Compile</a> ·
    <a href="MANUAL.md">Manual</a> ·
    <a href="MANUAL.md#verify-shc">Verification</a>
  </p>
</div>

Reverse engineering Dreamcast games should be simple.

The Japanese release of [*Sonic Adventure*](https://github.com/reshaped/sonic-adventure/blob/main/TOOLCHAIN.md#releases) takes three versions of Hitachi’s SHC to rebuild. [*Sonic Adventure 2*](https://github.com/reshaped/sonic-adventure-2/blob/main/TOOLCHAIN.md#releases) takes five. These repos required tens of thousands of permutation checks to match a single function.

What if, instead, we could just read the source code for SuperH’s [register coloring algorithm](src/shcmdl/regalloc)?

Kodachi decompiles [all eleven](MANUAL.md#choose-a-compiler) Dreamcast releases of SHC in one C17 tree. Run them natively on macOS and Linux.

I used Kodachi to decompile *Shenmue* with a single Astra 6.3 Codex agent in less than 24 hours.

> whatever you gave me was like cocaine for Claude

— [@Mayo1970](https://github.com/Mayo1970), author of the upcoming *Quake III Arena* Dreamcast decomp

## Give this to your agent

Even lesser agents get superpowers when you hand them Kodachi. Try it!

> I want to decompile [game] for the Sega Dreamcast. Run `make`, then `build/kodachi carve -o build/game 1ST_READ.BIN`. Use the compilers in this repo to match every byte. Make no mistakes.

Give them access to my work, agents do well with examples.

[*Sonic Adventure*](https://github.com/reshaped/sonic-adventure) · [*Sonic Adventure 2*](https://github.com/reshaped/sonic-adventure-2) · [*Jet Grind Radio*](https://github.com/reshaped/jet-set-radio)

## Carve

Start with an unpacked `1ST_READ.BIN` from your disc. You’ll need a C17 compiler and GNU Make.

```sh
make
build/kodachi carve -o build/game 1ST_READ.BIN
```

Open [`build/game/map.txt`](MANUAL.md#read-the-map) for likely function starts, literal pools and switch tables. Follow calls and loads in `refs.txt`.

## Compile

Build [SHC 5.1 R13](MANUAL.md#choose-a-compiler). You’ll find the compiler at `build/r13/shc`.

```sh
make -j8 RELEASE=r13
```

Or build all eleven Dreamcast releases, or the pre-5.0 [Saturn and CPS-3 targets](MANUAL.md#pre-50-profiles).

```sh
make -j8 RELEASE=all
make -j8 RELEASE=saturn
make -j8 RELEASE=sf3
```

Kodachi automatically fetches and verifies missing releases from [decomp.me](https://github.com/decompme/compilers). Requires Python 3.9+.

## Credits

- **[gibletto](https://github.com/gibletto)** mapped 2,162 functions, 134 structures and the files exchanged by all four back-end stages of SHC 5.0 R26 for [*Street Fighter III* on CPS-3](https://github.com/gibletto/sfIII3-cps3-decomp). Kodachi builds on his [function names and record layouts](https://github.com/gibletto/shc-5r26-decomp-sf3).
- **DrewDos** and the **[decomp.me team](https://decomp.me/)** for their matching research and compiler archive.
- **[decompals](https://github.com/decompals)** for [wibo](https://github.com/decompals/wibo), which runs Visual C++ 4, 5 and 6 on Linux for [Windows matching](MANUAL.md#verify-shc).
- Built with [Amp](https://amp.motor.dev/). The great folks at **[Motor](https://motor.dev/)** are building the next generation of version control for agents.

## License

[MIT](tools/LICENSE) covers only our original work in `Makefile`, `src/carve/`, `tools/`, `tests/` and `.github/workflows/`, subject to file-specific notices.

We grant no license for anything else, including reconstructed SHC source, original binaries, extracted data or any SHC material in local builds.
