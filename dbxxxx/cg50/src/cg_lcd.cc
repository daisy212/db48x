// ****************************************************************************
//  cg_lcd.cc                                         DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     dbx_api.h section 7: the display. DB48x draws in gint's VRAM, in
//     display order (big-endian RGB565, BLITTER_RGB16_DISPLAY_ORDER in
//     blitter.h), rows mirrored as on the DMCP screens; the controller scans
//     the columns in reverse (R61524: R003h I/D0; MIPI DCS: MADCTL), so the
//     VRAM goes to the display by DMA as it is.
//
//     gint's VRAM is in the P2 area (uncached, physical): the DMA reads it.
//     A buffer of the add-in RAM can not be used: that RAM is mapped by the
//     MMU, the DMA reads physical addresses.
//
//     Only the dirty rows are sent, a band of 4k..4k+3 rows (DMA blocks).
//     fast_mode: skipped while the previous transfer runs, or less than
//     REFRESH_MIN_MS after it (50 Hz); the rows stay pending until the next
//     update or cg_lcd_flush().
//
// ****************************************************************************

#include "dbx_api.h"
#include "cg_platform.h"

extern "C" {
#include <gint/gint.h>
#include <gint/display.h>
#include <gint/drivers/r61524.h>
#include <gint/dma.h>
#include <gint/mpu/dma.h>
}

#include <string.h>

enum { REFRESH_MIN_MS = 20 };           // At most 50 refreshes per second

static uint pend_first = ~0U;           // Rows drawn but not sent yet
static uint pend_last  = 0;
static uint32_t last_send;
uint32_t lcd_refresh_requested = 0;


const char LCD_Status_Desc[LCD_LAST][LCD_MESS_STATUS_LENGTH] =
{
    "Ok", "Error", "Busy", "Timeout", "Dma 1", "Dma 2", "Ltdc", "Not init",
};


uint8_t *LCD_GetFramebuffer(void)
// ----------------------------------------------------------------------------
//   gint's VRAM (set by gint before the constructors: Screen can use it)
// ----------------------------------------------------------------------------
{
    return (uint8_t *) gint_vram;
}


uint32_t LCD_GetFramebuffer_size(void)
// ----------------------------------------------------------------------------
//   Bytes of the frame buffer
// ----------------------------------------------------------------------------
{
    return LCD_TOTAL_BYTES;
}


static bool display_busy()
// A DMA transfer to the display (channel 0) is still running
{
    return SH7305_DMA.DMA0.CHCR.DE && !SH7305_DMA.DMA0.CHCR.TE;
}


static void send_pending()
// ----------------------------------------------------------------------------
//   Start the DMA transfer of the pending band, without waiting
// ----------------------------------------------------------------------------
//   The DMA sends 32-byte blocks, 99 per group of 4 rows: the band starts on
//   a row 4k and ends on a row 4k+3 (r61524.h), otherwise the end of the
//   transfer is lost and the next frame is shifted on the screen.
{
    uint first = pend_first & ~3U;
    uint last  = pend_last | 3U;
    if (last >= LCD_HEIGHT)
        last = LCD_HEIGHT - 1;
    pend_first = ~0U;
    pend_last  = 0;
    last_send  = cg_ms;
    r61524_display(gint_vram, first, last - first + 1, R61524_DMA);
}


void dbx_lcd_mark_dirty(uint16_t x_min, uint16_t y_min,
                        uint16_t x_max, uint16_t y_max)
// ----------------------------------------------------------------------------
//   Rows y_min..y_max to send (whole rows: the DMA sends full rows)
// ----------------------------------------------------------------------------
{
    if (y_max >= LCD_HEIGHT)
        y_max = LCD_HEIGHT - 1;
    if (y_min > y_max)
        return;
    if (pend_first > y_min)
        pend_first = y_min;
    if (pend_last < y_max)
        pend_last = y_max;
}


LCD_Status_t dbx_lcd_update(bool force_full_redraw, bool wait_for_dma_end,
                            bool fast_mode)
