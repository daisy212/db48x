# DBxxxx: DB48X on custom boards

This folder holds the parts of the DBxxxx port that are shared by all its
boards. The DB48X core is `src/` of this repository, unchanged apart from
the `DBxxxx` / `CG50` conditionals.

| Folder        | Content                                                      |
|---------------|--------------------------------------------------------------|
| `api/`        | Contract between the board (partie 1) and DB48X (partie 2):  |
|               | `dbx_api.h`, `dbx_board.h`, `dbx_err.h`, `dbx_types.h`       |
| `part2/`      | Partie 2: the DB48X main loop (`main_db.cc`), the remaining  |
|               | DMCP-style calls (`dmcp.cpp`), About (`sysmenu.cc`), files   |
|               | (`file.cc`, `file_mod.cc`), `version.h`                      |
| `fonts.mk`    | ROM fonts generated with `tools/ttf2font`                    |
| `cg50/`       | Partie 1 of the Casio fx-CG50 / Graph 90+E (fxSDK / gint)    |

Each board provides partie 1: the functions of `api/dbx_api.h` and
`sys_free_mem()`.

* fx-CG50: `cg50/`, built in WSL Ubuntu with the fxSDK (see `DBXXXX.md`,
  chapter *Building in WSL Ubuntu*).
* STM32U5 boards (u5g7, u5g9, u585): SEGGER Embedded Studio projects of
  the `db48x_ses` tree, next to this repository (`D:\db48x_ses` and
  `D:\db48x_ref`). Their `.emProject` files use `../../db48x_ref/src`,
  `../../db48x_ref/fonts`, `../../db48x_ref/dbxxxx/api` and
  `../../db48x_ref/dbxxxx/part2`.

`part2/file.h` replaces `src/file.h` for the boards: the core is compiled
without `src/file.h` and `src/file.cc`.
