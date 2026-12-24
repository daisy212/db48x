// ****************************************************************************
//  cg_kbd.cc                                         DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     dbx_api.h section 6: keyboard mailbox of st_key_data, as the STM32
//     keyboard task fills it: one event per press and per release, with the
//     other keys held. gint scans the matrix under interrupt and queues its
//     own events; they are read here, in the main flow (no keyboard task):
//     by dbx_wait_events() while DB48x waits, by key_empty() / key_tail()
//     while it computes (program::interrupted).
//
//     Keys are positions row * 10 + column (A1 = 11, B1 = 21, I5 = 95), as
//     dmcp_position[] of the STM32 boards. Shift then Shift2 (MENU), one
//     after the other, is kept for the platform: the OS menu
//     (cg_kbd_special). Power off is Shift EXIT (OffWithImage, DB48x).
//
// ****************************************************************************

// gint first: dbx_board.h (via dbx_api.h) defines the DMCP KEY_xxx macros,
// which would rename gint's KEY_xxx enumerators
extern "C" {
#include <gint/keyboard.h>
}
static const int GK_MENU  = KEY_MENU;

#include "dbx_api.h"
#include "cg_platform.h"
#include "dbx_keys.h"

#include <string.h>


enum { KBD_BOX = 32 };                  // Mailbox of keyboard events
static st_key_data kbd_box[KBD_BOX];
static volatile unsigned kbd_rd, kbd_wr;
static uint64_t    kbd_sent;            // Keys whose press was sent
static uint32_t    kbd_activity;        // cg_ms of the last key event
static int         kbd_special;         // gint KEY_MENU, or 0


static unsigned key_position(dbx_key k)
// Row * 10 + column, A1 = 11 (row A: function keys)
{
    const dbx_key_info *i = dbx_key_info_of(k);
    return (i->row + 1) * 10 + i->col + 1;
}


static unsigned key_bit(dbx_key k)
// Bit of a key in the matrix
{
    const dbx_key_info *i = dbx_key_info_of(k);
    return i->row * 6 + i->col;
}


// DMCP key code, position (as the STM32 boards, target.cc platform_keyid)
const uint8_t dmcp_position[100] =
{
    KC_A1, 11, KC_A2, 12, KC_A3, 13, KC_A4, 14, KC_A5, 15, KC_A6, 16,
    KC_B1, 21, KC_B2, 22, KC_B3, 23, KC_B4, 24, KC_B5, 25, KC_B6, 26,
    KC_C1, 31, KC_C2, 32, KC_C3, 33, KC_C4, 34, KC_C5, 35, KC_C6, 36,
    KC_D1, 41, KC_D2, 42, KC_D3, 43, KC_D4, 44, KC_D5, 45, KC_D6, 46,
    KC_E1, 51, KC_E2, 52, KC_E3, 53, KC_E4, 54, KC_E5, 55, KC_E6, 56,
    KC_F1, 61, KC_F2, 62, KC_F3, 63, KC_F4, 64, KC_F5, 65,
    KC_G1, 71, KC_G2, 72, KC_G3, 73, KC_G4, 74, KC_G5, 75,
    KC_H1, 81, KC_H2, 82, KC_H3, 83, KC_H4, 84, KC_H5, 85,
    KC_I1, 91, KC_I2, 92, KC_I3, 93, KC_I4, 94, KC_I5, 95,
};


// Position (row * 10 + column) -> DMCP key code, 100 entries as the STM32
// boards (dmcp_position_casio[]); in RAM: SwEXE swaps F5 (65) and I5 (95)
enum { MAX_DMCP_POS = 100, POS_F5 = 65, POS_I5 = 95 };
static uint8_t dmcp_position_casio[MAX_DMCP_POS];
static bool    swap_exe_on;             // SwEXE state, set by cg_kbd_swap_exe()


static void dmcp_position_init(bool swap_exe)
// ----------------------------------------------------------------------------
//   Indexed table from dmcp_position[] (code, position pairs), SwEXE applied
// ----------------------------------------------------------------------------
{
    memset(dmcp_position_casio, 0, sizeof(dmcp_position_casio));
    for (unsigned i = 0; i + 1 < sizeof(dmcp_position); i += 2)
        if (dmcp_position[i] && dmcp_position[i + 1] < MAX_DMCP_POS)
            dmcp_position_casio[dmcp_position[i + 1]] = dmcp_position[i];
    if (swap_exe)
    {
        uint8_t f5 = dmcp_position_casio[POS_F5];
        dmcp_position_casio[POS_F5] = dmcp_position_casio[POS_I5];
        dmcp_position_casio[POS_I5] = f5;
    }
}