// ----------------------------------------------------------------------------
//   Send the dirty rows; fast_mode: skip if the display is busy (50 Hz)
// ----------------------------------------------------------------------------
{
    if (force_full_redraw)
        dbx_lcd_mark_dirty(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    if (pend_first <= pend_last)
    {
        if (fast_mode && (display_busy() || cg_ms - last_send < REFRESH_MIN_MS))
            return LCD_OK;
        if (display_busy())
            dma_transfer_wait(0);
        send_pending();
    }
    if (wait_for_dma_end)
        dma_transfer_wait(0);
    return LCD_OK;
}


void cg_lcd_flush(bool wait)
// ----------------------------------------------------------------------------
//   Pending rows sent; wait: the display free before, and after
// ----------------------------------------------------------------------------
{
    if (pend_first > pend_last)
        return;
    if (display_busy())
    {
        if (!wait)
            return;
        dma_transfer_wait(0);
    }
    if (!wait && cg_ms - last_send < REFRESH_MIN_MS)
        return;
    send_pending();
    if (wait)
        dma_transfer_wait(0);
}


void cg_lcd_wait(void)
// ----------------------------------------------------------------------------
//   Everything sent, transfer over (before the OS uses the display)
// ----------------------------------------------------------------------------
{
    cg_lcd_flush(true);
    dma_transfer_wait(0);
}


LCD_Status_t dbx_lcd_set_pixel(uint16_t x, uint16_t y, int32_t pixel)
// ----------------------------------------------------------------------------
//   DMCP pixel (x as on the screen): > 0 black, else white
// ----------------------------------------------------------------------------
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT)
        return LCD_ERROR;
    // Rows are mirrored in the buffer (pixel 0 on the right)
    gint_vram[y * LCD_SCAN + (LCD_WIDTH - 1 - x)] = pixel > 0 ? 0x0000 : 0xFFFF;
    dbx_lcd_mark_dirty(x, y, x, y);
    return LCD_OK;
}


void dbx_buzzer_start(uint32_t freq_mhz)               {}
void dbx_buzzer_stop(void)                             {}


