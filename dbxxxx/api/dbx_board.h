// ****************************************************************************
//  dbx_board.h  --  PARTIE 1 (bas niveau) : configuration materielle
// ****************************************************************************
//  Extrait de l'ancien db48x/version.h.
//  Contient UNIQUEMENT la configuration carte : processeur, ecran, clavier,
//  sections memoire, mapping des touches (K_xx / KEY_xx / KB_xx).
//  Inclus de force (c_include_files) dans tous les fichiers de la partie 1,
//  et inclus par db48x/version.h pour la partie 2.
//  Ne doit inclure AUCUN header RTOS / HAL / db48x.
// ****************************************************************************
#ifndef DBX_BOARD_H
#define DBX_BOARD_H




// ----------------------------------------------------------------------------
//  Board selection : board_cfg.h is provided by the BSP folder of each SES
//  project (WA_u585/BSP_WA_u585, u5g9/BSP_u5g9). It defines the processor,
//  display, keyboard, memory sections and board capabilities (DBX_*).
//  This file must stay identical for every board.
// ----------------------------------------------------------------------------
#include "board_cfg.h"

#if !defined(HARD_NAME) || !defined(HARD_VERSION) || !defined(DB_MEM_SIZE)
   #error board_cfg.h : HARD_NAME, HARD_VERSION and DB_MEM_SIZE are required
#endif
#ifndef DBcg50
   #define DBcg50                (0)    // Casio fx-CG50 / Graph 90+E (gint)
#endif
#if (DBh743 + DBu585 + DBh7a3 + DBu5G9 + DBu5G7 + DBcg50) != 1
   #error board_cfg.h : exactly one processor must be selected
#endif

// Board capabilities, default values (board_cfg.h may override them)
#ifndef DBX_HAS_STOP2
   #define DBX_HAS_STOP2         (1)    // keyboard task enters STOP2 when idle
#endif
#ifndef DBX_HAS_POWER_OFF
   #define DBX_HAS_POWER_OFF     (1)    // power off (auto off, EXIT long press)
#endif
#ifndef RV3032_RTC
   #define RV3032_RTC            (0)    // external RV-3032 RTC on I2C
#endif
#ifndef RV3032_HSE
   #define RV3032_HSE            (0)
#endif
#ifndef DBX_USB_VBUS_DETECT
   #define DBX_USB_VBUS_DETECT   (1)    // USB task waits for VBUS (Usb_Detect)
#endif
#ifndef DBX_USE_ICACHE
   #define DBX_USE_ICACHE        (0)    // enable instruction cache at boot
#endif
#ifndef DBX_KBD_STACK_INTS
   #define DBX_KBD_STACK_INTS    (1024) // keyboard / power task stack, in int
#endif
#ifndef DBX_LCD_DPI
   #define DBX_LCD_DPI           (200)  // display density, default menu font size
#endif
#ifndef DBX_HAS_BACKLIGHT
   #define DBX_HAS_BACKLIGHT     (0)    // display backlight / front light PWM
#endif
#ifndef DBX_HAS_BUZZER
   #define DBX_HAS_BUZZER        (0)    // buzzer (db48x beep)
#endif
#ifndef DBX_CPU_FREQ_MAX
   #define DBX_CPU_FREQ_MAX      (240)  // CPU clock maximum, MHz (board clk_config)
#endif
#ifndef DBX_HAS_CRASH_LOG
   #define DBX_HAS_CRASH_LOG     (0)    // Release crash log in BKPSRAM + IWDG (board crash.c)
#endif
#ifndef DBX_FONT_RAM_KB
   #define DBX_FONT_RAM_KB       (0)    // fonts from /fonts in a RAM arena (KB), 0 = ROM fonts
#endif
#ifndef DBX_FONT_MIN_H
   #define DBX_FONT_MIN_H        (15)   // smallest font setting, px (db48x_ref src/dmcp/dbx_fonts.cc)
#endif
#ifndef DBX_FONT_ROM_FALLBACK
   #define DBX_FONT_ROM_FALLBACK (0)    // 1 : ROM font when /fonts/FogNN.dbf is missing
#endif
#ifndef DBX_DB48X_MEM_ATTR
   #define DBX_DB48X_MEM_ATTR    __attribute__((aligned(32)))
#endif



#define DBxxxx        (DBh743 | DBu585 | DBh7a3 | DBu5G9 | DBu5G7 | DBcg50)
#define USE_EmFile   (DBxxxx)


