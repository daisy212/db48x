// ****************************************************************************
//  dbx_api.h  --  CONTRAT entre la partie 1 (bas niveau) et la partie 2 (db48x)
// ****************************************************************************
//
//   PARTIE 1 : BSP_WA_u585, DBxxxx, DeviceSupport, CoreSupport, SEGGER, Setup,
//              weact_bsp, FS (emFile), USB-D, IP, embOS
//   PARTIE 2 : db48x/  (db48x_0.x.y + fonts + couche de portage DMCP)
//
//   Sens partie 1 -> partie 2 : UN point d'entree
//        void DBx_Task_App(void);      tache embOS "App task" (DBx_main.c)
//     + 1 rappel optionnel (defini __weak dans la partie 1) :
//        int  DBx_App_TimeZone(void);
//
//   Sens partie 2 -> partie 1 : uniquement les fonctions declarees ici.
//
//   Regles :
//     - ce fichier n'inclut que des headers C standard + dbx_board.h/dbx_types.h
//     - aucun type embOS (OS_*), emFile (FS_*), HAL (HAL_*, GPIO...), SEGGER
//     - la partie 1 inclut aussi ce fichier (via DBxxxx.h) : le compilateur
//       verifie ainsi que les definitions correspondent aux declarations.
// ****************************************************************************
#ifndef DBX_API_H
#define DBX_API_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#include "dbx_board.h"
#include "dbx_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ===========================================================================
//   1. Points d'entree / rappels implementes par la PARTIE 2
// ===========================================================================
void DBx_Task_App(void);                                // tache application (prio 80)
int  DBx_App_TimeZone(void);                            // index dans cities[], weak = 5


// ===========================================================================
//   2. Evenements de la tache application (retour de dbx_wait_events)
// ===========================================================================
typedef uint32_t dbx_events_t;

#define EV_DBx_KBD          (0x1<<0)
#define EV_DBx_SYS          (0x2)
#define EV_DBx_WAKEUP       (0x4)
#define EV_DBx_USB_CON      (0x8)
#define EV_DBx_USB_DIS      (0x10)
#define EV_DBx_RESET        (0x20)
#define EV_DBx_POFF         (0x40)
#define EV_DBx_PON          (0x80)
#define EV_DBx_LCD          (0x100)
#define EV_DBx_PB_PA0       (0x200)
#define EV_DBx_LPTIM1       (0x400)
#define EV_DBx_FORMAT       (0x800)
#define EV_DBx_RTC          (0x1000)
#define EV_DBx_AllKeyRel    (0x2000)        // not used
#define EV_DBx_RTCALA       (0x4000)

// Mode d'attente pour dbx_wait_events (valeur ecrite dans StopMode2_enable)
#define DBX_WAIT_ONLY       (0x00)          // attente sans stop mode
#define DBX_WAIT_STOP2      (0x01)          // stop 2 autorise, pas d'extinction
#define DBX_WAIT_STOP2_POFF (0xff)          // stop 2 + extinction auto autorisee

// Attend un evenement de la tache app (clavier, rtc, usb, reset...), au plus
// max_wait ms. Remplace l'ancien coeur de power_check() (DBxxxx.c).
dbx_events_t dbx_wait_events(uint8_t wait_mode, uint32_t max_wait);

// Synchronisation au demarrage (ex OS_EVENT_GetBlocked / OS_EVENT_Set)
void dbx_wait_lcd_kbd_ready(void);      // attend EV_db_lcd_kbd_ready
void dbx_signal_app_ready(void);        // EV_db_app_ready + USB_Start

// Sections critiques (ex OS_TASK_EnterRegion / OS_TASK_LeaveRegion)
void dbx_critical_enter(void);
void dbx_critical_leave(void);


// ===========================================================================
//   3. Traces RTT (implementees dans DBxxxx.c)
// ===========================================================================
#define DL_display      (1<<0)
#define DL_keyboard     (1<<1)
#define DL_low_power    (1<<2)
#define DL_timers       (1<<3)
#define DL_rtc          (1<<4)
#define DL_usb          (1<<5)
#define DL_FS           (1<<6)
#define DL_clock        (1<<7)      // clock registers (SystemClock_Config_P160, USB HSE)
#define DL_ALL          (0xffffffff)

extern uint32_t current_printf_level;

