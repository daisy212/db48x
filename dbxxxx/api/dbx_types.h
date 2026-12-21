// ****************************************************************************
//  dbx_types.h  --  types C purs partages entre partie 1 et partie 2
// ****************************************************************************
//  Ces types etaient definis dans DBx_typedef.h / WA_u585_kbd.h / DBxxxx.h.
//  Ils sont deplaces ici (definition unique) pour que la partie 2 (db48x)
//  puisse les utiliser sans inclure les headers RTOS / HAL / BSP.
//  Regle : uniquement <stdint.h>, <stdbool.h>, <time.h>.
// ****************************************************************************
#ifndef DBX_TYPES_H
#define DBX_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
//   Afficheur : statut driver (ex DBx_typedef.h)
// ---------------------------------------------------------------------------
#define LCD_MESS_STATUS_LENGTH 32
typedef enum {
    LCD_OK = 0,
    LCD_ERROR,
    LCD_BUSY,
    LCD_TIMEOUT,
    LCD_DMA1,
    LCD_DMA2,
    LCD_LTDC,
    LCD_NOT_INIT,
    LCD_LAST,
} LCD_Status_t;


// ---------------------------------------------------------------------------
//   Fuseaux horaires (ex DBx_typedef.h), table 'cities[]' dans DB_time.c
// ---------------------------------------------------------------------------
typedef struct {
    const char *city;
    const char *region;
    int         std_offset_min;
    int         dst_offset_min;
    bool      (*is_dst_func)(time_t);
} CityTimeZone;


// ---------------------------------------------------------------------------
//   Evenement clavier (ex WA_u585_kbd.h), contenu de la mailbox clavier
// ---------------------------------------------------------------------------
typedef struct {
    uint64_t matrix;
    uint8_t  key;
    uint8_t  key3;
    uint8_t  key2;
    uint8_t  key1;
    bool     released;
} st_key_data;


// ---------------------------------------------------------------------------
//   Date / heure format DMCP (ex DBxxxx.h)
// ---------------------------------------------------------------------------
typedef struct {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
} dt_t;

typedef struct {
    uint8_t hour;
    uint8_t min;
    uint8_t sec;
    uint8_t csec;
    uint8_t dow;
} tm_t;

typedef int (*file_sel_fn)(const char *fpath, const char *fname, void *data);

#ifdef __cplusplus
}
#endif

#endif // DBX_TYPES_H
