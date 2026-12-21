// ****************************************************************************
//  file.cc                                                       DB48X project
// ****************************************************************************
//
//   File Description:
//
//      Abstract interface for the zany DMCP filesystem
//
//
//
//
//
//
//
// ****************************************************************************
//   (C) 2023 Christophe de Dinechin <christophe@dinechin.org>
//   This software is licensed under the terms outlined in LICENSE.txt
// ****************************************************************************
//   This file is part of DB48X.
//
//   DB48X is free software: you can redistribute it and/or modify
//   it under the terms outlined in the LICENSE.txt file
//
//   DB48X is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// ****************************************************************************


#include "file.h"

 
#include "ff_ifc.h"
#include "recorder.h"
#include "text.h"
#include "utf8.h"

#include <unistd.h>
#include <string.h>

#include "version.h"
// PARTIE 2 : SEGGER_RTT.h / FS.h retires -> api/dbx_api.h (via file.h -> dmcp.h)



RECORDER(file,          16, "File operations");
RECORDER(file_error,    16, "File errors");


// The one and only open file in DMCP...
file *file::current = nullptr;
file* file::open_files[MAX_FILE] = { nullptr };

// ============================================================================
//
//   DMCP wrappers
//
// ============================================================================


// Stubs __SEGGER_RTL_X_file_open/close/seek : deplaces dans DBxxxx/dbx_api.c (partie 1)



#if USE_EmFile

int file::allocate_slot() {
    for (int i = 0; i < MAX_FILE; i++)
        if (!open_files[i])
            return i;
    return -1;
}

// DBxxxx : compteurs de mesure (chargement d'etat, cf. sysmenu.cc)
uint32_t dbx_fs_opens = 0;      // fichiers ouverts
uint32_t dbx_fs_reads = 0;      // appels dbx_fread (lectures)

// DBX_CONFIG_INDEX : index des noms de config/*.csv (constants.cc)
#ifdef DBX_CONFIG_INDEX
void dbx_cindex_invalidate();

static void dbx_config_touched(cstring path)
{
    if (path && strstr(path, "config"))
        dbx_cindex_invalidate();
}
#else
static inline void dbx_config_touched(cstring) {}
#endif // DBX_CONFIG_INDEX

// ----------------------------------------------------------------------------
//   DBxxxx : lecture par blocs
// ----------------------------------------------------------------------------
//   db48x lit les fichiers octet par octet (aide, config/*.csv, etats). Un
//   dbx_fread par octet coute cher : la recherche d'un nom dans
//   config/library.csv (25 Ko en 0.10) relit tout le fichier a chaque nom.
//   Un bloc de DBX_RB_SIZE octets par fichier ouvert en lecture.
//   Invariant : position physique du fichier = base + len.
#ifndef DBX_RB_SIZE
#define DBX_RB_SIZE 512
#endif

struct dbx_rbuf
{
    uint32_t base;                      // position fichier de buf[0]
    uint16_t len;                       // octets valides
    uint16_t idx;                       // prochain octet a lire
    bool     on;                        // fichier ouvert en lecture
    uint8_t  buf[DBX_RB_SIZE];
};
static dbx_rbuf dbx_rbufs[MAX_FILE];

static inline dbx_rbuf *rbuf_of(int slot, dbx_file_t data)
{
    if (!data || slot < 0 || slot >= MAX_FILE || !dbx_rbufs[slot].on)
        return nullptr;
    return &dbx_rbufs[slot];
}


int file::rb_getc()
{
    if (!data)
        return EOF;
    dbx_rbuf *rb = rbuf_of(slot, data);
    if (!rb)
    {
        unsigned char c;
        dbx_fs_reads++;
        return dbx_fread(&c, 1, 1, data) == 1 ? int(c) : EOF;
    }
    if (rb->idx >= rb->len)
    {
        rb->base += rb->len;
        rb->idx   = 0;
        dbx_fs_reads++;
        size_t n  = dbx_fread(rb->buf, 1, DBX_RB_SIZE, data);
        rb->len   = n <= DBX_RB_SIZE ? uint16_t(n) : 0;
        if (!rb->len)
            return EOF;
    }
    return rb->buf[rb->idx++];
}