void RTT_vprintf(const char *sFormat, ...);
void RTT_vprintf_L(uint32_t level, const char *sFormat, ...);
void RTT_vprintf_cr_time(const char *sFormat, ...);
void RTT_vprintf_cr_time_fct(const char *sFctName, const char *sFormat, ...);
void RTT_vprintf_cr_time_fct_level(const char *sFctName, uint32_t level, const char *sFormat, ...);
void dbx_rtt_drain(uint32_t max_ms);     // debug : RTT buffer read by the J-Link before STOP2

#ifndef RTT_vprintf_cr_T_F
#define RTT_vprintf_cr_time_f(rec, fmt, ...)    do {RTT_vprintf_cr_time_fct(#rec, fmt, ##__VA_ARGS__);} while(0)
#define RTT_vprintf_cr_T_F(...)                 RTT_vprintf_cr_time_f(__VA_ARGS__)
#endif
#ifndef RTT_vprintf_cr_T_F_L
#define RTT_vprintf_cr_time_f_lev(rec, level, fmt, ...)  do {RTT_vprintf_cr_time_fct_level(#rec, level, fmt, ##__VA_ARGS__);} while(0)
#define RTT_vprintf_cr_T_F_L(...)               RTT_vprintf_cr_time_f_lev(__VA_ARGS__)
#endif


// ===========================================================================
//   4. Etat / alimentation
// ===========================================================================
extern uint32_t db_calc_state;
#define calc_state      db_calc_state

extern int32_t  AutoPowerOffTime;       // secondes
extern uint32_t vbat;                   // mV, derniere mesure

void     dbx_set_power_params(int32_t auto_off_s, int32_t cpu_mhz);
void     dbx_set_stop_mode(uint8_t wait_mode);   // ex StopMode2_enable = x
void     dbx_request_power_off(void);   // ex OS_TASKEVENT_Set(&TKBD, EV_KPo_ReqPOff)
void     dbx_system_reset(void);        // ex OS_TASK_Delay(100); NVIC_SystemReset()
uint32_t dbx_cpu_clock_hz(void);        // ex SystemCoreClock
int      sys_free_mem(void);            // DMCP name (core variables.cc) : free C heap, in the board BSP

uint32_t ReadBatVoltage(void);
uint32_t read_power_voltage(void);
int      get_lowbat_state(void);
int      get_vbat(void);
int      usb_powered(void);
void     reset_auto_off(void);
int      dbx_read_temperature(int32_t *temp);    // ex RV3032_ReadTemp, 0 = ok

// Error_Handler, DBX_HAL, DBX_HAL_RTT, DBX_FAIL : api/dbx_err.h


// ===========================================================================
//   5. Temps, RTC, timers (compatibilite DMCP)
// ===========================================================================
void     rtc_read(tm_t *tm, dt_t *dt);
void     rtc_write(tm_t *tm, dt_t *dt);
int64_t  rtc_GetTimeMs(bool local);

uint32_t sys_current_ms(void);
uint32_t sys_ellapsed_ms(uint32_t start);
uint64_t UT_current_ms(void);
void     sys_delay(uint32_t ms_delay);


// Alarme A du RTC interne (reveil pour rafraichissement periodique)
bool     RTC3_AlarmAfterMs(uint32_t delay_ms);
bool     RTC3_AlarmACancel(void);
extern uint32_t RTC_AlmA_Delay_ms32;

// Table des fuseaux horaires (DB_time.c)
extern CityTimeZone cities[];


// ===========================================================================
//   6. Clavier
// ===========================================================================
int      dbx_kbd_get(st_key_data *ev);  // ex OS_MAILBOX_Get(&Mb_Keyboard,..) 0 = recu
void     dbx_kbd_clear(void);           // ex OS_MAILBOX_Clear(&Mb_Keyboard)
uint32_t key_DB_to_DM(uint32_t key);
extern const uint8_t dmcp_position[100];

#ifndef KB_DB_REPEAT_FIRST
#define KB_DB_REPEAT_FIRST  (1000)
#define KB_DB_REPEAT_PERIOD (100)
#endif

int      key_empty(void);
int      key_remaining(void);
int      key_push(int k1);          // declare mais non implemente (SIMULATOR seulement)
int      key_tail(void);
int      key_pop(void);
int      key_pop_last(void);
void     key_pop_all(void);
int      runner_get_key(int *repeat);
void     wait_for_key_release(int tout);
int      wait_for_key_press(void);       // returns the DMCP key code pressed (KEY_xxx)


// ===========================================================================
//   7. Afficheur (le handle hlcd reste prive a la partie 1)
// ===========================================================================
extern const char LCD_Status_Desc[LCD_LAST][LCD_MESS_STATUS_LENGTH];

