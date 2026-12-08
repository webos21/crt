# Built-in DNS Resolver

Who answers a host name given to `getaddrinfo()`:

| Host | Resolver |
|---|---|
| Linux | the built-in stub resolver in `libc/src/dns.c` |
| Windows | Windows' own (`GetAddrInfoW`): its DNS servers and VPN rules, hosts file, search suffixes and cache |
| macOS | the system resolver, then the built-in one as an IPv4 fallback |

The consumer that drives this is libcurl
([port notes](../porting/porting_status.md#curl)). Literals, a null node,
`AI_NUMERICHOST` and, on Linux and Windows, `localhost` / `*.localhost`
(RFC 6761) are answered by libc without asking anyone.

On Windows only the addresses and their order are taken from the host. Not
found and no data become `EAI_NODATA`, a temporary failure `EAI_AGAIN`, and
anything else `EAI_FAIL`.

## The built-in resolver

- `AF_UNSPEC` asks for AAAA and A at the same time; `AF_INET` / `AF_INET6` ask
  for one. `AI_ADDRCONFIG` skips a family without a route to a global address
  (a UDP `connect()` to `2000::` / `8.8.8.8`, which sends nothing). All
  addresses are returned, up to 64 per family.
- The servers are the first four `nameserver` lines of `/etc/resolv.conf`, IPv4
  or IPv6; a link-local zone may be a number or an interface name. **There is no
  public fallback:** without a usable line the lookup fails with `EAI_AGAIN`.
- Each of two attempts goes through the servers in order, 5 seconds each (so up
  to 40 seconds if none of four replies), UDP without EDNS. A server that does
  not reply, refuses or fails hands the query to the next; "no such name" is an
  answer. A truncated answer is asked again over TCP to the same server.
- A reply counts only if it comes from the server asked (connected socket) and has
  the query's ID (from `getentropy()`) and question.
- Order: destinations this host can reach first, then RFC 6724 precedence
  (IPv6 before IPv4, except unique-local, 6to4 and Teredo). Only rules 1, 6 and
  10 are implemented.

### Errors

| Outcome | Result |
|---|---|
| at least one address | success |
| name does not exist, or has no address of the family | `EAI_NODATA` |
| no server, no reply, network error, `SERVFAIL`, `NOTIMP`, `REFUSED` | `EAI_AGAIN` |
| `FORMERR`, other reply codes, invalid name | `EAI_FAIL` |

If A and AAAA fail differently, `EAI_AGAIN` wins over `EAI_FAIL`, which wins
over `EAI_NODATA`. These follow Android's
[DnsResolver](https://android.googlesource.com/platform/packages/modules/DnsResolver/).
`EAI_NODATA` for a name that does not exist is known Android behavior; the
mapping function itself was not read while writing this.

### Not covered

No search domains, `options` (timeout, attempts, rotate), cache or
`/etc/hosts`. A host with a local caching resolver such as `systemd-resolved`
gets those from it. A system without `/etc/resolv.conf` cannot resolve names.
Android likewise fails a lookup when no server is configured and assumes none.

## Verification

`libc/tests/dns_client_test.c` (Linux) runs the resolver against servers in the
same process, with its own `resolv.conf` through
`__crt_dns_set_config_for_test()`, which is not part of the public ABI.
`libc/tests/dns_system_test.c` (Windows) asks the OS for this computer's own
addresses. `dns_resolve_test` and `dns_thread_test` use the host's real DNS and
accept an unavailable network unless `CRT_DNS_REQUIRED` is set.
