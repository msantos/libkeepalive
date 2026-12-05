#!/usr/bin/env bats

setup() {
  TEST_TMPDIR="$(mktemp -d)"

  cat << 'EOF' > "$TEST_TMPDIR/early.c"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static int get_keepalive(int fd) {
  int v = 0;
  socklen_t n = sizeof(v);
  if (getsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &v, &n) < 0)
    return -1;
  return v;
}

__attribute__((constructor)) static void early(void) {
  struct sockaddr_in addr = {0};
  int s, c;

  addr.sin_family = AF_INET;
  addr.sin_port = htons(0);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  s = socket(AF_INET, SOCK_STREAM, 0);
  fprintf(stderr, "socket: SO_KEEPALIVE=%d\n", get_keepalive(s));

  bind(s, (struct sockaddr *)&addr, sizeof(addr));
  listen(s, 1);
  fprintf(stderr, "listen: SO_KEEPALIVE=%d\n", get_keepalive(s));
  close(s);

  c = socket(AF_INET, SOCK_STREAM, 0);
  connect(c, (struct sockaddr *)&addr, sizeof(addr));
  fprintf(stderr, "connect: SO_KEEPALIVE=%d\n", get_keepalive(c));
  close(c);
}
EOF

  echo 'int main(void) { return 0; }' > "$TEST_TMPDIR/main.c"

  ${CC:-cc} -shared -fPIC -o "$TEST_TMPDIR/libearly.so" "$TEST_TMPDIR/early.c"
  ${CC:-cc} -o "$TEST_TMPDIR/m" "$TEST_TMPDIR/main.c" \
    -Wl,--no-as-needed -L"$TEST_TMPDIR" -learly -Wl,-rpath,'$ORIGIN'
}

teardown() {
  rm -rf "$TEST_TMPDIR"
}

@test "libkeepalive: early constructor init" {
  run env LD_PRELOAD=./libkeepalive.so "$TEST_TMPDIR/m"
  cat << EOF
--- output
$output
--- output
EOF

  [ "$status" -eq 0 ]
  [[ $output =~ "connect: SO_KEEPALIVE=1" ]]
}

@test "libkeepalive_listen: early constructor init" {
  run env LD_PRELOAD=./libkeepalive_listen.so "$TEST_TMPDIR/m"
  cat << EOF
--- output
$output
--- output
EOF

  [ "$status" -eq 0 ]
  [[ $output =~ "listen: SO_KEEPALIVE=1" ]]
}

@test "libkeepalive_socket: early constructor init" {
  run env LD_PRELOAD=./libkeepalive_socket.so "$TEST_TMPDIR/m"
  cat << EOF
--- output
$output
--- output
EOF

  [ "$status" -eq 0 ]
  [[ $output =~ "socket: SO_KEEPALIVE=1" ]]
}