uint8_t     *LCD_GetFramebuffer(void);
uint32_t     LCD_GetFramebuffer_size(void);
void         dbx_lcd_mark_dirty(uint16_t x_min, uint16_t y_min, uint16_t x_max, uint16_t y_max);
LCD_Status_t dbx_lcd_update(bool force_full_redraw, bool wait_for_dma_end, bool fast_mode);
LCD_Status_t dbx_lcd_set_pixel(uint16_t x, uint16_t y, int32_t pixel);
void         dbx_lcd_set_backlight(uint16_t bl_lev);
void         dbx_lcd_set_backlight_time(int32_t bl_time_s);   // 0 : backlight only while running

// Buzzer (no-op when the board has none, DBX_HAS_BUZZER = 0)
void         dbx_buzzer_start(uint32_t freq_mhz);   // frequency in milli-hertz
void         dbx_buzzer_stop(void);

LCD_Status_t lcd_clear_buf(void);
LCD_Status_t lcd_refresh(void);
LCD_Status_t lcd_refresh_dma(void);
LCD_Status_t lcd_refresh_wait(void);
LCD_Status_t lcd_forced_refresh(void);
LCD_Status_t lcd_refresh_lines(int ln, int cnt);


// ===========================================================================
//   8. Fichiers (emFile encapsule ; le type FS_FILE reste prive a la partie 1)
// ===========================================================================
typedef void *dbx_file_t;

#define DBX_SEEK_SET   0
#define DBX_SEEK_CUR   1
#define DBX_SEEK_END   2

#define DBX_FERR_OK             0
#define DBX_FERR_FILE_IS_OPEN   1       // fichier deja ouvert

int         dbx_fopen(const char *name, const char *mode, dbx_file_t *f);  // 0 = ok
int         dbx_fclose(dbx_file_t f);
uint32_t    dbx_fread(void *buf, uint32_t size, uint32_t n, dbx_file_t f);
uint32_t    dbx_fwrite(const void *buf, uint32_t size, uint32_t n, dbx_file_t f);
int         dbx_fseek(dbx_file_t f, int32_t offset, int whence);
int32_t     dbx_ftell(dbx_file_t f);
int         dbx_fremove(const char *name);                         // 0 = ok
const char *dbx_ferror_text(int err);

// Liste des fichiers d'un repertoire (ex FS_FindFirstFile / FS_FindNextFile)
//   dir : chemin, '/' ou '\\' acceptes (ex "/state")
//   ext : filtre sur l'extension, sans tenir compte de la casse (ex ".48S"), NULL = tout
//   fn  : appelee pour chaque fichier retenu (pas les repertoires), avec le nom
//         complet (extension comprise) ; retourner non zero pour arreter
// Retour : nombre de fichiers transmis a fn (>= 0), ou < 0 si repertoire illisible
typedef int (*dbx_dir_fn)(const char *name, uint32_t size, void *ctx);
int         dbx_dir_list(const char *dir, const char *ext, dbx_dir_fn fn, void *ctx);

// Liste de toutes les entrees d'un repertoire, fichiers et sous-repertoires
// ("." et ".." exclus) : fn recoit is_dir = 1 pour un repertoire.
// Retour : nombre d'entrees transmises a fn (>= 0), ou < 0 si repertoire illisible
typedef int (*dbx_dir_entry_fn)(const char *name, uint32_t size, int is_dir, void *ctx);
int         dbx_dir_entries(const char *dir, dbx_dir_entry_fn fn, void *ctx);

// Repertoires (chemins '/' ou '\\', ex "data/prog") : 0 = ok
int         dbx_mkdir(const char *dir);         // un seul niveau, parent existant
int         dbx_rmdir(const char *dir);         // repertoire vide uniquement
int         dbx_is_dir(const char *path);       // 1 si path est un repertoire existant

// Volume par defaut (NOR QSPI), en Ko (1024 octets)
uint32_t    dbx_disk_free_kb(void);             // espace libre (peut etre lent : parcours de la FAT)
uint32_t    dbx_disk_size_kb(void);             // taille totale
int         dbx_disk_format(void);              // high-level format + standard dirs, 0 = ok
int         dbx_flash_id(uint8_t id[3], uint32_t *p_mbit); // NOR JEDEC ID, SFDP size (0 if none) read at reset, 0 = ok
const char *dbx_flash_name(void);               // "MT25QL128", "IS25LP128F"... from the JEDEC ID, NULL if unknown

int Check_Disk(void);

#ifdef __cplusplus
}
#endif

#endif // DBX_API_H
