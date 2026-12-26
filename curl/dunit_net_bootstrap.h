/* Native cURL tool startup: use only an existing process-local NET_CONNECT
 * grant from Dunit's boot supervisor. No grant is required for offline use.
 * The stock supervisor protocol is described in docs/sdk/posix-sockets.md.
 * SPDX-License-Identifier: curl
 */
#ifndef DUNIT_CURL_NET_BOOTSTRAP_H
#define DUNIT_CURL_NET_BOOTSTRAP_H
#include <dunit/posix-sockets.h>
#include <dunit/syscall.h>
#include <errno.h>
#include <poll.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static int dunit_curl_number(const char *text, uint32_t *out)
{
  uint32_t value = 0;
  if(!text || !*text)
    return -1;
  for(; *text; ++text) {
    unsigned int digit;
    if(*text < '0' || *text > '9')
      return -1;
    digit = (unsigned int)(*text - '0');
    if(value > (UINT32_MAX - digit) / 10)
      return -1;
    value = value * 10 + digit;
  }
  if(!value)
    return -1;
  *out = value;
  return 0;
}

static int dunit_curl_monotonic(uint64_t *ms)
{
  struct timespec time;
  if(clock_gettime(CLOCK_MONOTONIC, &time))
    return -1;
  *ms = (uint64_t)time.tv_sec * 1000 + (uint64_t)time.tv_nsec / 1000000;
  return 0;
}

static void dunit_curl_close_grant(uint32_t grant)
{
  if(grant) {
    (void)dunit_socket_use_grant(0);
    (void)syscall(SYS_HANDLE_CLOSE, (long)grant, 0L, 0L, 0L, 0L, 0L);
  }
}

static int dunit_curl_network(uint32_t *selected)
{
  const char *identity = getenv("DUNIT_NET_SUPERVISOR");
  uint32_t supervisor, count;
  uint64_t start;
  *selected = 0;
  if(!identity)
    return 0;
  if(dunit_curl_number(identity, &supervisor) ||
     dunit_curl_number(getenv("DUNIT_NET_COUNT"), &count) || count != 1) {
    errno = EINVAL;
    return -1;
  }
  if(dunit_curl_monotonic(&start))
    return -1;
  for(;;) {
    uint8_t bytes[256];
    uint32_t sender = 0, attachment = 0;
    uint64_t now;
    long size;
    if(dunit_curl_monotonic(&now))
      return -1;
    if(now < start || now - start >= 30000) {
      errno = ETIMEDOUT;
      return -1;
    }
    size = syscall(SYS_IPC_RECEIVE_HANDLE, (long)bytes, (long)sizeof bytes,
                   (long)&sender, (long)&attachment, 0L, 0L);
    if(size < 0) {
      if(errno != EAGAIN && errno != EINTR)
        return -1;
      if(poll(NULL, 0, 20) < 0 && errno != EINTR)
        return -1;
      continue;
    }
    if(attachment) {
      if(syscall(SYS_HANDLE_CLOSE, (long)attachment, 0L, 0L, 0L, 0L, 0L) < 0)
        return -1;
      continue;
    }
    if(sender == supervisor && size == 4) {
      uint32_t grant = (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 |
                       (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
      if(!grant) {
        errno = EACCES;
        return -1;
      }
      if(dunit_socket_use_grant(grant))
        return -1;
      *selected = grant;
      return 0;
    }
  }
}
#endif
