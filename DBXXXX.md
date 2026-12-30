# DB48X on DBxxxx boards and the Casio 50-key keyboard

This branch (`dbx`) of [daisy212/db48x](https://github.com/daisy212/db48x)
is DB48X running on calculators that are not SwissMicros machines:

* **DBxxxx boards**: home-made STM32U5 boards (SEGGER embOS, emFile),
  in a Casio Graph 75 / 85 case, with a larger screen;
* **Casio fx-CG50 / Graph 90+E**: DB48X as a Casio add-in (`DB50X.g3a`);
* **Qt simulators** of these machines, with the Casio 50-key keyboard.

All of them share the DB48X core in `src/`. Each machine supplies the same
small platform interface (display, keyboard, files, time, power), so that a
change in the core works everywhere. The 50-key keyboard layout is the one of
the Casio Graph 75, 85 and 90 (`KBD_CASIO_50`).


## Building in WSL Ubuntu

The simulators and the fx-CG50 add-in are built in one WSL Ubuntu 24.04
(Windows 11, WSLg shows the windows and plays the sound), from one clone of
this branch. The STM32 boards are built on Windows with SEGGER Embedded
Studio (`db48x_ses` tree, see [dbxxxx/README.md](dbxxxx/README.md)).

### WSL Ubuntu 24.04

In PowerShell:

```
wsl --install Ubuntu-24.04                  # first Ubuntu 24.04 instance
wsl --install Ubuntu-24.04 --name db48x     # or a new, separate instance
```

Choose a user name and a password when asked, then open it with
`wsl -d Ubuntu-24.04` (or `wsl -d db48x`) and update it:

```
sudo apt update && sudo apt upgrade
```

### Repository

Work in the Linux file system (`~`): builds are much slower in `/mnt/d`.

```
cd ~
git clone -b dbx https://github.com/daisy212/db48x.git db48x_ref
cd db48x_ref
git submodule update --init --recursive recorder
```

With a Windows copy of the repository for SEGGER Embedded Studio
(`D:\db48x_ref`), clone that copy instead (`git clone /mnt/d/db48x_ref`)
and exchange commits with `git pull` / `git push`.

### Simulators

Tools (Qt 6, FreeType):

```
sudo apt install make g++ git rsync pkg-config libfreetype-dev \
                 qt6-base-dev qt6-multimedia-dev
```

Build, in `~/db48x_ref`:

```
make sim50casio
./db50c-casio
```

| Target | Executable | Screen |
|---|---|---|
| `make sim50` | `db50c` | 536 × 336, monochrome (Sharp memory LCD) |
| `make sim50casio` | `db50c-casio` | 396 × 224, colour (fx-CG50) |
| `make sim50vs` | `db50c-vs` | 640 × 360, colour |
| `make sim50vga` | `db50c-vga` | 640 × 480, colour |

`make sims50` builds all four. Each one has its own build directory, so they
can live side by side. The build also generates the help of the 50-key
keyboard, `help/db50x.md` and its index `help/db50x.idx`, and the font files
`fonts/dbf/Fog15.dbf` ... `Fog50.dbf`, `Fog54.dbf` (`make dbf` alone makes
only these).

At its first start, a simulator copies `config/`, `fonts/`, `help/`,
`library/` and `state/` into its data folder, `~/.local/share/DB48X/DB48X/`,
and starts from the demo state, `state/Demo.48S`, as the calculator does
(see [Installing](#installing)). The state is
saved to that file when the simulator quits. `./db50c-casio -I` copies the
files again. It overwrites them, except the files that already exist in
`state/` and the existing `*.cfg` files; `data/` is never changed.
`config/keymap50.cfg` goes back to its initial content, `config/db50x.50k`.
The keymap `config/db50x.50k` is also updated without `-I`, see
[Keymap file](#keymap-file).

`make sim50` ... `make sims50` also copy the help, `db50x.md` and its index
`db50x.idx`, into that data folder when it exists, and into
`ftp_dir/help/` of the repository of the STM32 boards when it is found
(`DBX_SES`, by default `/mnt/d/db48x_ses`).

The `Calculator` menu of `sim50vga` exchanges files with a DBxxxx board
connected by USB, through its FTP server (192.168.137.2, or the address given
by the environment variable `DB50X_FTP`):

* `Test connection`: list `/state`;
* `Synchronize keyboards`: while it is checked, each key pressed in the
  simulator or on the calculator acts on both. The title of the window shows
  the name of the calculator. Only the keys are exchanged: start from the same
  state on both sides (`Simulator to calculator`, then `StLoad` on the
  calculator). The messages, on TCP port 4850, are described in
  `sim/sim-link.h`;
* `Simulator to calculator`: send `/state` and `/config`;
* `Calculator to simulator`: receive `/state` and `/data`, then reload the
  state;
* `Init Calc`: make `/config`, `/fonts`, `/help` and `/library` the same as in
  the `casio/` folder of this repository (updated by `make db50x-casio`).
  The state of `casio/state/` and `state.cfg`, which selects it, are copied
  too. The other states, `/data` and the other existing `*.cfg` files are not
  changed, except `config/keymap50.cfg`, set to `config/db50x.50k`;
* `Init Simulator`: same as the option `-I`, then start from the original demo
  state. The current state is saved before.

The files replaced are first copied to the `backup/` folder of the
simulator, except `/fonts`, `/help` and `/library`, which are only copied
when `Init Calc` deletes a file that is not in `casio/`. Under WSL,
the menu needs `curl.exe`, the one of Windows.

### fx-CG50 tools (fxSDK, gint)

The fxSDK, the SuperH compiler and gint are installed with GiteaPC, from
the [Planète Casio forge](https://git.planet-casio.com/Lephenixnoir/GiteaPC).
GCC is compiled from its sources: count about 30 minutes.

```
sudo apt install curl git python3 build-essential cmake pkg-config patch \
                 wget python3-pil libusb-1.0-0-dev libsdl2-dev \
                 libudisks2-dev libglib2.0-dev libpng-dev \
                 libgmp-dev libmpfr-dev libmpc-dev libfreetype-dev
curl "https://git.planet-casio.com/Lephenixnoir/GiteaPC/raw/branch/master/install.sh" \
     -o /tmp/giteapc-install.sh
bash /tmp/giteapc-install.sh
```

Accept the change of `PATH`, close the terminal and open a new one, then:

```
giteapc install Lephenixnoir/fxsdk Lephenixnoir/sh-elf-binutils Lephenixnoir/sh-elf-gcc
giteapc install Lephenixnoir/OpenLibm Vhex-Kernel-Core/fxlibc
giteapc install Lephenixnoir/sh-elf-gcc
giteapc install Lephenixnoir/gint
```

`sh-elf-gcc` is installed twice: the first time without the C++ library,
which needs the C library (fxlibc) of the second line.

### fx-CG50 add-in

```
cd ~/db48x_ref/dbxxxx/cg50
fxsdk build-cg                  # -> DB50X.g3a
```

The ROM fonts are generated in `build-cg/fonts` (`dbxxxx/fonts.mk`).
With VS Code on Windows, open
`dbxxxx/cg50/cg50.code-workspace` and build with Ctrl+Shift+B (see
[dbxxxx/cg50/README.md](dbxxxx/cg50/README.md)).

### Files for the calculator

`casio/` holds all the files of the calculator, ready to copy (see
[Installing](#installing)). After a change, rebuild them all and commit
`casio/`:

```
cd ~/db48x_ref
make db50x-casio                # help, font files, DB50X.g3a -> casio/
```

`make db50x-casio CASIO_OUT=/mnt/d/DB50X` writes them to another folder
instead. Do not use the calculator drive itself: its `state/` would be
replaced.

### Updating from DB48X

The DB48X changes come from [c3d/db48x](https://github.com/c3d/db48x):

```
git remote add upstream https://github.com/c3d/db48x.git      # once
git fetch upstream
git merge upstream/dev
```

Then rebuild the simulators and the add-in. Partie 2
(`dbxxxx/part2/`) is a modified copy of some DB48X files: port their
changes by hand, as shown by
`git diff <old> <new> -- src/dmcp/main.cc src/dmcp/sysmenu.cc src/file.cc sim/dmcp.cpp`.


## Keyboard

<img src="sim/graph_75.png" alt="DB50X keyboard of the fx-CG50 / Graph 90+E" width="420">

The DB50X functions of the 50-key Casio keyboard (fx-CG50 / Graph 90+E, and
the DBxxxx boards in a Graph 75 / 85 case). On each key is its direct
function; above it are printed:

* in **yellow** (left), the function with **Shift**;
* in **blue**, the function with **Shift2**. On the keys of rows F to I (7 to
  EVAL), the blue character at the right of the letter is typed with Shift2 in
  alpha mode only. [F4] and [F5] have no letter: `Undo` and `CLR` do not need
  alpha mode;
* in **white**, the letter in **alpha** mode. Around the arrows, the white
  labels are not letters but direct functions, without shift:
  `MENU` (◀, the last menu), `STACK` (▲), `EDIT` (▼) and `CHAR` (▶).

Menus are in capitals (`LIST`, `PLOT`), functions are not (`Undo`, `LstX`).

The image is [`sim/graph_75.png`](sim/graph_75.png), the keyboard of the
50-key simulators; [`sim/graph_75.svg`](sim/graph_75.svg) is its source.

### Keys and menus

Keys are named by row and column, as on the image: row A is F1 to F6, row B
starts with SHIFT, row C with ALPHA, and so on down to row I (0, ., ×10ˣ,
(−), EXE).

* **[B2] Shift: Modes.** The Modes menu replaces the DMCP Settings with
  **DBxxxx**, **StatusBar** and **State**, and includes **UI**.

  <img src="keyb_50/menu-modes.png" alt="Modes menu" width="640">

  The menu screenshots are those of a screen 640 pixels wide (VGA simulator,
  `db50c-vga`), except DBxxxx (fx-CG50, 396 pixels).

  | Key | Function |
  |---|---|
  | Display, Seps, Math, User | as in DB48X: number display, separators, math modes, user mode |
  | UI | user interface: fonts, menus, editor, `Speed` (menu label scroll, at the end) |
  | StatusBar | contents of the status bar (header) |
  | About, Beep, Flash, Reset | About screen, beep and screen flash, reset the modes |
  | DBxxxx | settings of the machine (below) |
  | State | state files (below) |

  **DBxxxx** (fx-CG50):

  <img src="keyb_50/menu-dbxxxx.png" alt="DBxxxx menu" width="396">

  | Key | Function |
  |---|---|
  | Poff | power-off time, in seconds |
  | BL | backlight level (Casio levels 1 to 5) |
  | BL s | time before the backlight dims, in seconds |
  | TZ | time zone (city) |
  | →Time, →Date | set the time and the date |
  | Voltage, USB?, Low? | battery voltage, USB powered, low battery |
  | NiMH | NiMH batteries instead of alkaline (battery gauge and low level) |
  | FCPU | `n FCPU`, n = 1 … 5: CPU clock, the Ptune / Ftune levels of gint, the label shows the CPU frequency (below) |
  | SwEXE | EXE and AC/ON swapped: EXE becomes ENTER, AC/ON becomes EXE; with Shift or Shift2, both keys keep their printed functions |

  | FCPU | CPU | Bus | |
  |---|---|---|---|
  | 1 | 116 MHz | 58 MHz | OS clock (default) |
  | 2 | 58 MHz | 29 MHz | fx-CG10/20 speed |
  | 3 | 94 MHz | 47 MHz | |
  | 4 | 232 MHz | 58 MHz | fastest CPU |
  | 5 | 189 MHz | 94 MHz | fastest bus: fastest DB50X |

  The OS clock registers are saved when the add-in starts and restored
  exactly for FCPU 1, before the OS menu, power off and exit: the OS and
  the other add-ins always find their own clock. Overclocking increases the
  battery consumption.

  **State**:

  <img src="keyb_50/menu-state.png" alt="State menu" width="640">

  | Key | Function |
  |---|---|
  | StSetName | `"Name" StSetName`: name of the state used by the next saves |
  | StSave | save the state under the current name |
  | StSaveUpV | save, then save again under the next version (`StateV1` → `StateV2`) |
  | StList | list of the states of `/state`, sorted |
  | Get | pick a name in the `StList` result |
  | StLoad, StMerge | load a state, merge a state into the current one |
  | StClean, StDelete | start again from a clean state, delete a state file |

  **StatusBar**:

  <img src="keyb_50/menu-statusbar.png" alt="StatusBar menu" width="640">

  | Key | Function |
  |---|---|
  | ShowDate, DayWeek, MonthName | date, day of the week, month name |
  | ShowTime, Seconds, 24h | time, seconds, 24-hour clock |
  | Date Sep | date separator: space, `-`, `.` or `/` |
  | FirstYear, FirstMonth | date order |
  | Volt | battery voltage (not shown on small screens) |

  Fonts are chosen in UI: numbers 0 to 12 are the DB48X fonts, 15 to 50 (and
  54) give the font height in pixels, see [Font numbers](#font-numbers).

* **[B2] Shift2: MainMenu.**
* **[B4] Shift: Casio**, back to the Casio world (the main menu of the OS):
  Shift, then Shift2, one after the other; the state is saved first.
* **[B3] VARS**, with two related functions: `UpDirectory` (Shift) and
  `DirectoryPath` (Shift2).
* **[B5] ◀ LastMenu**, still available with Shift while editing (the key then
  moves the cursor).
* **[B6] ▲**: interactive stack, or cursor up while editing. Shift and Shift2
  both open the history of the editor (`Hist`, in blue on the image).
* **[C4] EXIT**: `Off` (Shift) and `SaveState` (Shift2) are still available.
* **[C5] ▼**: edit the object on level 1 of the stack, or cursor down while
  editing. Shift opens the Edit menu.
* **[C6] ▶ CharactersMenu**, available with Shift while editing.
* **[C2] Shift2: IOMenu.** File commands on the `/data` tree of the file system
  (`"name" STO` / `RCL`).

  <img src="keyb_50/menu-io.png" alt="IO menu" width="640">

  | Key | Function |
  |---|---|
  | Pwd, Cd, Cd.. | current directory, change directory, parent directory |
  | Ls | list of the current directory |
  | Get | pick a name in the `Ls` result |
  | Recall | recall a file |
  | MkDir, RmDir | create, remove a directory |
  | Purge | `"name.ext" Purge`: delete a file |
  | DiskFree, DiskSize | free space and size of the file system |
  | Save | save the state |

* **[I2] Shift: FilesMenu**, the Files menu of DB48X.
* **[E4] STK**: `ListMenu` (Shift) and `MatrixMenu` (Shift2).
* **[E5] x⇄y**: Shift enters a list `{ }`, Shift2 a vector or a matrix `[ ]`,
  in alpha mode too.
* **[F4] ←**: `LastX` (Shift), the last argument of the previous command, and
  `Undo` (Shift2). While editing, Shift deletes the character on the right.
* **[F5] ENTER**: Shift enters a text `" "`. Shift2 opens the Clear menu, or
  inserts a new line while editing or in alpha mode.
* **[I5] EVAL**: evaluate the object on level 1 of the stack, or resume a halted
  program. While editing, insert a space, `=` in an equation, or `;` between
  parentheses.
  Shift: Help, or nothing while editing. Shift2: `{ }`. `« »` is in the
  Program menu ([E3]).

### Characters not printed on the keyboard

In alpha mode, Shift and Shift2 with the keys of rows D and E also type:

| Row | | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| D | Shift | Σ | ^ | √ | ∂ | σ | ▶ |
| D | Shift2 | ∏ | ∆ | ↑ | μ | θ | ' |
| E | Shift | ( | … | ⇄ | ≠ | { | π |
| E | Shift2 | → | ← | ↓ | ≤ | [ | ≥ |

### Menu keys that cycle

Each menu key cycles through two or three related menus: I found it quicker to
press the same key two or three times than Shift or Shift2 and the key. The
next step was to replace Sin, Cos and Tan with Trig, Base and Pow. Shift and
Shift2 still open the second and third menu directly.

| Key | Press 1 | Press 2 | Press 3 |
|---|---|---|---|
| [C2] Tools | ToolsMenu | MemoryMenu | |
| [C3] Catalog | Catalog | Library | |
| [D1] Trig | CircularMenu | AnglesMenu | HyperbolicMenu |
| [D2] Base | BasesMenu | NumbersMenu | FractionsMenu |
| [D3] Pow | PowersMenu | RealMenu | ComplexMenu |
| [E1] Unit | UnitsMenu | UnitsConversionsMenu | ConstantsMenu |
| [E2] Solv | SolverMenu | EquationsMenu | SolvingMenu |
| [E3] Prg | ProgramMenu | DebugMenu | MemoryMenu |
| [E4] Stk | StackMenu | ListMenu | MatrixMenu |

When the menu shown is one of the cycle, the key opens the next one; from
another menu, it goes on from where the cycle was left.

### Keymap file

At start, the fx-CG50 and the DBxxxx boards with the 50-key keyboard load
the keymap `config/db50x.50k`. To use another file, write its name (for
instance `config/mykeys.50k`, without a leading `/`) in
`config/keymap50.cfg`. Without this file, `config/db50x.50k` is used. Without
a keymap file either, the keymap built into the program is used, with no error
message.

The format is the one of `db48x.48k` (DM42 keyboard):

* `@` starts a comment, up to the end of the line (except within quotes);
* each plane is a list `[ ... ]` of 44 entries, one per key, from B1 to I5
  (row A, F1 to F6, is not in the file: these keys are the menu keys); in
  `db50x.50k`, each line of a plane is one row of keys, B to I;
* 9 planes: no shift, Shift, Shift2, then the same three in alpha upper
  case and in alpha lower case;
* an entry is a command (`NumbersMenu`, `Swap`), a text (`"7"`), or
  `UINoShift` for a key without a function.

In alpha mode, the letters and characters of rows D to I come from tables
built into the program, before the keymap: in planes 3 to 8 of `db50x.50k`,
these rows are given for reference only. Rows B and C of these planes are
used: they give the commands of these keys in alpha mode.

To change a key, edit its entry in its plane. For instance, to get the
`Numbers` menu with Shift2 on [E6], replace the last entry of row E (the
fourth line) of plane 2 with `NumbersMenu`.

In this repository, `db50x.50k` is in the top-level `config/` folder:
`make db50x-casio` copies `config/` to `casio/config/` and deletes the
files that exist only there.

The 50-key simulators load the same file, `config/db50x.50k`, from their
data folder (`~/.local/share/DB48X/DB48X/`), with their own choice file
`config/keymap50.cfg` (option `-k`): all the simulators share this folder,
and `config/keymap.cfg` stays the choice of the DM42 / DM32 ones. The data
folder is filled at the first start or with `-I`. When the simulator is built
with a new `db50x.50k`, it installs it at its next start; your own changes
to the installed file are kept until then, and the replaced file is saved as
`keymap50.bak` in the data folder. To keep a personal keymap, give it another
name and select it in `config/keymap50.cfg`.

On a calculator, the keymap is not updated with the program: send the new
`db50x.50k` too, with `Simulator to calculator` or `Init Calc` for a DBxxxx
board, or by copying it to `/config`. An old keymap keeps the old functions
of the keys. It is read again at start and by `StLoad`.

## Fonts

DB48X draws text with two font families:

* **FogSans**, a proportional font, for the stack, results, editor, menus
  and help;
* **Iosevka Fixed**, a monospace font (20 and 23 pixels);
* **Terminus** 16 bold, a monospace bitmap font, for the status bar of the
  fx-CG50.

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
| `EditorFont.cc` | FogSans | 54 (DM42 builds only: not used on DBxxxx) |
| `IosevkaFixed20Font.cc`, `IosevkaFixed23Font.cc` | Iosevka Fixed | 20, 23 |
| `Ter16PropFont.cc` | Terminus 16 bold, proportional (`fonts/LICENSE_Terminus.md`) | 16 (fx-CG50 and `sim50casio` only) |
| `Uni16Font.cc` | GNU Unifont 16, emboldened, proportional (`fonts/LICENSE_Unifont.md`) | 16 (fx-CG50 and `sim50casio` only) |

`make` regenerates `HelpFont`, `ReducedFont`, `StackFont` and `EditorFont`
from `fonts/FogSans-ddd.ttf` with `tools/ttf2font`.

### Font files: `/fonts/FogNN.dbf`

Fonts compiled into the program take flash or ROM space, so only five FogSans
heights are compiled for DBxxxx. The DBxxxx boards instead load FogSans from files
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
  `DBX_FONT_RAM_KB` KB: 256 on the fx-CG50 (128 without its extra RAM)
  and on the Lcd_u5g7 and u5g9 boards, 4096 in the simulators.
* Height 20 is always loaded, because it is used by the help and the menus.
  Smaller steps of the stack font are loaded if they fit, since expressions
  shrink their font.
* If a needed file is missing, the nearest height in `/fonts` is loaded (the
  smaller one if two are equally near). The setting keeps its value: `72
  ResultFont` shows FogSans 54.
* If `/fonts` has no font at all, the nearest compiled FogSans is used
  (simulators, `DBX_FONT_ROM_FALLBACK`), else Iosevka Fixed (boards; on the
  fx-CG50, Unifont 16 below 23 pixels).
* If the font asked for makes the fonts too large for the arena, the previous
  fonts and settings are kept and an error is shown.
* `DBX_FONT_MIN_H` is the smallest height a setting may use (15 in the
  simulators).
* The file header is little endian, and is read byte by byte so that it also
  works on the big-endian SH4 of the fx-CG50.

### Font numbers

The font settings `StackFont`, `ResultFont`, `EditorFont`,
`MultilineEditorFont`, `CursorFont`, `MultilineCursorFont`, `HeaderFont`,
`MenuFont` and `HelpFont` take a font number, for instance `22 StackFont`.

Numbers 0 to 12 are the DB48X font numbers. The LIB, SKR and FREE42 fonts of
the DM42 are not available on the DBxxxx boards, so they are shown in
Iosevka Fixed of a close size:

| Number | DB48X name | Font used |
|---|---|---|
| 0 | HELP | FogSans 20 |
| 1 | REDUCED | FogSans 27 |
| 2 | STACK | FogSans 36 |
| 3 | EDITOR | FogSans 36 (same as STACK) |
| 4 | LIB28 | Iosevka Fixed 23 |
| 5 | LIB25 | Iosevka Fixed 23 |
| 6 | LIB22 | Iosevka Fixed 23 |
| 7 | LIB20 | Iosevka Fixed 20 |
| 8 | LIB18 | Iosevka Fixed 20 |
| 9 | LIB17 | Iosevka Fixed 20 |
| 10 | SKR24 | Iosevka Fixed 23 |
| 11 | SKR18 | Iosevka Fixed 20 |
| 12 | FREE42 | Iosevka Fixed 20 |

The fx-CG50 has only three fonts in the program: 7 is Terminus 16 (9 too), 10
is Unifont 16, and 4, 5, 6, 8, 11 and 12 are Iosevka Fixed 23. The characters
missing in Terminus are drawn with Unifont.

Numbers 15 to 50, and 54, are FogSans line heights in pixels, read from
`/fonts/FogNN.dbf` (`make dbf`).

Fonts compiled into the program (flash):

| Font | Size | Boards |
|---|---|---|
| FogSans 20, 24, 27, 32, 36 | 16.5, 20.3, 24.5, 31.5, 40.4 KB | boards without font files (`DBX_FONT_RAM_KB` 0: u585), simulators (when `/fonts` is empty) |
| Iosevka Fixed 23 | 18.1 KB | all |
| Iosevka Fixed 20 | 15.4 KB | all but the fx-CG50 |
| Terminus 16 | 9.2 KB | fx-CG50, `sim50casio` |
| Unifont 16 | 13.7 KB | fx-CG50, `sim50casio` |

FogSans 54 is only available as a file (`Fog54.dbf`, 82 KB).

Default settings:

| Setting | fx-CG50 (180 dpi) | 200 dpi (Lcd_u5g7, u585) | 233 dpi (u5g9) |
|---|---|---|---|
| `ResultFont` | 32 | 36 | 42 |
| `StackFont` | 28 | 36 | 42 |
| `EditorFont` | 32 | 36 | 42 |
| `MultilineEditorFont` | 28 | 36 | 42 |
| `CursorFont`, `MultilineCursorFont` | 18 | 20 | 24 |
| `MenuFont` | 18 | 20 | 24 |
| `HelpFont` | 10 (Unifont 16) | 20 | 24 |
| `HeaderFont` | 7 (Terminus 16) | 5 (Iosevka 23) | 5 (Iosevka 23) |

Other default settings of the fx-CG50 (`DBX_CASIO_DEFAULTS`):

| Setting | fx-CG50 | Other platforms |
|---|---|---|
| Menus | `SquareMenus` | `RoundedMenus` |
| Voltage in the status bar | `HideVoltage` | `ShowVoltage` |
| `TMzone` | 3 (Paris) | 5 |
| `BLTime` | 15 s | 10 s |
| `PoffTime` | 300 s | 600 s |

`HelpFont` is the text of the help. The titles follow it (1.8 and 1.35 times
higher), and the code uses the monospace font of the closest size: Iosevka
Fixed 23 from 23 pixels, Iosevka Fixed 20 below (fx-CG50: Unifont 16). On the
fx-CG50, the error messages also use Unifont 16.

Except on the fx-CG50, the default heights are the ones at 200 dpi scaled to
`DBX_LCD_DPI` (`board_cfg.h`, `src/dmcp/lcd-profile.h` for the simulators).

The fonts in use must fit together in the font memory
(`DBX_FONT_RAM_KB`, 128 KB on the fx-CG50, 256 KB on the Lcd_u5g7), with
FogSans 20 that is always loaded. A file is 11 KB (Fog15) to 82 KB (Fog54).
If a new setting does not fit, it is refused with an error message and the
previous fonts are kept.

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
board interface are kept with the STM32 boards (`dbxxxx/cg50/`), and the core comes
from this branch.

### Installing

No build is needed: the folder `casio/` of this repository holds all the
files of the calculator (made by `make db50x-casio`, see
[Files for the calculator](#files-for-the-calculator)).

Connect the calculator by USB and choose the storage (USB flash) mode: its
storage memory appears as a drive. Copy the **content** of `casio/` to the
root of that drive (the add-in must be in the root directory, not in a
folder):

| On the calculator | Contents |
|---|---|
| `DB50X.g3a` | the add-in |
| `config/` | constants, units, equations, characters, keymaps (`db50x.50k`: DB50X keyboard) |
| `fonts/` | `Fog15.dbf` ... `Fog50.dbf`, `Fog54.dbf` |
| `help/` | on-line help: `db50x.md`, its index `db50x.idx`, `img/` |
| `library/` | library of programs and examples |
| `state/` | saved states; `state.cfg` selects the demo state `Demo.48S` |
| `data/` | your own files |

The add-in starts with the state named in `state/state.cfg`, here the demo
state `/state/Demo.48S` (without this file: `/state/State1.48s`). The state
is saved to that file at power off: save it under another name to keep the
demo.

The files need about 8 MB. On a new calculator, delete the sample files of
**its** `casio` folder, `*.g3b` and `*.g3p`, to get 12.6 MB free (about
6 MB before).

The help is **`db50x`**, written for the DB50X keyboard (the 50-key Casio
layout), not `db48x` (DM42 keyboard). The index `help/db50x.idx` must match
`help/db50x.md`: copy both.

Eject the drive and wait for the calculator to finish *Updating Main Memory*.
The add-in then appears in the Casio main menu as **DB48x**.

### Upgrading

Copy again the content of `casio/`, except `state/` if you want to keep your
saved states (copy then only the new files of `state/`). Delete the files of
older versions:

* `DB48x.g3a`: the add-in of the older ports;
* `help/db48x.md` and `help/db48x.idx`: help of the DM42 keyboard, not used;
* any other copy of the add-in (for instance `DB50X-dbx.g3a`), so that only
  one DB48x entry appears in the Casio main menu;
* `prof.txt`: written by profiling test builds only;
* `fonts/Fog15.dbf` to `Fog19.dbf` and `fonts/Fog54.dbf` from before
  `make dbf`: replace them with the new ones (same method as the other
  heights);
* in your saved states, a line such as `250 BLlevel` is refused, since
  `BLlevel` now uses the Casio levels 1 to 5: see below.

A setting that cannot be restored from a state does not stop the loading. It
keeps its value, and a list on the stack tells why:

| List on the stack | Cause |
|---|---|
| `{ "Setting value out of range" BLlevel 250 1 5 }` | value, minimum and maximum |
| `{ "Setting value has the wrong type" PoffTime "abc" 120 7200 }` | value, minimum and maximum |
| `{ "Unknown setting" 'OldName' 12 }` | no such setting in this version (no value for a flag) |

### Hardware and OS

* **CPU:** SH4A, `FCPU` 1 (the clock of the Casio OS) to 5 (Ptune
  levels) in the DBxxxx menu. The RPL memory is 400 KB.
* **Display:** 396 × 224 RGB565, sent by DMA. Only the rows that changed are
  sent, at most 50 times per second.
* **Battery:** the voltage is read from the OS. The `NiMH` setting (DBxxxx
  menu) selects alkaline or NiMH levels for the gauge, the low warning and
  the power off.
* **Backlight:** `BLlevel` uses the five Casio levels. After `BLTime`
  seconds without a key, the backlight goes down to level 1.
* **Keys:**
  * Shift then Shift2 (one after the other) saves the state and opens the
    Casio main menu;
  * Shift EXIT switches the calculator off.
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

Times in milliseconds (lower is better), DB50X v3a on the fx-CG50 at the
three main FCPU levels, then the speed relative to the fx-CG50 at FCPU 1.

| Machine | Collatz | NQueens | Units | SumTest |
|---|---|---|---|---|
| Casio fx-CG50 / Graph 90+E, FCPU 1 (116 MHz, bus 58 MHz) | 14622 | 1078 | 1165 | 17896 |
| Casio fx-CG50 / Graph 90+E, FCPU 4 (232 MHz, bus 58 MHz) | 10298 | 766 | 833 | 11580 |
| Casio fx-CG50 / Graph 90+E, FCPU 5 (189 MHz, bus 94 MHz) | 8644 | 640 | 737 | 10800 |
| SwissMicros DM42, battery | 62720 | 5580 | 12710 | 62840 |
| SwissMicros DM42, USB powered | 23730 | 1280 | 3310 | 18630 |
| SwissMicros DM32, battery | 63910 | 2430 | 2180 | 44960 |
| SwissMicros DM32, USB powered | 47080 | 680 | 610 | 9450 |
| DBxxxx Lcd_u5g7 (STM32U5G7, 536 × 336 Sharp LCD) | 1882 | 254 | 249 | 5175 |
| DBxxxx u5g9 (STM32U5G9, 640 × 480 16-bit TFT, DMA2D) | 2996 | 216 | 251 | 5116 |

| Machine | Collatz | NQueens | Units | SumTest |
|---|---|---|---|---|
| fx-CG50, FCPU 1 | 1 × | 1 × | 1 × | 1 × |
| fx-CG50, FCPU 4 | 1.4 × | 1.4 × | 1.4 × | 1.5 × |
| fx-CG50, FCPU 5 | 1.7 × | 1.7 × | 1.6 × | 1.7 × |
| DM42, battery | 0.23 × | 0.19 × | 0.09 × | 0.28 × |
| DM42, USB | 0.62 × | 0.84 × | 0.35 × | 0.96 × |
| DM32, battery | 0.23 × | 0.44 × | 0.53 × | 0.40 × |
| DM32, USB | 0.31 × | 1.6 × | 1.9 × | 1.9 × |
| Lcd_u5g7 | 7.8 × | 4.2 × | 4.7 × | 3.5 × |
| u5g9 | 4.9 × | 5.0 × | 4.6 × | 3.5 × |

At FCPU 1 the fx-CG50 is 3.5 to 11 times faster than a DM42 on battery, and
already faster than a DM42 on USB in the four tests. On battery it is also
faster than a DM32 in the four tests. A DM32 on USB is faster than the
fx-CG50 at FCPU 5 on Units and SumTest, close on NQueens, and much slower
on Collatz (display). FCPU 5 beats FCPU 4 although its CPU is slower: DB48X
is limited by the bus (code in flash, objects in RAM, display). The STM32U5 boards are
3.5 to 8 times faster than the fx-CG50 at FCPU 1.


## License

Same as DB48X: see [LICENSE.txt](LICENSE.txt).