uint file::rb_tell()
{
    if (!data)
        return 0;
    if (dbx_rbuf *rb = rbuf_of(slot, data))
        return rb->base + rb->idx;
    return dbx_ftell(data);
}


void file::rb_seek(uint off)
{
    if (!data)
        return;
    dbx_rbuf *rb = rbuf_of(slot, data);
    if (rb && off >= rb->base && off <= rb->base + rb->len)
    {
        rb->idx = uint16_t(off - rb->base);     // dans le bloc : pas d'appel FS
        return;
    }
    dbx_fseek(data, off, DBX_SEEK_SET);
    if (rb)
    {
        rb->base = off;
        rb->len  = 0;
        rb->idx  = 0;
    }
}


void file::rb_sync()
{
    if (dbx_rbuf *rb = rbuf_of(slot, data))
    {
        uint32_t pos = rb->base + rb->idx;
        if (rb->idx != rb->len)
            dbx_fseek(data, pos, DBX_SEEK_SET);
        rb->base = pos;
        rb->len  = 0;
        rb->idx  = 0;
    }
}

#endif                          // SIMULATOR




file::file()
// ----------------------------------------------------------------------------
//   Construct a file object
// ----------------------------------------------------------------------------
    : data(), name(), closed(), previous(nullptr), slot(-1), writing(), xlate()
{}


file::file(cstring path, mode wrmode)
// ----------------------------------------------------------------------------
//   Construct a file object for writing
// ----------------------------------------------------------------------------
    : file()
{
    open(path, wrmode);
}


file::file(text_p name, mode wrmode)
// ----------------------------------------------------------------------------
//   Open a file from a text value
// ----------------------------------------------------------------------------
    : file()
{
    if (name)
    {
        static char buf[80];
        size_t len  = 0;
        utf8   path = name->value(&len);
        if (len < sizeof(buf))
        {
            memcpy(buf, path, len);
            buf[len] = 0;
            open(buf, wrmode);
        }
        else
        {
            rt.file_name_too_long_error();
        }
    }
}


file::~file()
// ----------------------------------------------------------------------------
//   Close the help file
// ----------------------------------------------------------------------------
{
    close();
}


void file::open(cstring path, mode wrmode)
// ----------------------------------------------------------------------------
//    Open a file for reading
// ----------------------------------------------------------------------------
{
    //bool reading = wrmode == READING;
    bool reading = wrmode == READING || wrmode == READING_BINARY;
    bool append  = wrmode == APPEND;
    writing      = append || wrmode == WRITING;
/*
    previous     = current;
    if (previous)
        previous->close(false);
    current = this;
*/
slot = allocate_slot();
if (slot < 0) {
   RTT_vprintf_cr_time( "Too many open files (max %d)", MAX_FILE);
    rt.too_many_open_files_error();
    return;
}
open_files[slot] = this;

    name = path;

#if (SIMULATOR & ! USE_EmFile)
   if (wrmode == READING_BINARY)
        data = fopen(path, "rb");
    else
        data = fopen(path, reading ? "rb" : append ? "ab" : "wb");
    if (!data)
    {
        record(file_error, "Error %s opening %s", strerror(errno), path);
        current = nullptr;
    }
#elif USE_EmFile
   char  n_name[256]={0};
   uint32_t ii =0;

// ctring = const char *
    for (cstring p = path; *p; p++){
      if (*p == '/' ) {n_name[ii] = '\\';}
      else        n_name[ii] = *p;
      ii++;
   }
   if (!reading)
      dbx_config_touched(path);     // ecriture dans config/ : index a refaire
   int err = dbx_fopen(n_name, reading ? "r" : append ? "a" : "w+", &data);

   //DL_FS

//   RTT_vprintf_cr_time( "open : %s => %s, slot %d", n_name,  err ? dbx_ferror_text(err): "ok", slot);
   RTT_vprintf_cr_T_F_L(open, DL_FS, "open : %s => %s, slot %d", n_name,  err ? dbx_ferror_text(err): "ok", slot);
   dbx_fs_opens++;
   dbx_rbufs[slot].on   = !err && reading;
   dbx_rbufs[slot].base = 0;
   dbx_rbufs[slot].len  = 0;
   dbx_rbufs[slot].idx  = 0;
   if (err){
      open_files[slot]=nullptr;
      if (DBX_FERR_FILE_IS_OPEN == err)
         rt.file_access_denied_error();
      else
         rt.file_not_found_error();
   }
   f_eof = false;
#else // !SIMULATOR
    if (writing)
        sys_disk_write_enable(1);

    BYTE    mode = (reading  ? FA_READ
                    : append ? (FA_WRITE | FA_OPEN_APPEND)
                             : (FA_WRITE | FA_CREATE_ALWAYS));
    FRESULT ok   = f_open(&data, path, mode);
    data.err = ok;
    if (ok != FR_OK)
    {
        data.flag = 0;
        sys_disk_write_enable(0);
        current = nullptr;
    }
#endif // SIMULATOR
}


