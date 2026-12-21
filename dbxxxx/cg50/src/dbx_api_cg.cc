// ****************************************************************************
//  dbx_api_cg.cc                                     DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     dbx_api.h sections 2, 3 and 4: events of the application task, traces,
//     power. gint has no RTOS: DB48x (partie 2, DBx_Task_App) is the main
//     flow, dbx_wait_events() waits with the CPU asleep (sleep instruction)
//     until one of:
//       EV_DBx_KBD     keyboard event in the mailbox
//       EV_DBx_RTCALA  alarm A (RTC3_AlarmAfterMs) expired
//       EV_DBx_RTC     the RTC minute changed
//       EV_DBx_PON     back from power off or from the OS menu: redraw
//     The keyboard and power "task" of the STM32 boards is this function:
//     SHIFT+MENU (OS menu), SHIFT+AC/ON and auto power off are handled here.
//
// ****************************************************************************

// gint first: dbx_board.h (via dbx_api.h) defines the DMCP KEY_xxx macros
extern "C" {
#include <gint/keyboard.h>
#include <gint/clock.h>
#include <gint/rtc.h>
#include <gint/cpu.h>
}
#include <gint/gint.h>
#include <gint/hardware.h>
#include <gint/kmalloc.h>
#include <stdio.h>
#include "dbx_os.h"
static const int GK_MENU = KEY_MENU;

#include "dbx_api.h"
#include "cg_platform.h"

#include <stdlib.h>


uint32_t db_calc_state        = 0;
int32_t  AutoPowerOffTime     = 600;    // s, dbx_set_power_params
uint32_t vbat                 = 6000;   // mV, ReadBatVoltage()
uint32_t current_printf_level = 0;

// Font arena of db48x_ref src/dmcp/dbx_fonts.cc (CG50): /fonts/FogNN.dbf
// Extra RAM of the fx-CG50 if usable, else the OS stack arena, else none
uint8_t *dbx_cg_font_arena      = nullptr;
uint32_t dbx_cg_font_arena_size = 0;

// Name pool of the constants index (db48x_ref src/constants.cc, CG50)
uint8_t *dbx_cg_cidx_names      = nullptr;
uint32_t dbx_cg_cidx_size       = 0;

#define CG_XRAM_BASE    0x8C200000u     // Extra RAM, P1 (cached)
#define CG_XRAM_P2      0xAC200000u     // Same RAM, P2 (uncached)
#define CG_XRAM_SIZE    (2944u * 1024u) // Zero up to 8C4DFFFF (OS 3.80)
#define CG_CACHE_OFFSET (256u * 1024u)  // File cache after the font arena
#define CG_CACHE_SIZE   (2048u * 1024u) // 8C240000-8C43FFFF
#define CG_CIDX_POOL    (24u * 1024u)


static bool cg_os_at_least(int major, int minor)
// ----------------------------------------------------------------------------
//   OS version "MM.mm.xxxx" of the OS header in flash, at least major.minor
// ----------------------------------------------------------------------------
{
    const char *v = (const char *) 0x80020020;
    static const int digits[] = { 0, 1, 3, 4 };
    for (int i : digits)
        if (v[i] < '0' || v[i] > '9')
            return false;
    int ma = (v[0] - '0') * 10 + (v[1] - '0');
    int mi = (v[3] - '0') * 10 + (v[4] - '0');
    return ma > major || (ma == major && mi >= minor);
}


static bool cg_xram_usable(uint32_t size)
// ----------------------------------------------------------------------------
//   fx-CG50 extra RAM: model and OS 3.30 or later (as KhiCAS), no content test
// ----------------------------------------------------------------------------
//   The content is not checked: DB50X itself leaves its fonts there, and no
//   other application runs while the add-in is open.
{
    if (gint[HWCALC] != HWCALC_FXCG50 || !cg_os_at_least(3, 30))
        return false;
    return size <= CG_XRAM_SIZE;
}


static uint32_t cg_xram_used;           // Extra RAM used (bytes)


uint32_t cg_xram_kb(void)
// Extra RAM used by the fonts and the file cache, in KB (About)
{
    return cg_xram_used / 1024u;
}


