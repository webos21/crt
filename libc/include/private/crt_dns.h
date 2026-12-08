#ifndef CRT_PRIVATE_DNS_H
#define CRT_PRIVATE_DNS_H

#include <stddef.h>
#include <stdint.h>

/* The built-in stub resolver behind getaddrinfo() (libc/src/dns.c). Not a public interface. */

#define CRT_DNS_MAX_ADDRESSES 64

struct crt_dns_address {
  int family;              /* AF_INET or AF_INET6 */
  unsigned char bytes[16]; /* network order; 4 bytes used for AF_INET */
};

/* Looks `name` up as A and/or AAAA records as `family` (AF_INET, AF_INET6, AF_UNSPEC) and the AI_ADDRCONFIG bit of
 * `flags` select. Returns 0 with at least one address in destination order, or an EAI_* error. */
int __crt_dns_lookup(const char* name, int family, int flags, struct crt_dns_address* out, size_t capacity,
                     size_t* count);

/* Tests only: queries go to this server (address in network order, port in host order) and each attempt waits
 * `timeout_ms`. A zero port restores the configured server and the default timeout. */
void __crt_dns_set_server_for_test(uint32_t address, uint16_t port, int timeout_ms);

#endif