uint32_t key_DB_to_DM(uint32_t pos)
// ----------------------------------------------------------------------------
//   Position (row * 10 + column) -> DMCP key code, 0 if none
// ----------------------------------------------------------------------------
// SwEXE swaps only the unshifted keys: with Shift or Shift2, F5 and I5 keep
// their own (printed) functions. Used by every reader of the mailbox
// (main_db.cc, key_pop, wait_for_key_press, command.cc)
{
    if (swap_exe_on && (pos == POS_F5 || pos == POS_I5) && cg_kbd_shift_plane())
        pos = pos == POS_F5 ? POS_I5 : POS_F5;
    return pos < MAX_DMCP_POS ? dmcp_position_casio[pos] : 0;
}


static void kbd_event(dbx_key k, bool released)
// ----------------------------------------------------------------------------
//   One event: the key that changed, the other keys held (gint's state)
// ----------------------------------------------------------------------------
{
    st_key_data ev = {};
    unsigned held[3] = { 0, 0, 0 };
    unsigned n = 0;
    for (int gk = 0; gk < 256; gk++)
    {
        dbx_key h = dbx_key_from_gint(gk);
        if (h == KC_NONE || !keydown(gk))
            continue;
        ev.matrix |= uint64_t(1) << key_bit(h);
        if (h != k && n < 3)
            held[n++] = key_position(h);
    }
    ev.key      = key_position(k);
    ev.key1     = held[0];
    ev.key2     = held[1];
    ev.key3     = held[2];
    ev.released = released;
    if (kbd_wr - kbd_rd < KBD_BOX)
        kbd_box[kbd_wr++ % KBD_BOX] = ev;
    kbd_activity = cg_ms;
}


void cg_kbd_init()
// ----------------------------------------------------------------------------
//   gint key -> DB48x key table, empty mailbox
// ----------------------------------------------------------------------------
{
    dbx_keys_init();
    if (!dmcp_position_casio[11])
        dmcp_position_init(false);      // SwEXE applied by cg_kbd_swap_exe()
    clearevents();
    kbd_rd = kbd_wr = 0;
    kbd_sent = 0;
    kbd_activity = cg_ms;
}


int cg_kbd_pump(bool one_press)
// ----------------------------------------------------------------------------
//   gint events -> mailbox; one_press: stop after the first press
// ----------------------------------------------------------------------------
//   one_press while DB48x computes: program::interrupted() looks at the
//   last event (key_tail), the release of EXIT must come at the next call.
//   Returns the number of events added.
{
    unsigned before = kbd_wr;
    for (;;)
    {
        key_event_t ev = pollevent();
        if (ev.type == KEYEV_NONE)
            break;
        dbx_key k = dbx_key_from_gint(ev.key);
        if (ev.type == KEYEV_DOWN)
        {
            // Shift then Shift2 (one after the other): the OS main menu.
            // Power off is Shift EXIT (OffWithImage, DB48x)
            if (ev.key == GK_MENU && cg_kbd_shift_plane() == 1)
            {
                kbd_special = ev.key;
                kbd_activity = cg_ms;
                break;
            }
            if (k != KC_NONE)
            {
                kbd_event(k, false);
                kbd_sent |= uint64_t(1) << key_bit(k);
                if (one_press)
                    break;
            }
        }
        else if (ev.type == KEYEV_UP)
        {
            // A key held when the add-in started (EXE) has no press
            if (k != KC_NONE && (kbd_sent & (uint64_t(1) << key_bit(k))))
            {
                kbd_sent &= ~(uint64_t(1) << key_bit(k));
                kbd_event(k, true);
            }
        }
    }
    return kbd_wr - before;
}


void cg_kbd_swap_exe(int on)
// ----------------------------------------------------------------------------
//   SwEXE (DBxxxx menu): EXE and AC/ON swapped, applied when it changes
// ----------------------------------------------------------------------------
{
    static int last = -1;
    if (on == last)
        return;
    last = on;
    swap_exe_on = on != 0;
    dmcp_position_init(swap_exe_on);
}


int cg_kbd_count()
// ----------------------------------------------------------------------------
//   Events waiting in the mailbox, after reading gint's events
// ----------------------------------------------------------------------------
{
    cg_kbd_pump(false);
    return int(kbd_wr - kbd_rd);
}


int cg_kbd_special()
// ----------------------------------------------------------------------------
//   Shift then Shift2 seen (gint KEY_MENU), then forgotten
// ----------------------------------------------------------------------------
{
    int s = kbd_special;
    kbd_special = 0;
    if (s)
    {
        // The SHIFT release and the keys held go to the OS, not to DB48x
        clearevents();
        kbd_sent = 0;
    }
    return s;
}


uint32_t cg_kbd_last_activity()
// ----------------------------------------------------------------------------
//   cg_ms of the last key event (auto power off)
// ----------------------------------------------------------------------------
{
    return kbd_activity;
}


