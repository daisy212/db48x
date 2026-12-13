# FogSans fonts for the DBxxxx file system

`make dbf` writes `fonts/dbf/FogNN.dbf`, NN = line height in pixels
(15 to 50, and 54). Copy them to `/fonts/` on the calculator. They are
loaded at run time by `src/dmcp/dbx_fonts.cc` (`DBX_FONT_RAM_KB`).

Each file is `fonts/FogSans-ddd.ttf` rendered by `tools/ttf2font`
(sparse format, `-p`), with a 16-byte little-endian header:

| Offset | Size | Contents |
|---|---|---|
| 0 | 4 | magic `DBXF` |
| 4 | 1 | version (1) |
| 5 | 1 | line height (pixels) |
| 6 | 2 | reserved (0) |
| 8 | 4 | size N of the object |
| 12 | 4 | CRC32 (zlib) of the object |
| 16 | N | db48x `sparse_font` object; its two first bytes (LEB128 id) are 0x00 0x00, the loader writes `ID_sparse_font` there |

The ttf2font parameters (`-s` size, `-S` height %, `-y` offset) of each
height are in `PARAMS` in `mkdbf.py`: size about 0.875 × NN, `-S` set for
exactly NN pixels, `-y` so that the bottom of `g` is the last row.
For another height:

    python3 tools/dbf/mkdbf.py --search tools/ttf2font/ttf2font fonts/FogSans-ddd.ttf 52

prints `52 s S y`; add it to `PARAMS` (heights not in `PARAMS` are
searched at each `make dbf`).