static void cg_mem_init(void)
// ----------------------------------------------------------------------------
//   Font arena, file cache and constants index pool, before DB48x uses them
// ----------------------------------------------------------------------------
{
    uint32_t fsize = DBX_FONT_RAM_KB * 1024u;
    if (fsize <= CG_CACHE_OFFSET && cg_xram_usable(CG_CACHE_OFFSET + CG_CACHE_SIZE))
    {
        dbx_cg_font_arena      = (uint8_t *) CG_XRAM_BASE;
        dbx_cg_font_arena_size = fsize;
        cg_files_cache_setup((uint8_t *) CG_XRAM_BASE + CG_CACHE_OFFSET,
                             CG_CACHE_SIZE);
        cg_xram_used = CG_CACHE_OFFSET + CG_CACHE_SIZE;
    }
    else if (void *f = kmalloc(DBX_FONT_FALLBACK_KB * 1024u, "_ostk"))
    {
        dbx_cg_font_arena      = (uint8_t *) f;
        dbx_cg_font_arena_size = DBX_FONT_FALLBACK_KB * 1024u;
    }

    if (void *c = kmalloc(CG_CIDX_POOL, "_ostk"))
    {
        dbx_cg_cidx_names = (uint8_t *) c;
        dbx_cg_cidx_size  = CG_CIDX_POOL;
    }
}

static bool power_off_requested = false;
static int  last_minute = -1;


static void cg_speed_save_os(void);


void cg_platform_init(void)
// ----------------------------------------------------------------------------
//   Clock, keyboard, display: before DBx_Task_App()
// ----------------------------------------------------------------------------
{
    cg_speed_save_os();                 // Before any clock change
    cg_mem_init();
    cg_time_init();
    cg_kbd_init();
    cg_lcd_init();
    ReadBatVoltage();
}


// ============================================================================
//
//   2. Events of the application task
//
// ============================================================================

static bool minute_changed()
// The RTC minute changed since the last call
{
    rtc_time_t r;
    rtc_get_time(&r);
    bool changed = last_minute >= 0 && r.minutes != last_minute;
    last_minute = r.minutes;
    return changed;
}


dbx_events_t dbx_wait_events(uint8_t wait_mode, uint32_t max_wait)
// ----------------------------------------------------------------------------
//   Wait for an event of the application task, at most max_wait ms
// ----------------------------------------------------------------------------
{
    uint32_t start = cg_ms;
    cg_lcd_flush(true);                 // DB48x waits: the screen is current
    minute_changed();
    for (;;)
    {
        if (int s = cg_kbd_special())
        {
            if (s == GK_MENU)
                cg_os_menu();
            else
                cg_power_off();
            return EV_DBx_PON;
        }
        if (power_off_requested)
        {
            power_off_requested = false;
            cg_power_off();
            return EV_DBx_PON;
        }
        if (cg_kbd_count())
            return EV_DBx_KBD;
        if (cg_alarm_remaining() == 0)
        {
            RTC3_AlarmACancel();
            return EV_DBx_RTCALA;
        }
        if (minute_changed())
            return EV_DBx_RTC;
        if (wait_mode == DBX_WAIT_STOP2_POFF && AutoPowerOffTime > 0 &&
            cg_ms - cg_kbd_last_activity() >= uint32_t(AutoPowerOffTime) * 1000u)
        {
            cg_power_off();
            return EV_DBx_PON;
        }
        if (cg_ms - start >= max_wait)
            return 0;
        cg_lcd_backlight_poll();        // BLTime over: lowest level
        sleep();                        // Next interrupt (1 kHz clock at most)
    }
}


void dbx_set_stop_mode(uint8_t wait_mode)   {}  // no STOP2: sleep instruction
void dbx_wait_lcd_kbd_ready(void)           {}  // ready before DBx_Task_App
void dbx_signal_app_ready(void)             {}
void dbx_critical_enter(void)               {}  // one flow, no task
void dbx_critical_leave(void)               {}


// ============================================================================
//
//   3. Traces (RTT on the STM32 boards): none on the calculator
//
// ============================================================================

void RTT_vprintf(const char *sFormat, ...)                                  {}
void RTT_vprintf_L(uint32_t level, const char *sFormat, ...)                {}
void RTT_vprintf_cr_time(const char *sFormat, ...)                          {}
void RTT_vprintf_cr_time_fct(const char *sFctName, const char *sFormat, ...) {}
void RTT_vprintf_cr_time_fct_level(const char *sFctName, uint32_t level,
                                   const char *sFormat, ...)                {}
void dbx_rtt_drain(uint32_t max_ms)                                         {}


// ============================================================================
//
//   4. Power
//
// ============================================================================

static int cg_speed = CLOCK_SPEED_F1;  // Ptune level asked by DB48x (FCPU)


static struct cpg_overclock_setting cg_os_clock;   // OS clock, at startup
static bool cg_os_clock_saved;


static void cg_speed_save_os(void)
// The OS clock registers (CPG and bus wait states), before any change
{
    cpg_get_overclock_setting(&cg_os_clock);
    cg_os_clock_saved = true;
}


