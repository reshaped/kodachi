# The Kodachi manual

[Read the map](#read-the-map) · [Choose a compiler](#choose-a-compiler) · [Find the first difference](#find-the-first-difference) · [Verify SHC](#verify-shc)

## Read the map

[Carve](README.md#carve) takes an unpacked little-endian SH-4 or big-endian SH-2 image up to 32 MiB. The default load address is `8c010000`, or `06004000` with `--sh2`. For an overlay, set `--base` to the address of its first byte in RAM. Repeat `--entry` for each function you know.

```sh
build/kodachi carve --base 8c800000 --entry 8c800120 -o build/overlay overlay.bin
build/kodachi carve --sh2 -o build/saturn 0.BIN
```

`--base` and `--entry` take even 32-bit hexadecimal addresses. The exclusive end of the image (`base + size`) must also fit in 32 bits. Carve rejects an entry if it cannot decode the instruction or its required delay slot. Each range includes its start and excludes its end. Omit `-o` to print the map or give it a new directory for all four reports.

Subtract the load address from an address in `map.txt` to get its file offset. Targets in `refs.txt` can use another RAM alias. With `--base 8c800000`, `0x0c800120`, `0x8c800120` and `0xac800120` all name offset `0x120`. With the default SH-2 base, `0x06004120` and `0x26004120` both name offset `0x120`.

| File | What to look for |
|---|---|
| `map.txt` | Column four groups each function’s code, literals and switch tables. A shared literal has one owner. Check `refs.txt` for other loads. |
| `refs.txt` | Follow loads, calls, branches and pointers. A register in the target column means the destination is unresolved. |
| `symbols.txt` | `fun_` marks a possible function entry. `dat_` marks a reference into unknown bytes. |
| `splits.txt` | A `P` range groups code with its pools. Adjacent ranges may belong to one source file. A `?` leaves a gap. |

The last column of `map.txt` explains each proposed entry. `entry` marks your hints, `call` a call target and `jump` a possible tail call. Check the weaker clues against `refs.txt` before naming a function. A register save (`save`), an apparent address (`pointer`) or a plausible start at the edge of a block (`boundary`) can all mislead.

If a caller leads into `unknown` or the middle of another function, try that destination as an `--entry` and compare the maps.

## Choose a compiler

Pick a release and flags for each source file. [*Sonic Adventure 2*](https://github.com/reshaped/sonic-adventure-2/blob/main/TOOLCHAIN.md#releases) uses five releases of SHC. [*Jet Grind Radio*](https://github.com/reshaped/jet-set-radio/blob/main/TOOLCHAIN.md) mixes Metrowerks and SHC. Carve leaves compiler and SDK identification to you.

| SHC version | `RELEASE` |
|---|---|
| 5.0 | `r10` `r26` `r28` `r31` `r32` |
| 5.1 | `r01` `r03` `r04` `r08` `r11` `r13` |

With `RELEASE` set, `make` fetches missing releases from [decomp.me](https://github.com/decompme/compilers/releases/tag/compilers), checks each [archive hash](config/archives.sha256) and caches the download in `orig/`. Use `RELEASE=all` to build all eleven. Plain `make` builds only Carve and works offline.

```sh
make -j8 RELEASE=r13
build/r13/shc -cpu=sh4 -endian=little -code=asmcode game.c -object=game.src
```

SHC defaults to big-endian. Use relative source paths. [SHCPRM](src/shcprm) reads a leading slash as the start of an option.

To skip downloads, set `SHC` to a local archive or directory, as in `make RELEASE=r13 SHC="$HOME/Downloads/shc-v5.1r13.tar.gz"`. Keep the `.msg` and `.off` files for diagnostics. The [importer](tools/extract.py) checks the [original files](config/SHA256SUMS) on every build and rebuilds tables under `build/<release>/` without running the originals.

All eleven releases compile C for SH-2 and SH-4. R10, R26, R31, R32 and R03 also build the [assembler](src/asmsh), [linker](src/lnk) and [S-record converter](src/cnvs). The C++ front end is outside Kodachi.

**R31 or R32?** They ship identical copies of those three tools. The compilers can differ by a single register. When [R31 frees `DR2` after a transfer](src/shcgen/expr/node_descriptor.c#L499), it forgets the value cached in `R2`. [R32 remembers it](tests/shcgen/shcgen_test.c#L186).

### Pre-5.0 profiles

`RELEASE=saturn` and `RELEASE=sf3` extend R26’s four back-end stages with pre-5.0 SH-2 code generation rules, keeping Saturn and CPS-3 rules physically separate. `saturn` pairs R26’s compiler and `cnvs` with R10’s `asmsh` and `lnk`. `sf3` builds all of them from R26.

```sh
make -j8 RELEASE=saturn
build/saturn/shc -profile=saturn -cpu=sh2 -optimize=1 -speed game.c -object=game.obj

make -j8 RELEASE=sf3
build/sf3/shc -profile=3s -cpu=sh2 -division=cpu -optimize=1 -speed game.c -object=game.obj
```

Pass `-profile=<name>` to `shc` (or set `SHC_PROFILE` when invoking stages directly). Individual rule environment variables still override the active profile. To reproduce stock R26, unset the individual rule overrides and pass `-profile=r26`.

| Target | `-profile=` | Rule set |
|---|---|---|
| `saturn` | `saturn` (default), `burning-rangers` | Sega Saturn game code (*Burning Rangers*) |
| `saturn` | `sbl601`, `bup`, `cpk`, `adx`, `ffs` | Sega Saturn libraries (SBL 6.01, BUP 1.21, Cinepak 1.20, CRI ADX, CRI FFS) |
| `sf3` | `cps3` (default), `3s` | Capcom CPS-3 (*Street Fighter III: 3rd Strike*) |
| `sf3` | `2i` | *Street Fighter III: 2nd Impact* (clears `GEN_NARROW_CONST` at `-optimize=0`) |
| `sf3` | `ng`, `ng-sound` | *Street Fighter III: New Generation* and its `SPEED_STABLE` sound units |

## Find the first difference

Compare `game.src` with the original disassembly. Start at the first instruction that differs. One extra load can move every branch and literal pool below it.

| What changed? | Where to look |
|---|---|
| A call disappeared | Check the [inliner](src/shcmdl/inliner/inline_calls.c) and [tail calls](src/shcpep/reorder/expand_tail_calls.c). |
| An expression vanished | Check [constant folding](src/shcmdl/constprop) and [common subexpression elimination](src/shcmdl/cse). |
| A different register | Follow [live ranges](src/shcmdl/regalloc/life_areas.c) and [conflicts](src/shcmdl/regalloc/clash_and_coalesce.c#L60) into graph coloring for [integer](src/shcmdl/regalloc/physreg_color_pass.c) or [floating-point](src/shcmdl/regalloc/physreg_color.c#L57) registers. |
| A different instruction or operand | Follow [template selection](src/shcgen/select/select_node_template.c#L165), the [operand matrix](src/shcgen/select/matrix_column.c) and [register requirements](src/shcgen/select/slot_registers.c). The templates themselves are in `build/r13/include/shcgen/`. |
| Instructions traded places | Check [SHCPEP’s reordering pass](src/shcpep/reorder) and [SHCASM’s SH-4 scheduler](src/shcasm/sched/superscalar_sched.c). |
| An empty delay slot | Look for a [candidate](src/shcpep/delay/find_previous_slot_candidate.c), then check [which registers it reads and writes](src/shcpep/delay/reg_masks.c). |
| A literal pool moved | [SHCPEP](src/shcpep/pool/decide_literal_pool_placement.c) reserves space. At `-op=0`, [SHCGEN](src/shcgen/io/literal_place.c) does it instead. [SHCASM](src/shcasm/relax/literal_pool.c#L311) settles the addresses. |

**To isolate a pass**, add `-extra=cnt=4` to keep the [intermediate files](tests/pipeline.py). Combine your `-extra` options in a single argument. If you already use `-extra=a=800`, change it to `-extra=a=800,cnt=4`.

Compile two variations under the same filename in separate directories. Keep the flags fixed and compare the outputs in order. In the source, [`SHC_RELEASE`](src/common/shc_release.h) selects the version. R31 is `5031` and R13 is `5113`.

| Stage | What to compare |
|---|---|
| [SHCFRT](src/shcfrt) | The parsed C tree in `.ila` |
| [SHCMDL](src/shcmdl) | The optimized tree in `.ilb` and register assignments in `.reg`. At `-op=0`, R13 can leave `.reg` empty. |
| [SHCGEN](src/shcgen) | The selected instructions in `.sua` and symbols in `.asa` |
| [SHCPEP](src/shcpep) | The reordered instructions in `.sub`. The [driver](src/shc/stage/stage_dispatch.c) skips this stage at `-op=0`. |
| [SHCASM](src/shcasm) | The assembly or the code section of the SYSROF object. The object itself carries a timestamp. |

If `.sua` and `.asa` agree and `.sub` differs, start in [SHCPEP](src/shcpep/driver/shcpep_driver.c).

For macros, SHCFRT has its [own preprocessor](src/shcfrt/preproc). Separate preprocessing runs use [SHCPREP](src/shcprep) from R26 on. [SHCTIL](src/shctil) formats diagnostics and listings.

## Verify SHC

`make test` runs offline. `make test RELEASE=r13` tests the native tools and [carves a switch they just compiled](tests/driver.py). Use `make -j8 test RELEASE=all` to test every release. If you set `SHC` on the build command, set it again here. Run `make clean` before changing the host compiler or its flags.

To verify the decompilation of SHC itself, start with ten bytes of the Windows driver. This lookup needs only Python 3.9 or later.

```sh
python3 tools/match.py r01 shc init_driver
```

The [target](config/match/shc.txt) is `shc.exe` from R01 at RVA `0x01df0`. The **recipe** that reproduces those bytes uses Visual C++ 4.1 with R03 defines. Even functions in the [same C file](src/shc/driver/driver_main.c) can take different recipes.

With `--msvc`, the checker uses the same `orig/` cache and fetches missing releases. To check just the driver offline, pass `--shc` a directory containing only `shc.exe`. Put x86 Visual C++ 4.1 under `msvc/vc41/` with `Bin/CL.EXE`, its compiler passes, DLLs and `Include/`. On Linux, put [wibo](https://github.com/decompals/wibo) on your path.

```sh
python3 tools/match.py r01 shc init_driver --msvc msvc --loader wibo
```

Drop the function name to check the program. Drop the program too to check the release. The full check needs five Visual C++ installations under `msvc/` in `vc40/`, `vc41/`, `vc42/`, `vc50/` and `vc60/`.

```sh
python3 tools/match.py all --msvc msvc --loader wibo -j 8
```

**Every mapped byte matched.** The [113 Windows programs](config/SHA256SUMS) include 103 distinct executables. The [maps](config/match) list 36,981 function entries. Some share an address. Counting each range once gives **36,805 bodies and 12,574,919 bytes**.

The [comparator](tools/match_coff.py) places each recompiled function at its original address, resolves relocations and checks every byte of x86 code. It also checks [pooled C strings](tests/test_match.py#L170) referenced by the code and any loader fixups the executable retains. The comparison excludes the Microsoft runtime, PE headers, data sections as a whole and padding between functions.