void file::reopen()
// ----------------------------------------------------------------------------
//   Reopen file from saved data
// ----------------------------------------------------------------------------
{
    open(name, writing ? APPEND : READING);
    if (valid() && !writing)
        seek(closed);
}


void file::close(bool reopen)
// ----------------------------------------------------------------------------
//    Close the help file
// ----------------------------------------------------------------------------
{
    if (valid())
    {
#if (SIMULATOR & ! USE_EmFile)
        closed = ftell(data);
        fclose(data);
        data = nullptr;
#elif USE_EmFile

        closed = rb_tell();
        if (slot >= 0 && slot < MAX_FILE)
            dbx_rbufs[slot].on = false;
        dbx_fclose(data);
        data = nullptr;
//      RTT_vprintf_cr_time( "close : %s, slot %d ", name, slot);
        RTT_vprintf_cr_T_F_L(close, DL_FS, "close : %s, slot %d ", name, slot);
#else
        closed = ftell(data);
        fclose(data);
        sys_disk_write_enable(0);
        data.flag = 0;
#endif // SIMULATOR
    }

/*
    current = nullptr;

    if (previous && reopen)
    {
        previous->reopen();
        previous = nullptr;
    }
*/

// Remove from open table
   if (slot >= 0 && slot < MAX_FILE) {
      open_files[slot] = nullptr;
   }
   slot = -1;
}


bool file::put(unicode cp)
// ----------------------------------------------------------------------------
//   Emit a unicode character in the file
// ----------------------------------------------------------------------------
{
    byte   buffer[4];
    size_t count = utf8_encode(cp, buffer);

#if (SIMULATOR & ! USE_EmFile)
    return fwrite(buffer, 1, count, data) == count;

#elif  USE_EmFile
    f_eof =  dbx_fwrite(buffer, 1, count, data) != count;
    return !f_eof;

#else
    UINT bw = 0;
    return f_write(&data, buffer, count, &bw) == FR_OK && bw == count;
#endif
}


bool file::put(char c)
// ----------------------------------------------------------------------------
//   Emit a single character in the file
// ----------------------------------------------------------------------------
{
#if (SIMULATOR & ! USE_EmFile)
    return fwrite(&c, 1, 1, data) == 1;
#elif  USE_EmFile
    f_eof =  dbx_fwrite(&c, 1, 1, data) != 1;
    return !f_eof;

#else
    UINT bw = 0;
    return f_write(&data, &c, 1, &bw) == FR_OK && bw == 1;
#endif
}