void cg_speed_set(int speed)
// ----------------------------------------------------------------------------
//   Ptune level F2 .. F5 (FCPU), or F1: the OS clock exactly as at startup
// ----------------------------------------------------------------------------
//   The level set is remembered: clock_get_speed() reads the hardware and may
//   not see the OS clock as F1. gint's F1 is not exactly the OS clock either
//   (wait states): F1 restores the registers saved at startup, so the OS and
//   the next add-ins find their clock (keyboard scanning included).
{
    static int now = 0;                 // 0: OS clock, never changed
    if (speed == now || (now == 0 && speed == CLOCK_SPEED_F1))
        return;
    cg_lcd_wait();                      // No display transfer during the change
    if (speed == CLOCK_SPEED_F1 && cg_os_clock_saved)
    {
        cpg_set_overclock_setting(&cg_os_clock);
        now = 0;
    }
    else
    {
        clock_set_speed(speed);
        now = speed;
    }
}


void cg_os_menu(void)
// ----------------------------------------------------------------------------
//   SHIFT+MENU: the OS main menu, state saved first (another add-in may run)
// ----------------------------------------------------------------------------
{
    DBx_App_SaveState();
    cg_lcd_wait();
    cg_lcd_mirror(false);
    cg_speed_set(CLOCK_SPEED_F1);       // The OS and other add-ins at F1
    dbx_os_menu();
    cg_speed_set(cg_speed);
    cg_files_cache_clear();             // files may have changed over USB
    cg_lcd_mirror(true);
    cg_kbd_init();
    last_minute = -1;
}


void cg_power_off(void)
// ----------------------------------------------------------------------------
//   Calculator off, back on AC/ON; DB48x redraws on EV_DBx_PON
// ----------------------------------------------------------------------------
//   The state is saved first: the RAM is kept while off, but the add-in may
//   not come back (batteries, reset, another add-in after power on).
{
    DBx_App_SaveState();
    cg_lcd_wait();
    cg_lcd_mirror(false);
    cg_speed_set(CLOCK_SPEED_F1);       // Off and back on at the OS speed
    dbx_power_off();
    cg_speed_set(cg_speed);
    cg_lcd_mirror(true);
    cg_kbd_init();
    last_minute = -1;
}


extern "C" __attribute__((weak)) void DBx_App_SaveState(void)
// ----------------------------------------------------------------------------
//   Board hook (cg_port.cc): save the state before the OS runs
// ----------------------------------------------------------------------------
{
}


void dbx_set_power_params(int32_t auto_off_s, int32_t cpu_mhz)
// Auto power off delay; cpu_mhz is the Ptune level 1 .. 5 here (FCPU), else F1
{
    AutoPowerOffTime = auto_off_s;
    cg_speed = (cpu_mhz >= CLOCK_SPEED_F1 && cpu_mhz <= CLOCK_SPEED_F5)
        ? int(cpu_mhz) : CLOCK_SPEED_F1;
    cg_speed_set(cg_speed);
}


void dbx_request_power_off(void)
// power_off() of sysmenu.cc: off at the next dbx_wait_events()
{
    power_off_requested = true;
}


void dbx_system_reset(void)
// Back to the OS; the next start of the add-in is a new start
{
    cg_lcd_wait();
    cg_lcd_mirror(false);
    cg_speed_set(CLOCK_SPEED_F1);       // gint keeps the speed after exit
    exit(0);
}


uint32_t dbx_cpu_clock_hz(void)
// CPU clock (no overclocking)
{
    return uint32_t(clock_freq()->Iphi_f);
}


static int os_battery_cv()
// ----------------------------------------------------------------------------
//   OS syscall 0x1186 GetMainBatteryVoltage(1): centivolts (514 = 5.14 V)
// ----------------------------------------------------------------------------
//   Called in the OS world (gint_world_switch): the OS reads the ADC.
{
    int result;
    __asm__ volatile(
        "mov.l  1f, r2      \n\t"
        "mov.l  2f, r0      \n\t"
        "jsr    @r2         \n\t"
        " mov   #1, r4      \n\t"
        "bra    3f          \n\t"
        " mov   r0, %0      \n\t"
        ".align 2           \n"
        "1: .long 0x80020070\n"
        "2: .long 0x1186    \n"
        "3:                 \n"
        : "=r"(result)
        :
        : "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
          "pr", "macl", "mach", "t", "memory");
    return result;
}


uint32_t ReadBatVoltage(void)
// ----------------------------------------------------------------------------
//   Battery voltage in mV (4 AAA cells), read by the OS
// ----------------------------------------------------------------------------
{
    cg_lcd_wait();                      // No display transfer across the switch
    int cv = gint_world_switch(GINT_CALL(os_battery_cv));
    if (cv > 0 && cv < 1000)
        vbat = uint32_t(cv) * 10;
    return vbat;
}


uint32_t read_power_voltage(void)   { return vbat; }
int      get_lowbat_state(void)     { return 0; }
int      get_vbat(void)             { return int(vbat); }
int      usb_powered(void)          { return 0; }

int dbx_read_temperature(int32_t *temp)
// No temperature sensor
{
    *temp = 0;
    return -1;
}
