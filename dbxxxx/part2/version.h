#ifndef VERSION_H
#define VERSION_H

#define DB48X_VERSION      "0.10.0"

#define PROGRAM_NAME       "DB48X"
#define PROGRAM_VERSION    DB48X_VERSION

// ----------------------------------------------------------------------------
//  PARTIE 2 (db48x) : la configuration materielle est dans api/dbx_board.h
// ----------------------------------------------------------------------------
#include "dbx_board.h"

// enable o3 optimisation, d3d code
#define DM42   (1)
#define FIRMWARE   (1)


// Width of the "running" cursor zone in the status bar: LCD_W / DBX_BUSY_WIDTH_DIV
// (at least two 'M' of the header font, see dbx_busy_zone_left)
#define DBX_BUSY_WIDTH_DIV     12

// Optimisations locales du cœur db48x (commenter pour revenir au code upstream)
// DBX_STACK_CACHE  : le nettoyage des temporaires n'invalide que les entrees
//                    concernees du cache d'affichage de la pile (stack.cc, runtime.cc)
// DBX_CONFIG_INDEX : index en RAM des noms de config/*.csv (constants.cc, file_mod.cc)
#define DBX_STACK_CACHE
#define DBX_CONFIG_INDEX

#define HELPINDEX_NAME "/help/db50x.idx"
// version 0.9.15 : help file is bigger now for db50
// DBxxxx (Casio 50-key keyboard): help for the DB50X layout
#define HELPFILE_NAME "/help/db50x.md"

#endif // VERSION_H