bool file::write(const char *buf, size_t len)
// ----------------------------------------------------------------------------
//   Emit a buffer to a file
// ----------------------------------------------------------------------------
{
#if (SIMULATOR & ! USE_EmFile)
    return fwrite(buf, 1, len, data) == len;
#elif  USE_EmFile
    f_eof =  dbx_fwrite(buf, 1, len, data) != len;
    return !f_eof;
#else
    UINT bw = 0;
    return f_write(&data, buf, len, &bw) == FR_OK && bw == len;
#endif
}


bool file::read(char *buf, size_t len)
// ----------------------------------------------------------------------------
//   Read data from a file
// ----------------------------------------------------------------------------
{
#if (SIMULATOR & ! USE_EmFile)
    return fread(buf, 1, len, data) == len;
#elif  USE_EmFile

    rb_sync();
    dbx_fs_reads++;
    size_t got = dbx_fread(buf, 1, len, data);
    f_eof = got != len;
    if (dbx_rbuf *rb = rbuf_of(slot, data))
        rb->base += got;
    return !f_eof;
#else
    UINT bw = 0;
    return f_read(&data, buf, len, &bw) == FR_OK && bw == len;
#endif
}


char file::getchar()
// ----------------------------------------------------------------------------
//   Read char code at offset
// ----------------------------------------------------------------------------
{
#if USE_EmFile
   unsigned char c;
    if (data == NULL) {
      f_eof = true;
      c = 0;
        return c;
    }
    int r = rb_getc();
    if (r == EOF) {
      f_eof = true;
      c = 0;
        return c;
    }
    c = (unsigned char) r;
   f_eof = false;
   return (int)c;
#else
    int c = valid() ? fgetc(data) : 0;
    if (c == EOF)
        c = 0;
    return c;
#endif
}


unicode file::get()
// ----------------------------------------------------------------------------
//   Read UTF8 code at offset
// ----------------------------------------------------------------------------
{
    unicode code = valid() ? rb_getc() : unicode(EOF);
    if (code == unicode(EOF)){
      f_eof = true;
       return 0;
   }
      if (xlate && (code == '<' || code == '>' || code == '-'))
    {
        uint    offs = rb_tell();
        unicode next = valid() ? rb_getc() : unicode(EOF);
        if (code == '<' && next == '<')
            return L'«';
        else if (code == '>' && next == '>')
            return L'»';
        else if (code == '-' && next == '>')
            return L'→';
        seek(offs);
    }
    if (code & 0x80)
    {
        // Reference: Wikipedia UTF-8 description
        if ((code & 0xE0)      == 0xC0)
            code = ((code & 0x1F)        <<  6)
                |  (rb_getc() & 0x3F);
        else if ((code & 0xF0) == 0xE0)
            code = ((code & 0xF)         << 12)
                |  ((rb_getc() & 0x3F) <<  6)
                |   (rb_getc() & 0x3F);
        else if ((code & 0xF8) == 0xF0)
            code = ((code & 0xF)         << 18)
                |  ((rb_getc() & 0x3F) << 12)
                |  ((rb_getc() & 0x3F) << 6)
                |   (rb_getc() & 0x3F);
    }
    return code;
}


uint file::find(unicode cp)
// ----------------------------------------------------------------------------
//    Find a given code point in file looking forward
// ----------------------------------------------------------------------------
//    Return position right before code point, position file right after it
{
    unicode c;
    uint    off;
    do
    {
        off = rb_tell();
        c   = get();
    } while (c && c != cp);
    return off;
}


uint file::find(unicode cp1, unicode cp2)
// ----------------------------------------------------------------------------
//    Find a given code point in file looking forward
// ----------------------------------------------------------------------------
//    Return position right before code point, position file right after it
{
    unicode c;
    uint    off;
    bool    in = false;
    do
    {
        off = rb_tell();
        c   = get();
    } while (c && c != cp1 && (c != cp2 || (in = !in)));
    return off;
}


