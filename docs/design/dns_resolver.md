# Built-in DNS Resolver

`getaddrinfo()` resolves names on Linux and Windows with the stub resolver in
`libc/src/dns.c`. macOS asks its system resolver first and uses this one only
as an IPv4 fallback. The consumer that drives it is libcurl
([port notes](../porting/porting_status.md#curl)).

## What a lookup does

- Literals, a null node, `AI_NUMERICHOST` and, on Linux and Windows,
  `localhost` / `*.localhost` (RFC 6761) are answered without a query.
- `AF_UNSPEC` asks for AAAA and A at the same time; `AF_INET` / `AF_INET6` ask
  for one. `AI_ADDRCONFIG` skips a family without a route to a global address
  (a UDP `connect()` to `2000::` / `8.8.8.8`, which sends nothing). All
  addresses are returned, up to 64 per family.
- One server, two attempts of 5 seconds, UDP without EDNS. A truncated answer
  is asked again over TCP.
- A reply counts only if it comes from the server (connected socket) and has
  the query's ID (from `getentropy()`) and question.
- Order: destinations this host can reach first, then RFC 6724 precedence
  (IPv6 before IPv4, except unique-local, 6to4 and Teredo). Only rules 1, 6 and
  10 are implemented.

## Errors

| Outcome | Result |
|---|---|
| at least one address | success |
| name does not exist, or has no address of the family | `EAI_NODATA` |
| no reply, network error, `SERVFAIL`, `NOTIMP`, `REFUSED` | `EAI_AGAIN` |
| `FORMERR`, other reply codes, invalid name | `EAI_FAIL` |

If A and AAAA fail differently, `EAI_AGAIN` wins over `EAI_FAIL`, which wins
over `EAI_NODATA`. These follow Android's
[DnsResolver](https://android.googlesource.com/platform/packages/modules/DnsResolver/).
`EAI_NODATA` for a name that does not exist is known Android behavior; the
mapping function itself was not read while writing this.

## Server selection and what is missing

The server is the first IPv4 `nameserver` of `/etc/resolv.conf`, otherwise
`8.8.8.8`. Windows has no such file, so **every name looked up on Windows,
private ones included, goes to `8.8.8.8`**. An IPv6-only or second server is
not used.

There is no search-domain handling, cache or hosts file. Before adding search
domains or a cache, the resolver has to take the host's configured servers
(on Windows through IPHLPAPI) and must not send a name expanded with a private
suffix to a public fallback.

## Verification

`libc/tests/dns_client_test.c` (Linux, Windows) runs the resolver against a
server in the same process through `__crt_dns_set_server_for_test()`, which is
not part of the public ABI. `dns_resolve_test` and `dns_thread_test` use the
host's real DNS and accept an unavailable network unless `CRT_DNS_REQUIRED` is
set.
