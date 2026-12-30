// ****************************************************************************
//  board_cfg.h  --  Casio fx-CG50 / Graph 90+E configuration
//                   (included by api/dbx_board.h)
// ****************************************************************************
//  Partie 1 of this board is dbx-cg3/src (gint): dbx_api.h on the SH4.
//  Only plain #define here : no gint / db48x header.
// ****************************************************************************

#ifndef BOARD_CFG_H
#define BOARD_CFG_H

// processor
#define DBu585          (0)
#define DBu5G9          (0)
#define DBh743          (0)
#define DBh7a3          (0)
#define DBu5G7          (0)
#define DBcg50          (1)

#define HARD_NAME       "DBcg50"
#define HARD_VERSION    "3a"            // DBcg50_v3a, then 3b, 3c...

// no external RTC chip, no USB network, no NOR flash : the OS storage memory
#define RV3032_RTC      (0)
#define DBX_USB_VBUS_DETECT (0)

// keyboard used
#define KBD_V8_STD      (0)
#define KBD_H3_6        (0)
#define KBD_CASIO_50    (1)

// display used : R61524 (or MIPI DCS) 396x224 RGB565
#define CASIO_R61524_396x224 (1)
#define TFT_LTDC             (0)
#define SHARP_27_400x240     (0)
#define SHARP_32_536x336     (0)
#define LCD_ST7796_480x320   (0)

// memory map : one RAM, the add-in static RAM (512 KB, MMU mapped)
#define OS_RAM
#define FONT_QSPI
#define LCD_RAM         __attribute__((aligned(32)))
#define DB_MEM_SIZE     (400)
#define DBX_DB48X_MEM_ATTR  __attribute__((aligned(32)))

// board capabilities (defaults in api/dbx_board.h)
#define DBX_HAS_STOP2       (0)     // gint: sleep instruction between interrupts
#define DBX_HAS_POWER_OFF   (1)     // gint_poweroff(), AC/ON wakes up
#define DBX_USE_ICACHE      (0)
#define DBX_HAS_BACKLIGHT   (1)     // R61524 R5A1h, BLlevel / BLTime (cg_lcd.cc)
#define DBX_HAS_BUZZER      (0)
#define DBX_CPU_FREQ_MAX    (116)   // no overclocking
#define DBX_FONT_RAM_KB     (256)   // /fonts/FogNN.dbf in a RAM arena (extra RAM)
#define DBX_FONT_FALLBACK_KB (128)  // Font arena in the OS stack arena without extra RAM
#define DBX_TERMINUS_FONT   (1)     // font numbers 7 (Terminus 16) and 10 (Unifont 16)
#define DBX_CASIO_DEFAULTS  (1)     // default settings of the fx-CG50 (ids.tbl)
#define DBX_LCD_DPI         (180)   // 2.8in 396x224

// battery : 4 AAA cells, voltage read by the OS. Levels in mV (empty : power
// off, low : red and blinking, full gauge) of the cell type selected by the
// DB48x setting NiMHBatteries (menu DBxxxx, "NiMH")
#define DBX_BAT_ALK_VMIN    (4000)
#define DBX_BAT_ALK_VLOW    (4200)
#define DBX_BAT_ALK_VMAX    (6400)
#define DBX_BAT_NIMH_VMIN   (4200)
#define DBX_BAT_NIMH_VLOW   (4400)
#define DBX_BAT_NIMH_VMAX   (5600)

#endif // BOARD_CFG_H