unicode file::help_section_char()
// ----------------------------------------------------------------------------
//    Character starting the next line for help UP section scan (raw bytes)
// ----------------------------------------------------------------------------
{
    uint pos = position();
    int  raw = valid() ? rb_getc() : EOF;
    if (raw == '\r')
    {
        rb_seek(pos + 1);
        raw = valid() ? rb_getc() : EOF;
    }
    if (raw == '\n')
    {
        seek(pos);
        return '\n';
    }
    seek(pos);
    return raw == EOF ? 0 : unicode(raw);

}

uint file::rfind(unicode  cp)
// ----------------------------------------------------------------------------
//    Find a given code point in file looking backward
// ----------------------------------------------------------------------------
//    Return position right before code point, position file right after it
{
    uint    off = rb_tell();
    unicode c;
    do
    {
        if (off == 0)
            break;
        rb_seek(--off);
        c = get();
    }
    while (c != cp);
    return off;
}


uint file::rfind(unicode  cp1, unicode cp2)
// ----------------------------------------------------------------------------
//    Find a given code point in file looking backward
// ----------------------------------------------------------------------------
//    Return position right before code point, position file right after it
{
    uint    off = rb_tell();
    unicode c;
    bool    in = false;
    do
    {
        if (off == 0)
            break;
        rb_seek(--off);
        c = get();
    }
    while (c != cp1 && (c != cp2 || (in = !in)));
    return off;
}


cstring file::error(int err) const
// ----------------------------------------------------------------------------
//   Return error from error code
// ----------------------------------------------------------------------------
{
#ifdef SIMULATOR
    return strerror(err);
#elif  USE_EmFile
   return dbx_ferror_text(err);
#else
    switch (err)
    {
    case FR_OK:
        return nullptr;

#define ERROR(name, msg)
#define FRROR(name, msg, sys)   case FR_##sys: return msg; break;
#include "errors.tbl"

    default: break;
    }
    return "Unkown error";
#endif // SIMULATOR
}


cstring file::error() const
// ----------------------------------------------------------------------------
//   Return error from errno or data.err
// ----------------------------------------------------------------------------
{
#ifdef SIMULATOR
    return error(errno);

#elif  USE_EmFile
    return error(errno);
#else
    return error(data.err);
#endif
}


bool file::unlink(text_p name)
// ----------------------------------------------------------------------------
//   Purge (unlink) a file
// ----------------------------------------------------------------------------
{
    char   buf[80];
    size_t len  = 0;
    utf8   path = name->value(&len);
    if (len < sizeof(buf))
    {
        memcpy(buf, path, len);
        buf[len] = 0;
        return unlink(buf);
    }
    rt.file_name_too_long_error();
    return false;
//#endif
}


bool file::unlink(cstring file)
// ----------------------------------------------------------------------------
//   Purge (unlink) a file
// ----------------------------------------------------------------------------
{
#if (SIMULATOR & ! USE_EmFile)
    return ::unlink(file) == 0;
#elif  USE_EmFile
  dbx_config_touched(file);
  return dbx_fremove(file) == DBX_FERR_OK;
#else // !SIMULATOR
    return f_unlink(file) == FR_OK;
#endif // SIMULATOR
}


cstring file::extension(cstring path)
// ----------------------------------------------------------------------------
//   Extract the extension of the given path
// ----------------------------------------------------------------------------
{
    cstring ext = nullptr;
    if (path)
    {
        for (cstring p = path; *p; p++)
        {
            if (*p == '\\' || *p == '/')
                ext = nullptr;
            else if (*p == '.')
                ext = p;
        }
    }
    return ext;
}


cstring file::basename(cstring path)
// ----------------------------------------------------------------------------
//   Extract the basename for the given path
// ----------------------------------------------------------------------------
{
    for (cstring p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            path = p + 1;
    return path;
}