LCD_Status_t lcd_clear_buf(void)
// ----------------------------------------------------------------------------
//   Frame buffer white, all rows to send
// ----------------------------------------------------------------------------
{
    if (display_busy())
        dma_transfer_wait(0);
    memset(gint_vram, 0xFF, LCD_TOTAL_BYTES);
    dbx_lcd_mark_dirty(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    return LCD_OK;
}


LCD_Status_t lcd_refresh(void)
// DMCP: dirty rows, no wait
{
    lcd_refresh_requested++;
    return dbx_lcd_update(false, false, false);
}


LCD_Status_t lcd_refresh_dma(void)
// DMCP: dirty rows in the background, skipped if busy
{
    lcd_refresh_requested++;
    return dbx_lcd_update(false, false, true);
}


LCD_Status_t lcd_refresh_wait(void)
// DMCP: dirty rows, wait until done
{
    lcd_refresh_requested++;
    return dbx_lcd_update(false, true, false);
}


LCD_Status_t lcd_forced_refresh(void)
// DMCP: whole screen, no wait
{
    lcd_refresh_requested++;
    return dbx_lcd_update(true, false, false);
}


LCD_Status_t lcd_refresh_lines(int ln, int cnt)
// DMCP: rows ln .. ln + cnt - 1
{
    if (ln < 0 || ln >= LCD_HEIGHT || cnt <= 0)
        return LCD_ERROR;
    lcd_refresh_requested++;
    dbx_lcd_mark_dirty(0, ln, LCD_WIDTH - 1, ln + cnt - 1);
    return dbx_lcd_update(false, false, true);
}


// ============================================================================
//
//   Display controller: columns in reverse
//
// ============================================================================

// Accessed as gint does: register select on bit 4 of port 0xA405013C
// (0: command, 1: data), data on 0xB4000000
static volatile uint8_t  *const lcd_rs = (volatile uint8_t *)  0xA405013C;
static volatile uint16_t *const lcd_io = (volatile uint16_t *) 0xB4000000;
static uint16_t lcd_madctl;             // DCS: MADCTL as the OS set it
static uint16_t lcd_hflip;              // DCS: MADCTL bit for a mirror
static uint16_t lcd_r003;               // R61524: R003h as the OS set it
static bool     lcd_dcs;                // MIPI DCS controller, else R61524
static bool     lcd_mirrored;
static int      bl_os;                  // OS backlight level (1 .. 5) at start
static uint16_t bl_level  = 3;          // DB48x BLlevel, 1 .. 5 (ids.tbl default)
static int32_t  bl_time_s = 10;         // DB48x BLTime, s (ids.tbl default)
static int      bl_set;                 // Level set by DB48x, 0 : the OS level


static int os_syscall(int number, int arg)
// ----------------------------------------------------------------------------
//   OS syscall with one argument, in the OS world (gint_world_switch)
// ----------------------------------------------------------------------------
//   0x1E8F: backlight level (1 .. 5); 0x0199: set the backlight level
{
    int result;
    __asm__ volatile(
        "mov.l  1f, r2      \n\t"
        "mov    %1, r0      \n\t"
        "jsr    @r2         \n\t"
        " mov   %2, r4      \n\t"
        "bra    3f          \n\t"
        " mov   r0, %0      \n\t"
        ".align 2           \n"
        "1: .long 0x80020070\n"
        "3:                 \n"
        : "=r"(result)
        : "r"(number), "r"(arg)
        : "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
          "pr", "macl", "mach", "t", "memory");
    return result;
}


static void lcd_command(uint16_t cmd)
// Command phase
{
    *lcd_rs &= ~0x10;
    __asm__ volatile("synco");
    *lcd_io = cmd;
    __asm__ volatile("synco");
    *lcd_rs |= 0x10;
    __asm__ volatile("synco");
}


static uint16_t lcd_read2()
// Data phase, read after the dummy read
{
    (void) *lcd_io;
    return *lcd_io;
}


void cg_lcd_init(void)
// ----------------------------------------------------------------------------
//   Find the display controller (as r61524_display), then mirror on
// ----------------------------------------------------------------------------
//   - R61524: entry mode R003h, I/D0 (bit 4) inverted: the horizontal address
//     runs the other way (OS value 00A0, mirrored 00B0, Graph 90+E).
//   - DCS: MADCTL (0x36) MX (bit 6), MY (bit 7) when MV (bit 5) exchanges
//     rows and columns. Not tried on hardware.
{
    dma_transfer_wait(0);
    lcd_command(0xDA);
    uint16_t id = lcd_read2();
    lcd_dcs = ((uint16_t) (id - 50) & 0xFFDF) == 0;
    if (lcd_dcs)
    {
        lcd_command(0x0B);              // Read display MADCTL
        lcd_madctl = lcd_read2() & 0xFF;
        lcd_hflip = (lcd_madctl & 0x20) ? 0x80 : 0x40;
    }
    else
    {
        lcd_r003  = r61524_get(0x003);
    }
    bl_os = gint_world_switch(GINT_CALL(os_syscall, 0x1E8F, 0));
    if (bl_os < 1 || bl_os > 5)
        bl_os = 0;                      // Unknown: backlight left to the OS
    cg_lcd_mirror(true);
}


void cg_lcd_mirror(bool on)
// ----------------------------------------------------------------------------
//   Columns mirrored by the controller; off for the OS and gint's drawings
// ----------------------------------------------------------------------------
{
    if (on == lcd_mirrored)
        return;
    dma_transfer_wait(0);
    if (lcd_dcs)
    {
        lcd_command(0x36);
        *lcd_io = on ? uint16_t(lcd_madctl ^ lcd_hflip) : lcd_madctl;
        __asm__ volatile("synco");
    }
    else
    {
        r61524_set(0x003, on ? uint16_t(lcd_r003 ^ 0x0010) : lcd_r003);
    }
    if (!on && bl_set && bl_os)
    {
        gint_world_switch(GINT_CALL(os_syscall, 0x0199, bl_os));
        bl_set = 0;                     // OS backlight for the OS
    }
    lcd_mirrored = on;
    if (on)
        cg_lcd_backlight_poll();
}


// ============================================================================
//
//   Backlight: the five Casio levels (System menu), OS syscalls.
//   DB48x BLlevel is the Casio level (1 .. 5), while a key was pressed less
//   than BLTime seconds ago, then level 1, the
//   OS dimmed level (the STM32 boards switch it off in STOP2).
//   BLTime 0 : always level 1. The OS level is restored for the OS.
//
// ============================================================================

void dbx_lcd_set_backlight(uint16_t bl_lev)
// ----------------------------------------------------------------------------
//   DB48x BLlevel (1 .. 5), from power_check
// ----------------------------------------------------------------------------
{
    bl_level = bl_lev;
    cg_lcd_backlight_poll();
}


void dbx_lcd_set_backlight_time(int32_t bl_time_s_in)
// ----------------------------------------------------------------------------
//   DB48x BLTime (s), from power_check
// ----------------------------------------------------------------------------
{
    bl_time_s = bl_time_s_in < 0 ? 0 : bl_time_s_in;
    cg_lcd_backlight_poll();
}


void cg_lcd_backlight_poll(void)
// ----------------------------------------------------------------------------
//   Level for the time since the last key, written when it changes
// ----------------------------------------------------------------------------
{
    if (!bl_os || !lcd_mirrored)
        return;
    bool lit   = bl_time_s > 0 &&
        cg_ms - cg_kbd_last_activity() < uint32_t(bl_time_s) * 1000u;
    int  level = lit ? int(bl_level) : 1;
    if (level < 1)
        level = 1;
    if (level > 5)
        level = 5;
    if (level == bl_set)
        return;
    cg_lcd_wait();                      // No display transfer across the switch
    gint_world_switch(GINT_CALL(os_syscall, 0x0199, level));
    bl_set = level;
}