#if SHARP_27_400x240
   #define LCD_WIDTH           400
   #define LCD_HEIGHT          240  
   #define LCD_VER             0
   #define LCD_BOX              0
   #define LCD_SCAN            LCD_WIDTH
   #define LCD_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT/8)
   #define LCDb_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT/8 + LCD_HEIGHT*2 + 2)

#elif SHARP_32_536x336
   #define LCD_WIDTH           536
   #define LCD_HEIGHT          336
   #define LCD_VER              1
   #define LCD_BOX              0
   #define LCD_SCAN            LCD_WIDTH
   #define LCD_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT/8)
   #define LCDb_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT/8 + LCD_WIDTH*2 + 2)

#elif LCD_ST7796_480x320
   #define LCD_WIDTH           480
   #define LCD_HEIGHT          320
   #define LCD_VER              0
   #define LCD_BOX              1
   #define CONFIG_COLOR         1
   #define LCD_SCAN            LCD_WIDTH
   #define LCD_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT*2)
   #define LCDb_TOTAL_BYTES          (256)


#elif CASIO_R61524_396x224
   // Casio fx-CG50 : RGB565 396x224, gint VRAM sent by DMA
   #define LCD_WIDTH           396
   #define LCD_HEIGHT          224
   #define LCD_SCAN            LCD_WIDTH
   #define LCD_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT*2)
   #define LCDb_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT*2)
   #define LCD_VER             0
   #define LCD_BOX             0
   #define CONFIG_COLOR        (1)

#elif TFT_LTDC
   #define LCD_XSIZE       640
   #define LCD_YSIZE       480
   #define LCD_WIDTH       LCD_XSIZE
   #define LCD_SCAN        LCD_XSIZE
   #define LCD_HEIGHT      LCD_YSIZE
     
   #define LCD_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT*2)
   #define LCDb_TOTAL_BYTES          (LCD_WIDTH*LCD_HEIGHT*2)
   
   #define LCD_VER             0
   #define CONFIG_COLOR    (1)
#else
   #error wrong lcd setting
#endif      // lcd


// debug without entering in stop mode(h743), or enabling debug in stop mode (+1.mA)

#define SIMULATE_STOP2        (0)
#define STOP_LOW_P_TASK       (0)

#if DEBUG
   #define STOP2_ENABLE_DEBUG    (1)        // with stop 2, 1mA
#else
   #define STOP2_ENABLE_DEBUG    (0)        // with stop 2, 1mA
#endif

#define RecorderToDisk        (0)
#define RecorderToRTT         (0)



// Ancien '#ifdef DM42' dans les fichiers BSP (pragma -O0 sur certaines fonctions).
// DM42 est une macro db48x : la partie 1 utilise desormais cette macro dediee.
#define DBX_BSP_FORCE_O0      (1)

