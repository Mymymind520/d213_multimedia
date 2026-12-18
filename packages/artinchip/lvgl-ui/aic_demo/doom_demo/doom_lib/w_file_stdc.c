//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	WAD I/O functions.
//
//	The IWAD is loaded into RAM once when it is opened and exposed
//	through wad_file_t.mapped: the game then reads lumps straight from
//	memory (W_CacheLumpNum() does not even copy them) and never touches
//	the file system again.
//
//	That is both faster (no flash reads while playing) and much more
//	robust on this target than seeking around a 4 MB file through the
//	buffered stdio layer on top of DFS/FatFs: random seeks in a buffered
//	FILE* were returning no data at all for some lumps.
//
//	When there is not enough RAM the file is read on demand with plain
//	POSIX read()/lseek() instead (no stdio buffering).
//

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "doomtype.h"
#include "i_port.h"
#include "w_file.h"
#include "z_zone.h"

typedef struct
{
    wad_file_t wad;

    // File descriptor, -1 once the whole file is in "data".
    int fd;

    // Whole file in RAM (NULL when reading on demand).
    byte *data;
} stdc_wad_file_t;

extern wad_file_class_t stdc_wad_file;

// Read exactly len bytes, returning 0 on success.
static int read_fully(int fd, byte *dst, size_t len)
{
    size_t done = 0;

    while (done < len)
    {
        ssize_t n = read(fd, dst + done, len - done);

        if (n <= 0)
            return -1;

        done += (size_t)n;
    }

    return 0;
}

static wad_file_t *W_StdC_OpenFile(char *path)
{
    stdc_wad_file_t *result;
    byte *data = NULL;
    off_t size;
    int fd;

    fd = open(path, O_RDONLY);

    if (fd < 0)
    {
        doom_port_log("doom: cannot open %s (errno %d)\n", path, errno);
        return NULL;
    }

    size = lseek(fd, 0, SEEK_END);

    if (size <= 0 || lseek(fd, 0, SEEK_SET) != 0)
    {
        doom_port_log("doom: cannot get the size of %s\n", path);
        close(fd);
        return NULL;
    }

    // Load the whole IWAD into RAM.  Lumps are 4 byte aligned in every
    // IWAD, and malloc() returns at least 4 byte aligned memory, so the
    // game can cast lump data to its structures.

    data = malloc((size_t)size);

    if (data != NULL)
    {
        if (read_fully(fd, data, (size_t)size) == 0)
        {
            close(fd);
            fd = -1;
        }
        else
        {
            doom_port_log("doom: short read while loading %s, "
                          "reading lumps on demand\n", path);
            free(data);
            data = NULL;
            lseek(fd, 0, SEEK_SET);
        }
    }
    else
    {
        doom_port_log("doom: no RAM for %s (%u bytes), "
                      "reading lumps on demand\n", path, (unsigned int)size);
    }

    // Create a new stdc_wad_file_t to hold the file handle.

    result = Z_Malloc(sizeof(stdc_wad_file_t), PU_STATIC, 0);
    result->wad.file_class = &stdc_wad_file;
    result->wad.mapped = data;
    result->wad.length = (unsigned int)size;
    result->fd = fd;
    result->data = data;

    doom_port_log("doom: %s: %u bytes, %s\n", path, (unsigned int)size,
                  data != NULL ? "loaded into RAM" : "read on demand");

    return &result->wad;
}

static void W_StdC_CloseFile(wad_file_t *wad)
{
    stdc_wad_file_t *stdc_wad;

    stdc_wad = (stdc_wad_file_t *) wad;

    if (stdc_wad->fd >= 0)
    {
        close(stdc_wad->fd);
    }

    if (stdc_wad->data != NULL)
    {
        free(stdc_wad->data);
    }

    Z_Free(stdc_wad);
}

// Read data from the specified position in the file into the 
// provided buffer.  Returns the number of bytes read.

size_t W_StdC_Read(wad_file_t *wad, unsigned int offset,
                   void *buffer, size_t buffer_len)
{
    stdc_wad_file_t *stdc_wad;
    size_t done;

    stdc_wad = (stdc_wad_file_t *) wad;

    if (offset >= stdc_wad->wad.length)
        return 0;

    // Do not read past the end of the file.
    if (buffer_len > stdc_wad->wad.length - offset)
        buffer_len = stdc_wad->wad.length - offset;

    // Whole file in RAM: just copy.
    if (stdc_wad->data != NULL)
    {
        memcpy(buffer, stdc_wad->data + offset, buffer_len);
        return buffer_len;
    }

    // Read on demand, without the stdio buffering layer.
    if (lseek(stdc_wad->fd, (off_t)offset, SEEK_SET) != (off_t)offset)
    {
        doom_port_log("doom: WAD seek to %u failed (errno %d)\n",
                      offset, errno);
        return 0;
    }

    done = 0;

    while (done < buffer_len)
    {
        ssize_t n = read(stdc_wad->fd, (byte *)buffer + done,
                         buffer_len - done);

        if (n <= 0)
            break;

        done += (size_t)n;
    }

    if (done < buffer_len)
    {
        doom_port_log("doom: WAD read got %u of %u bytes at offset %u\n",
                      (unsigned int)done, (unsigned int)buffer_len, offset);
    }

    return done;
}


wad_file_class_t stdc_wad_file = 
{
    W_StdC_OpenFile,
    W_StdC_CloseFile,
    W_StdC_Read,
};

