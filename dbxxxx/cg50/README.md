# dbxxxx/cg50 : DB50X on the Casio fx-CG50 / Graph 90+E

Partie 1 of the DBxxxx board **DBcg50**: the `dbx_api.h` contract on gint
(fxSDK). The STM32 boards (u5g7, u5g9, u585) are SEGGER Embedded Studio
projects of the `db48x_ses` tree; they use the same `../api` and
`../part2`.

## Layout

```
src/                    DB48x core
fonts/                  TrueType sources of the ROM fonts
dbxxxx/api/             contract dbx_api.h, dbx_board.h
dbxxxx/part2/           partie 2 (main_db.cc, dmcp.cpp, sysmenu.cc...)
dbxxxx/fonts.mk         ROM fonts generated with tools/ttf2font
dbxxxx/cg50/            this folder: partie 1 of the fx-CG50
    CMakeLists.txt      fxSDK project (DB48X_DIR: another core tree)
    src/                cg_*.cc / .c, dbx_api_cg.cc, board_cfg.h
    assets-cg/          add-in icons
    .vscode/            tasks (build in WSL), IntelliSense
    cg50.code-workspace this folder + partie 2 + api + core
casio/DB50X.g3a         released add-in
```

## Build

WSL Ubuntu 24.04 with the fxSDK, gint, g++ and FreeType: see `DBXXXX.md`,
chapter *Building in WSL Ubuntu*.

```
cd dbxxxx/cg50 && fxsdk build-cg      # -> DB50X.g3a
```

The ROM fonts are generated in `build-cg/fonts` (`../fonts.mk`).

VS Code (Windows): open `cg50.code-workspace`, then Ctrl+Shift+B (task
*fxsdk build-cg*, run by `wsl -d Ubuntu-24.04 -u er12 --cd <folder>`).
IntelliSense reads the gint headers through
`\\wsl.localhost\Ubuntu-24.04\home\er12\...`: adjust `fxsdkSysroot` in
`.vscode/c_cpp_properties.json`, and `-d` / `-u` in `.vscode/tasks.json`, if
the distribution or the WSL user differ.

## Version

`HARD_VERSION` in `src/board_cfg.h`: **3a** (About: `DBcg50_v3a_...`), then 3b, 3c...

## Memory (fx-CG50, OS 3.30 or later)

```
static RAM       db48x_mem 400 KB (DB_MEM_SIZE), heap _uram ~46 KB
_ostk            constants index names 24 KB (gint second VRAM there too)
8C200000         font arena 256 KB      (extra RAM, model + OS version)
8C240000         file cache 2 MB, LRU   (help file and index, config...)
```

Without the extra RAM: fonts 128 KB in `_ostk`, file cache 12 KB static.

## Board settings (DBxxxx menu)

`PoffTime`, `BLlevel` (Casio 1..5), `BLTime`, time zone, time / date,
battery (`NiMH`), `FCPU` 1..5 (F1 = OS clock, restored exactly around the
OS), `SwEXE` (EXE and AC/ON swapped, `key_DB_to_DM` table).

Keyboard scanned at gint's 128 Hz.
State saved before the OS menu (Shift then Shift2) and every power off
(Shift EXIT, auto off).
