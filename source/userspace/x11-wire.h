#ifndef DSLINUX_X11_WIRE_H
#define DSLINUX_X11_WIRE_H

// SPDX-License-Identifier: GPL-2.0-only
/* A local X11 client that is independent of libX11. */
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static int receive_all(int fd, void *buffer, size_t count)
{
    char *bytes = buffer;
    while (count) {
        struct timeval timeout = { .tv_sec = 10 };
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(fd, &readable);
        int ready = select(fd + 1, &readable, NULL, NULL, &timeout);
        if (ready <= 0) {
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready == 0)
                errno = ETIMEDOUT;
            return -1;
        }
        ssize_t n = read(fd, bytes, count);
        if (n < 0 && errno == EINTR)
            continue;
        if (n == 0)
            errno = ECONNRESET;
        if (n <= 0)
            return -1;
        bytes += n;
        count -= n;
    }
    return 0;
}

static int send_all(int fd, const void *buffer, size_t count)
{
    const char *bytes = buffer;
    while (count) {
        ssize_t n = send(fd, bytes, count, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        bytes += n;
        count -= n;
    }
    return 0;
}

static uint16_t get16(const unsigned char *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static void put16(unsigned char *p, uint16_t n)
{
    p[0] = n;
    p[1] = n >> 8;
}

static void put32(unsigned char *p, uint32_t n)
{
    put16(p, n);
    put16(p + 2, n >> 16);
}

static int connect_local(pid_t server)
{
    struct sockaddr_un addr = {
        .sun_family = AF_UNIX,
        .sun_path = "/tmp/.X11-unix/X0",
    };
    int connection_error = 0;
    for (unsigned attempt = 0; attempt < 160; ++attempt) {
        struct timeval delay = { .tv_sec = 0, .tv_usec = 50000 };
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) {
            perror("x11-probe: create Unix socket");
            return -1;
        }
        if (!connect(fd, (const void *)&addr, sizeof(addr)))
            return fd;
        connection_error = errno;
        close(fd);
        if (server > 0) {
            /* Observe child exit without reaping it or losing its status. */
            siginfo_t status;
            memset(&status, 0, sizeof(status));
            if (!waitid(P_PID, server, &status, WEXITED | WNOHANG | WNOWAIT) && status.si_pid) {
                fputs("x11-probe: Xfbdev exited before connecting\n", stderr);
                return -1;
            }
        }
        if (connection_error != ENOENT && connection_error != ECONNREFUSED &&
            connection_error != EINTR)
            break;
        select(0, NULL, NULL, NULL, &delay);
    }
    fprintf(stderr, "x11-probe: connect to :0: %s\n", strerror(connection_error));
    return -1;
}

#endif