#if (KBD_CASIO_50 == 1)
   #define KB_ROW     9
   #define POFF_COL   4
   #define POFF_ROW   3

  // WARNING missing values not allowed by db48x struct construction, KEY_SIGMA = 1
  // mapping with free42 method
  #define     K_A1     45
  #define     K_A2     46
  #define     K_A3     47
  #define     K_A4     48
  #define     K_A5     49
  #define     K_A6     50

  #define     K_B1     1
  #define     K_B2     2
  #define     K_B3     3
  #define     K_B4     4
  #define     K_B5     5
  #define     K_B6     6

  #define     K_C1     7
  #define     K_C2     8
  #define     K_C3     9
  #define     K_C4     10
  #define     K_C5     11
  #define     K_C6     12

  #define     K_D1     13
  #define     K_D2     14
  #define     K_D3     15
  #define     K_D4     16
  #define     K_D5     17
  #define     K_D6     18

  #define     K_E1     19
  #define     K_E2     20
  #define     K_E3     21
  #define     K_E4     22
  #define     K_E5     23
  #define     K_E6     24

  #define     K_F1     25
  #define     K_F2     26
  #define     K_F3     27
  #define     K_F4     28
  #define     K_F5     29

  #define     K_G1     30
  #define     K_G2     31
  #define     K_G3     32
  #define     K_G4     33
  #define     K_G5     34

  #define     K_H1     35
  #define     K_H2     36
  #define     K_H3     37
  #define     K_H4     38
  #define     K_H5     39

  #define     K_I1     40
  #define     K_I2     41
  #define     K_I3     42
  #define     K_I4     43
  #define     K_I5     44
  // functions to key
  #define KB_F1                K_A1         //! Function key 1
  #define KB_F2                K_A2         //! Function key 2
  #define KB_F3                K_A3         //! Function key 3
  #define KB_F4                K_A4         //! Function key 4
  #define KB_F5                K_A5         //! Function key 5
  #define KB_F6                K_A6         //! Function key 6

  #define KB_0                 K_I1         //! 0
  #define KB_1                 K_H1         //! 1
  #define KB_2                 K_H2         //! 2
  #define KB_3                 K_H3         //! 3
  #define KB_4                 K_G1         //! 4
  #define KB_5                 K_G2         //! 5
  #define KB_6                 K_G3         //! 6
  #define KB_7                 K_F1         //! 7
  #define KB_8                 K_F2         //! 8
  #define KB_9                 K_F3         //! 9

  #define KB_A                  K_D1         //! A          
  #define KB_B                  K_D2         //! B
  #define KB_C                  K_D3         //! C
  #define KB_D                  K_D4         //! D
  #define KB_E                  K_D5         //! E
  #define KB_F                  K_D6         //! F

  #define KB_G                  K_E1         //! G
  #define KB_H                  K_E2         //! H
  #define KB_I                  K_E3         //! I
  #define KB_J                  K_E4         //! J
  #define KB_K                  K_E5         //! K
  #define KB_L                 K_E6         //! L

  #define KB_M                 K_F1         //! M
  #define KB_N                 K_F2         //! N
  #define KB_O                 K_F3         //! O

  #define KB_P                 K_G1         //! P
  #define KB_Q                 K_G2         //! Q
  #define KB_R                 K_G3         //! R
  #define KB_S                 K_G4         //! S
  #define KB_T                 K_G5         //! T

  #define KB_U                 K_H1         //! U
  #define KB_V                 K_H2         //! V
  #define KB_W                 K_H3         //! W
  #define KB_X                 K_H4         //! X
  #define KB_Y                 K_H5         //! Y

  #define KB_Z                 K_I2         //! Z

  #define KEY_SIGMA  K_C2           // quick menu
  #define KEY_INV    K_D6           // 1/x
  #define KEY_SQRT   K_D4           // ^0.5
  #define KEY_LOG    K_D2           // 
  #define KEY_LN     K_D3           // 
  #define KEY_XEQ    K_E6           // equation % algebric


  #define KEY_N1   K_C1
  #define KEY_N2   K_C2
  #define KEY_N3   K_C3
  #define KEY_N4   K_C4
  #define KEY_N5   K_C5
  #define KEY_N6   K_C6

  #define KEY_STO    K_B2     // not used ??
  #define KEY_RCL    K_B3
  #define KEY_RDN    K_E3     // STK
  #define KEY_SIN    70     // not used ??
  #define KEY_COS    71     // not used ??
  #define KEY_TAN    72     // not used ??


  #define KEY_ENTER  K_F5

  #define KEY_EQ_AL   K_E6           // equation and algebric : '

  #define KEY_SWAP   K_E5
  #define KEY_CHS    K_I4           // orginal casio
  #define KEY_E      K_I3
  #define KEY_BSP    K_F4


  #define KEY_7      KB_7
  #define KEY_8      KB_8
  #define KEY_9      KB_9
  #define KEY_DIV    K_G5
  #define KEY_4      KB_4
  #define KEY_5      KB_5
  #define KEY_6      KB_6
  #define KEY_MUL    K_G4
  #define KEY_1      KB_1
  #define KEY_2      KB_2
  #define KEY_3      KB_3
  #define KEY_SUB    K_H5
  #define KEY_0      KB_0
  #define KEY_DOT    K_I2
  #define KEY_RUN    K_I5
  #define KEY_ADD    K_H4

  #define KEY_SHIFT    K_B1
  #define KEY_SHIFT2   K_B4
  #define KEY_ALPHA    K_C1
  #define KEY_CAT      K_C3


  #define KEY_UP     K_B6
  // original casio layout
  #define KEY_EXIT   K_C4          // used 15x
  #define KEY_LEFT   K_B5
  #define KEY_DOWN   K_C5
  #define KEY_RIGHT  K_C6


  #define KEY_F1    K_A1
  #define KEY_F2    K_A2
  #define KEY_F3    K_A3
  #define KEY_F4    K_A4
  #define KEY_F5    K_A5
  #define KEY_F6    K_A6

  #define KEY_SCREENSHOT 51
  #define KEY_SH_UP      52
  #define KEY_SH_DOWN    53
  #define KEY_DOUBLE_RELEASE 99

  #define   KEY_PAGEUP          KEY_DIV
  #define   KEY_PAGEDOWN        KEY_MUL
    #define   K_Main_Math_Tool      K_C2
    #define   K_Cat_Mem_Lib         K_C3
    #define   K_Trig_Ang_Hypb       K_D1
    #define   K_Base_Numb_Frac      K_D2
    #define   K_Pow_Real_Cplx       K_D3
    #define   K_Unit_Cnv_Cte        K_E1
    #define   K_Solv_Eq_Fin         K_E2
    #define   K_Prg_Dbg_Mem         K_E3
    #define   K_STK_Cte_Parts       K_E4

