/* Copyright (c) 2023-2026, Michael Santos <michael.santos@gmail.com>
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/socket.h>
#include <sys/types.h>

#include "keepalive.h"

static int (*sys_socket)(int domain, int type, int protocol);
#pragma GCC diagnostic ignored "-Wpedantic"
int __attribute__((visibility("default"))) socket(int domain, int type,
                                                  int protocol);
#pragma GCC diagnostic warning "-Wpedantic"

static keepalive_t opt = {0};
static pthread_once_t ka_once = PTHREAD_ONCE_INIT;

static void ka_setup(void) {
  const char *err;

  char *env_debug;
  char *env_tcp_keepidle;
  char *env_tcp_keepcnt;
  char *env_tcp_keepintvl;
  char *env_tcp_user_timeout;
  char *env_tcp_syncnt;
  char *env_tcp_defer_accept;
  char *env_tcp_maxseg;
  char *env_tcp_window_clamp;

  env_debug = getenv("LIBKEEPALIVE_DEBUG");
  env_tcp_keepidle = getenv("TCP_KEEPIDLE");
  env_tcp_keepcnt = getenv("TCP_KEEPCNT");
  env_tcp_keepintvl = getenv("TCP_KEEPINTVL");
  env_tcp_user_timeout = getenv("TCP_USER_TIMEOUT");
  env_tcp_syncnt = getenv("TCP_SYNCNT");
  env_tcp_defer_accept = getenv("TCP_DEFER_ACCEPT");
  env_tcp_maxseg = getenv("TCP_MAXSEG");
  env_tcp_window_clamp = getenv("TCP_WINDOW_CLAMP");

  keepalive_init(&opt);

  if (env_debug)
    opt.debug = 1;

  if (env_tcp_keepidle)
    opt.tcp_keepidle = atoi(env_tcp_keepidle);

  if (env_tcp_keepcnt)
    opt.tcp_keepcnt = atoi(env_tcp_keepcnt);

  if (env_tcp_keepintvl)
    opt.tcp_keepintvl = atoi(env_tcp_keepintvl);

  if (env_tcp_user_timeout)
    opt.tcp_user_timeout = atoi(env_tcp_user_timeout);

  if (env_tcp_syncnt)
    opt.tcp_syncnt = atoi(env_tcp_syncnt);

  if (env_tcp_defer_accept)
    opt.tcp_defer_accept = atoi(env_tcp_defer_accept);

  if (env_tcp_maxseg)
    opt.tcp_maxseg = atoi(env_tcp_maxseg);

  if (env_tcp_window_clamp)
    opt.tcp_window_clamp = atoi(env_tcp_window_clamp);

  /* TCP_KEEPIDLE + TCP_KEEPINTVL * TCP_KEEPCNT */
  if (opt.tcp_user_timeout < 0)
    opt.tcp_user_timeout =
        (opt.tcp_keepidle + opt.tcp_keepintvl * opt.tcp_keepcnt) * 1000;

  (void)dlerror();
#pragma GCC diagnostic ignored "-Wpedantic"
  sys_socket = dlsym(RTLD_NEXT, "socket");
#pragma GCC diagnostic warning "-Wpedantic"
  err = dlerror();

  if (err != NULL)
    (void)fprintf(stderr, "libkeepalive:dlsym (socket): %s\n", err);
}

/* Normal initialization at load time (runs as a DT_INIT_ARRAY entry). */
static void __attribute__((constructor)) ka_constructor(void) {
  (void)pthread_once(&ka_once, ka_setup);
}

int socket(int domain, int type, int protocol) {
  int fd;
  int oerrno = errno;

  /* May be called before ka_constructor() has run. */
  (void)pthread_once(&ka_once, ka_setup);

  if (sys_socket == NULL) {
    errno = ENOSYS;
    return -1;
  }

  fd = sys_socket(domain, type, protocol);

  switch (domain) {
  case AF_INET:
    break;
  case AF_INET6:
    break;
  default:
    return fd;
  }

  if (fd == -1) {
    return fd;
  }

  (void)keepalive(fd, &opt);
  errno = oerrno;

  return fd;
}