void reset_auto_off(void)
// ----------------------------------------------------------------------------
//   Restart the auto power off delay
// ----------------------------------------------------------------------------
{
    kbd_activity = cg_ms;
}


// ============================================================================
//
//   Mailbox (ex OS_MAILBOX_xxx on Mb_Keyboard)
//
// ============================================================================

int dbx_kbd_get(st_key_data *ev)
// ----------------------------------------------------------------------------
//   Oldest keyboard event, 0 if there is one
// ----------------------------------------------------------------------------
{
    if (kbd_rd == kbd_wr)
        cg_kbd_pump(false);
    if (kbd_rd == kbd_wr)
        return -1;
    *ev = kbd_box[kbd_rd++ % KBD_BOX];
    return 0;
}


void dbx_kbd_clear(void)
// ----------------------------------------------------------------------------
//   Drop all keyboard events
// ----------------------------------------------------------------------------
{
    kbd_rd = kbd_wr;
}


static int event_code(const st_key_data &ev)
// DMCP code of an event: 0 for a release
{
    return ev.released ? 0 : int(key_DB_to_DM(ev.key));
}


int key_remaining(void)
// ----------------------------------------------------------------------------
//   Number of events in the mailbox
// ----------------------------------------------------------------------------
{
    cg_kbd_pump(true);
    return int(kbd_wr - kbd_rd);
}


int key_empty(void)
// ----------------------------------------------------------------------------
//   1 if the mailbox is empty (releases count as keys)
// ----------------------------------------------------------------------------
{
    cg_lcd_flush(false);                // rows left by a busy DMA
    cg_kbd_pump(true);
    return kbd_rd == kbd_wr;
}


int key_tail(void)
// ----------------------------------------------------------------------------
//   Next event, not removed (0 = release), -1 if none
// ----------------------------------------------------------------------------
{
    if (kbd_rd == kbd_wr)
        cg_kbd_pump(true);
    if (kbd_rd == kbd_wr)
        return -1;
    return event_code(kbd_box[kbd_rd % KBD_BOX]);
}


int key_pop(void)
// ----------------------------------------------------------------------------
//   Next event, removed (0 = release), -1 if none
// ----------------------------------------------------------------------------
{
    st_key_data ev;
    if (dbx_kbd_get(&ev) != 0)
        return -1;
    return event_code(ev);
}


int key_pop_last(void)
// ----------------------------------------------------------------------------
//   Empty the mailbox, return the last event (-1 if it was empty)
// ----------------------------------------------------------------------------
{
    int last = -1;
    for (int k; (k = key_pop()) != -1; )
        last = k;
    return last;
}


void key_pop_all(void)
// ----------------------------------------------------------------------------
//   Empty the mailbox
// ----------------------------------------------------------------------------
{
    cg_kbd_pump(false);
    kbd_rd = kbd_wr;
}


int key_push(int k1)
// ----------------------------------------------------------------------------
//   Declared by the contract, simulator only
// ----------------------------------------------------------------------------
{
    return 0;
}


int runner_get_key(int *repeat)
// ----------------------------------------------------------------------------
//   Non blocking key_pop(), repeat not set (as the STM32 boards)
// ----------------------------------------------------------------------------
{
    if (repeat)
        *repeat = 0;
    return key_pop();
}


static bool any_key_held()
// A key of the DB48x keyboard is held (gint's state)
{
    for (int gk = 0; gk < 256; gk++)
        if (dbx_key_from_gint(gk) != KC_NONE && keydown(gk))
            return true;
    return false;
}


void wait_for_key_release(int tout)
// ----------------------------------------------------------------------------
//   Wait until no key is held, or tout (1/100 s, <= 0: no limit); the
//   pending events are dropped
// ----------------------------------------------------------------------------
{
    uint32_t t0 = cg_ms;
    cg_lcd_flush(true);
    for (;;)
    {
        cg_kbd_pump(false);
        if (!any_key_held())
            break;
        if (tout > 0 && cg_ms - t0 >= uint32_t(tout) * 10)
            break;
        sys_delay(10);
    }
    kbd_rd = kbd_wr;
}


int wait_for_key_press(void)
// ----------------------------------------------------------------------------
//   Key released first, then the code of the next key pressed (0 if none
//   before the auto power off delay)
// ----------------------------------------------------------------------------
{
    int key = 0;
    wait_for_key_release(0);
    uint32_t t0 = cg_ms;
    while (cg_ms - t0 < uint32_t(AutoPowerOffTime) * 1000u)
    {
        dbx_events_t ev = dbx_wait_events(DBX_WAIT_ONLY, 5000);
        if (ev & EV_DBx_KBD)
        {
            st_key_data d;
            while (dbx_kbd_get(&d) == 0)
                if (!d.released)
                    key = int(key_DB_to_DM(d.key));
            if (key)
                break;
        }
    }
    wait_for_key_release(0);
    return key;
}