#else 
 

  #define KB_ALPHA             28         //! Alpha
  #define KB_ON                33         //! ON
  #define KB_ESC               33         //! Exit
  #define KB_DOT               35         //! Dot
  #define KB_SPC               36         //! Space (on R/S)
  #define KB_RUNSTOP           36         //! R/S
  #define KB_QUESTION          36         //! ?
  #define KB_SHIFT             28         //! Shift
  #define KB_LSHIFT            28         //! Left shift
  #define KB_RSHIFT            28         //! Right shift

  #define KB_ADD               37         //! +
  #define KB_SUB               32         //! -
  #define KB_MUL               27         //! *
  #define KB_DIV               22         //! /

  #define KB_ENT               13         //! ENTER
  #define KB_BKS               17         //! backspace
  #define KB_UP                18         //! up arrow
  #define KB_DN                23         //! down arrow
  #define KB_LF                18         //! left arrow
  #define KB_RT                23         //! right arrow

  #define KB_F1                38         //! Function key 1
  #define KB_F2                39         //! Function key 2
  #define KB_F3                40         //! Function key 3
  #define KB_F4                41         //! Function key 4
  #define KB_F5                42         //! Function key 5
  #define KB_F6                43         //! Function key 6

  #define KB_0                 34         //! 0
  #define KB_1                 29         //! 1
  #define KB_2                 30         //! 2
  #define KB_3                 31         //! 3
  #define KB_4                 24         //! 4
  #define KB_5                 25         //! 5
  #define KB_6                 26         //! 6
  #define KB_7                 19         //! 7
  #define KB_8                 20         //! 8
  #define KB_9                 21         //! 9

  #define KB_A                  1         //! A
  #define KB_B                  2         //! B
  #define KB_C                  3         //! C
  #define KB_D                  4         //! D
  #define KB_E                  5         //! E
  #define KB_F                  6         //! F
  #define KB_G                  7         //! G
  #define KB_H                  8         //! H
  #define KB_I                  9         //! I
  #define KB_J                 10         //! J
  #define KB_K                 11         //! K
  #define KB_L                 12         //! L
  #define KB_M                 14         //! M
  #define KB_N                 15         //! N
  #define KB_O                 16         //! O
  #define KB_P                 19         //! P
  #define KB_Q                 20         //! Q
  #define KB_R                 21         //! R
  #define KB_S                 22         //! S
  #define KB_T                 24         //! T
  #define KB_U                 25         //! U
  #define KB_V                 26         //! V
  #define KB_W                 27         //! W
  #define KB_X                 29         //! X
  #define KB_Y                 30         //! Y
  #define KB_Z                 31         //! Z 
  #define KEY_SHIFT2   999
  #define KEY_ALPHA    999
  #define KEY_LEFT   999
  #define KEY_RIGHT  999


#endif


#ifdef DEBUG
    #define OPTILEVEL "Debug"
#else
    #ifdef __OPTIMIZE_SIZE__
        #define OPTILEVEL "O2size"
    #else 
        #ifdef __OPTIMIZE__
            #define OPTILEVEL "O2speed"
        #else 
            #define OPTILEVEL "Unk"
        #endif

    #endif
#endif






// HAL return checks (DBX_HAL / DBX_HAL_RTT / DBX_FAIL) and Error_Handler
// C / C++ only : this header is also forced into the assembler files (startup .s)
#ifndef __ASSEMBLER__
#include "dbx_err.h"
#endif

#endif // DBX_BOARD_H
