#ifndef CRT_PRIVATE_DNS_H
#define CRT_PRIVATE_DNS_H

#include <stddef.h>
#include <stdint.h>

/* What getaddrinfo() uses for a host name: the built-in stub resolver (libc/src/dns.c, Linux and the macOS
 * fallback) or the host's own resolver on Windows (__crt_sys_resolve). Not a public interface. */

#define CRT_DNS_MAX_ADDRESSES 64

struct crt_dns_address {
  int family;              /* AF_INET or AF_INET6 */
  unsigned char bytes[16]; /* network order; 4 bytes used for AF_INET */
  uint32_t scope_id;       /* AF_INET6 only */
};

/* Looks `name` up as A and/or AAAA records as `family` (AF_INET, AF_INET6, AF_UNSPEC) and the AI_ADDRCONFIG bit of
 * `flags` select. Returns 0 with at least one address in destination order, or an EAI_* error. */
int __crt_dns_lookup(const char* name, int family, int flags, struct crt_dns_address* out, size_t capacity,
                     size_t* count);

/* Tests only: servers are read from `resolv_conf` and asked on `port` (host order), and each attempt waits
 * `timeout_ms`. A zero port restores /etc/resolv.conf, port 53 and the default timeout. */
void __crt_dns_set_config_for_test(const char* resolv_conf, uint16_t port, int timeout_ms);

#if defined(CRT_TARGET_OS_WINDOWS)
/* The same contract as __crt_dns_lookup(), answered by Windows (its DNS settings, hosts file and cache). */
int __crt_sys_resolve(const char* name, int family, int flags, struct crt_dns_address* out, size_t capacity,
                      size_t* count);
#endif

#endif
