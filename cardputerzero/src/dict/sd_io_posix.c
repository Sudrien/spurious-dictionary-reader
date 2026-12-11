/*
 * sd_io_posix.c -- ../m5tab5/main/sd_io.h on the CardputerZero (and the
 * desktop simulator): pread() with a 64-bit off_t. The Tab5's is
 * m5tab5/main/sd_io_fatfs.c; test/stardict's sd_io_stdio.c is the same
 * idea with fseeko().
 *
 * SPDX-License-Identifier: MIT
 */
#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L
#include "sd_io.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

struct sd_file {
    int fd;
    uint64_t size;
};

sd_file_t* sd_file_open(const char* path) {
    struct stat st;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return NULL;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return NULL;
    }
    sd_file_t* f = malloc(sizeof *f);
    if (!f) {
        close(fd);
        return NULL;
    }
    f->fd = fd;
    f->size = (uint64_t)st.st_size;
    return f;
}

void sd_file_close(sd_file_t* f) {
    if (!f)
        return;
    close(f->fd);
    free(f);
}

uint64_t sd_file_size(const sd_file_t* f) {
    return f ? f->size : 0;
}

size_t sd_file_read(sd_file_t* f, uint64_t off, size_t len, void* dst) {
    if (!f || off >= f->size)
        return 0;
    size_t done = 0;
    while (done < len) {
        ssize_t n = pread(f->fd, (char*)dst + done, len - done, (off_t)(off + done));
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            return 0;
        if (n == 0)
            break;
        done += (size_t)n;
    }
    return done;
}
