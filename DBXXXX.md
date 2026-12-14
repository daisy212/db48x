# DB48X on DBxxxx boards and the Casio 50-key keyboard

This branch (`dbx`) of [daisy212/db48x](https://github.com/daisy212/db48x)
is DB48X running on calculators that are not SwissMicros machines:

* **DBxxxx boards**: home-made STM32U5 boards (SEGGER embOS, emFile),
  in a Casio Graph 75 / 85 case or with a larger screen;
* **Casio fx-CG50 / Graph 90+E**: DB48X as a Casio add-in (`DB50X.g3a`);
* **Qt simulators** of these machines, with the Casio 50-key keyboard.

All of them share the DB48X core in `src/`. Each machine supplies the same
small platform interface (display, keyboard, files, time, power), so that a
change in the core works everywhere. The 50-key keyboard layout is the one of
the Casio Graph 75, 85 and 90 (`KBD_CASIO_50`).


## Building the simulators

The prerequisites are those of [BUILD.md](BUILD.md): `g++` or `clang`, Qt6
(base, declarative, multimedia), FreeType and `make`. The ARM toolchain is not
needed for the simulators.

```
git clone -b dbx https://github.com/daisy212/db48x.git
cd db48x
git submodule update --init recorder
make sims50
```

| Target | Executable | Screen |
|---|---|---|
| `make sim50` | `db50c` | 536 × 336, monochrome (Sharp memory LCD) |
| `make sim50casio` | `db50c-casio` | 396 × 224, colour (fx-CG50) |
| `make sim50vs` | `db50c-vs` | 640 × 360, colour |
| `make sim50vga` | `db50c-vga` | 640 × 480, colour |

`make sims50` builds all four. Each one has its own build directory, so they
can live side by side.


## Fonts

DB48X draws text with two font families:

* **FogSans**, a proportional font, for the stack, results, editor, menus
  and help;
* **Iosevka Fixed**, a monospace font (20 and 23 pixels).

### Fonts compiled into the program

`fonts/*.cc` are fonts compiled into the program, in the db48x `sparse_font`
format:

| File | Font | Line height |
|---|---|---|
| `HelpFont.cc` | FogSans | 20 |
| `Fog24Font.cc` | FogSans | 24 |
| `ReducedFont.cc` | FogSans | 27 |
| `Fog32Font.cc` | FogSans | 32 |
| `StackFont.cc` | FogSans | 36 |
| `EditorFont.cc` | FogSans | 54 |
| `IosevkaFixed20Font.cc`, `IosevkaFixed23Font.cc` | Iosevka Fixed | 20, 23 |

`make` regenerates `HelpFont`, `ReducedFont`, `StackFont` and `EditorFont`
from `fonts/FogSans-ddd.ttf` with `tools/ttf2font`.

### Font files: `/fonts/FogNN.dbf`

Fonts compiled into the program take flash or ROM space, so only six FogSans
heights fit. The DBxxxx boards instead load FogSans from files
`/fonts/FogNN.dbf`, where NN is the line height in pixels, from 15 to 50 and
54. Any font setting can then use any of these heights.

```
make dbf          # writes fonts/dbf/Fog15.dbf ... Fog50.dbf, Fog54.dbf
```

Copy the files into `/fonts/` on the calculator. For the simulators, copy
them into the `fonts/` folder of the simulator's data directory
(`~/.local/share/DB48X/DB48X/` on Linux).

How it works (`src/dmcp/dbx_fonts.cc`):

* The fonts needed by the current settings are loaded into a RAM arena of
  `DBX_FONT_RAM_KB` KB: 128 on the fx-CG50, 256 on the Lcd_u5g7 board,
  4096 in the simulators.
* Height 20 is always loaded, because it is used by the help and the menus.
  Smaller steps of the stack font are loaded if they fit, since expressions
  shrink their font.
* If a needed file is missing, invalid or too large for the arena, the
  previous fonts and settings are kept and an error is shown.
* With `DBX_FONT_ROM_FALLBACK` (simulators), a missing file is replaced by
  the compiled font of the same height, if there is one (20, 24, 27, 32, 36,
  54).
* `DBX_FONT_MIN_H` is the smallest height a setting may use (15 in the
  simulators).
* The file header is little endian, and is read byte by byte so that it also
  works on the big-endian SH4 of the fx-CG50.

### Font numbers

The font settings (`StackFont`, `ResultFont`, `EditorFont`,
`MultilineEditorFont`, `CursorFont`, `MultilineCursorFont`, `HeaderFont`,
`MenuFont`) take a font number, for instance `22 StackFont`:

| Number | Font |
|---|---|
| 0 … 12 | the DB48X font numbers: 0 help (20), 1 reduced (27), 2 stack (36), 3 editor (54), 4 … 12 the LIB / SKR / FREE42 fonts, shown in Iosevka Fixed 20 or 23 |
| 13, 14 | FogSans 32 and 24 |
| 15 … 50, 54 | FogSans of that line height, from `/fonts/FogNN.dbf` |

File format (16-byte header, then the font):

| Offset | Size | Contents |
|---|---|---|
| 0 | 4 | magic `DBXF` |
| 4 | 1 | version (1) |
| 5 | 1 | line height (pixels) |
| 6 | 2 | reserved (0) |
| 8 | 4 | size N of the font object |
| 12 | 4 | CRC32 (zlib) of the font object |
| 16 | N | db48x `sparse_font` object; its first two bytes are 0, the loader writes the object type there |

`tools/dbf/mkdbf.py` renders each height with `ttf2font`. Its parameters are
listed in `PARAMS`:

* size `-s` ≈ 0.875 × NN;
* `-S` adjusted to get exactly NN pixels;
* `-y` chosen so that the bottom of `g` is on the last row, so descenders are
  not cut.

`--search` finds the parameters for a new height (see `tools/dbf/README.md`).
Sizes range from 11 KB (Fog15) to 82 KB (Fog54).


## Casio fx-CG50 / Graph 90+E

DB48X runs as an add-in, [`casio/DB50X.g3a`](casio/DB50X.g3a), built with
fxSDK / gint. It is a DBxxxx board like the others: the board code and the
board interface are kept with the STM32 boards (`cg50/`), and the core comes
from this branch.

### Installing

Connect the calculator by USB and choose the storage (USB flash) mode: its
storage memory appears as a drive. Copy to the root of that drive (the add-in
must be in the root directory, not in a folder):

| On the calculator | From this repository | Contents |
|---|---|---|
| `DB50X.g3a` | `casio/DB50X.g3a` | the add-in |
| `config/` | `config/` | constants, units, equations, characters, keymaps |
| `fonts/` | `fonts/dbf/` (after `make dbf`) | `Fog15.dbf` ... `Fog50.dbf`, `Fog54.dbf` |
| `help/` | `help/db50x.md`, `help/db50x.idx`, `help/img/` | on-line help |
| `library/` | `library/` | library of programs and examples |
| `state/` | `state/` (optional) | saved states |

The help is **`db50x`**, written for the DB50X keyboard (the 50-key Casio
layout), not `db48x` (DM42 keyboard). `help/db50x.idx` is the index of the
help file, generated by `make` (for instance `make sim50casio`) next to
`help/db50x.md`. Copy both: the index must match the help file.

`data/` (optional) holds your own files.

Eject the drive and wait for the calculator to finish *Updating Main Memory*.
The add-in then appears in the Casio main menu as **DB48x**.

### Upgrading

Replace `DB50X.g3a`, then delete the files of older versions:

* `DB48x.g3a`: the add-in of the older ports;
* `help/db48x.md` and `help/db48x.idx`: help of the DM42 keyboard, not used;
* any other copy of the add-in (for instance `DB50X-dbx.g3a`), so that only
  one DB48x entry appears in the Casio main menu;
* `prof.txt`: written by profiling test builds only;
* `fonts/Fog15.dbf` to `Fog19.dbf` and `fonts/Fog54.dbf` from before
  `make dbf`: replace them with the new ones (same method as the other
  heights);
* in your saved states, change a line such as `250 BLlevel` to a value from
  1 to 5 (`BLlevel` now uses the Casio levels); otherwise loading the state
  stops at that line.

* **CPU:** SH4A at the clock set by the Casio OS (not overclocked).
  The RPL memory is about 200 KB.
* **Display:** 396 × 224 RGB565, sent by DMA. Only the rows that changed are
  sent, at most 50 times per second.
* **Battery:** the voltage is read from the OS. The `NiMH` setting (DBxxxx
  menu) selects alkaline or NiMH levels for the gauge, the low warning and
  the power off.
* **Backlight:** `BLlevel` uses the five Casio levels. After `BLTime`
  seconds without a key, the backlight goes down to level 1.
* **Keys:**
  * SHIFT + MENU saves the state and opens the Casio main menu;
  * SHIFT + AC/ON switches the calculator off.
* **Files:** state, fonts, help and library are read from and written to the
  calculator's storage memory, in the same folders as on the STM32 boards.


## Performance

The four benchmarks are DB48X programs of the library, in `library/` and
`library/Demo/`. Each one runs its code under `TEVAL`, which shows the
execution time:

| Benchmark | File | What it does |
|---|---|---|
| Collatz | `CollatzBenchmark.48s` | `989345275647 ⓁCollatzConjecture`: the Collatz sequence of 989345275647 (library entry `CollatzConjecture`). The current number is shown at each step, so it is mostly display |
| NQueens | `NQueens.48s` | the 8 queens problem, the User RPL program of the [HP Museum article 700](https://www.hpmuseum.org/cgi-sys/cgiwrap/hpmuseum/articles.cgi?read=700) |
| Units | `UnitsBenchmark.48s` | 26 unit conversions in a loop: `i 1_m/s * 1_km/yr convert` for i = 0 … 25 |
| SumTest | `SumTestWithFunction.48s` | Σ of `cbrt(exp(sin(atan(x))))` for x = 1 … 1000, in radians ([HP Museum forum thread 9750](https://www.hpmuseum.org/forum/thread-9750.html)) |

Times in milliseconds (lower is better), then the speed relative to the
fx-CG50.

| Machine | Collatz | NQueens | Units | SumTest |
|---|---|---|---|---|
| Casio fx-CG50 / Graph 90+E (SH4A) | 14510 | 1190 | 1320 | 21200 |
| SwissMicros DM42, battery | 62720 | 5580 | 12710 | 62840 |
| SwissMicros DM42, USB powered | 23730 | 1280 | 3310 | 18630 |
| DBxxxx Lcd_u5g7 (STM32U5G7, 536 × 336 Sharp LCD) | 1882 | 254 | 249 | 5175 |
| DBxxxx u5g9 (STM32U5G9, 640 × 480 16-bit TFT, DMA2D) | 2996 | 216 | 251 | 5116 |

| Machine | Collatz | NQueens | Units | SumTest |
|---|---|---|---|---|
| Casio fx-CG50 | 1 × | 1 × | 1 × | 1 × |
| DM42, battery | 0.23 × | 0.21 × | 0.10 × | 0.34 × |
| DM42, USB | 0.61 × | 0.93 × | 0.40 × | 1.14 × |
| Lcd_u5g7 | 7.7 × | 4.7 × | 5.3 × | 4.1 × |
| u5g9 | 4.8 × | 5.5 × | 5.3 × | 4.1 × |

The fx-CG50 is several times faster than a DM42 on battery. The STM32U5
boards are 4 to 8 times faster than the fx-CG50.


## License

Same as DB48X: see [LICENSE.txt](LICENSE.txt).
