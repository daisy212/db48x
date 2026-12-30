#ifndef LCD_PROFILE_H
#define LCD_PROFILE_H
// ****************************************************************************
//  lcd-profile.h                                                 DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Screen geometry for the builds with the 50-key Casio keyboard
//     (KBD_CASIO_50 == 1), kept apart from the keyboard so that one
//     keyboard can be tried with several screens.
//
//     LCD_PROFILE is set by the Makefile for the sim50* simulator targets:
//
//       make dm32-sim50       536x336 monochrome   (db50c)
//       make dm32-sim50casio  396x224 RGB565, the fx-CG50 screen (db50c-casio)
//       make dm32-sim50vs     640x360 RGB565       (db50c-vs)
//       make dm32-sim50vga    640x480 RGB565       (db50c-vga)
//
//     Without LCD_PROFILE, KBD_CASIO_50 builds keep the former behaviour:
//     640x480 in colour.
//
//     Both target.h (LCD_*) and sim-dmcp.h (SIM_LCD_*) take their values
//     from here, so they cannot disagree.
//
// ****************************************************************************

#define LCD_PROFILE_536x336_MONO        1
#define LCD_PROFILE_CASIO_396x224       2
#define LCD_PROFILE_640x360             3
#define LCD_PROFILE_VGA_640x480         4

#if (KBD_CASIO_50 == 1)

#ifndef LCD_PROFILE
// Former behaviour of the KBD_CASIO_50 builds: 640x480, colour forced here
#  define LCD_PROFILE                   LCD_PROFILE_VGA_640x480
#  ifndef CONFIG_COLOR
#    define CONFIG_COLOR                1
#  endif
#endif

#if   LCD_PROFILE == LCD_PROFILE_536x336_MONO
#  define LCD_PROFILE_WIDTH             536
#  define DBX_LCD_DPI                   200     // as Lcd_u5g7 board_cfg.h
#  define LCD_PROFILE_HEIGHT            336
#  define LCD_PROFILE_COLOR             0
#elif LCD_PROFILE == LCD_PROFILE_CASIO_396x224
#  define LCD_PROFILE_WIDTH             396
#  define DBX_LCD_DPI                   180     // as cg50 board_cfg.h
#  define LCD_PROFILE_HEIGHT            224
#  define LCD_PROFILE_COLOR             1
#elif LCD_PROFILE == LCD_PROFILE_640x360
#  define LCD_PROFILE_WIDTH             640
#  define DBX_LCD_DPI                   250     // no board yet
#  define LCD_PROFILE_HEIGHT            360
#  define LCD_PROFILE_COLOR             1
#elif LCD_PROFILE == LCD_PROFILE_VGA_640x480
#  define LCD_PROFILE_WIDTH             640
#  define DBX_LCD_DPI                   233     // as u5g9 board_cfg.h
#  define LCD_PROFILE_HEIGHT            480
#  define LCD_PROFILE_COLOR             1
#else
#  error "Unknown LCD_PROFILE"
#endif

// The blitter mode comes from CONFIG_COLOR (qmake: CONFIG += color), which
// must be the same in every file: check it rather than define it here
#if LCD_PROFILE_COLOR && !defined(CONFIG_COLOR)
#  error "This LCD_PROFILE is in colour: build with CONFIG_COLOR"
#elif !LCD_PROFILE_COLOR && defined(CONFIG_COLOR)
#  error "This LCD_PROFILE is monochrome: build without CONFIG_COLOR"
#endif

#if LCD_PROFILE_COLOR
// 16 bits per pixel: a scanline is the width (an even width fills 32-bit words)
#  define LCD_PROFILE_SCANLINE          LCD_PROFILE_WIDTH
#  define LCD_PROFILE_BPP               16
#else
// 1 bit per pixel: a scanline is rounded up to whole 32-bit words
#  define LCD_PROFILE_SCANLINE          ((LCD_PROFILE_WIDTH + 31) / 32 * 32)
#  define LCD_PROFILE_BPP               1
#endif

#endif // KBD_CASIO_50

#endif // LCD_PROFILE_H
