/* Windows: getaddrinfo() asks the host's resolver. "..localmachine" is its own name for this computer's addresses,
 * so no network or DNS server is involved. */
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

static int fail(const char* message, int rc) {
  fprintf(stderr, "dns_system_test: %s (rc=%d %s)\n", message, rc, gai_strerror(rc));
  return 1;
}

static int check_local(int family, int flags) {
  struct addrinfo hints;
  struct addrinfo* result = 0;
  const struct addrinfo* it;
  int rc;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = family;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = flags;
  rc = getaddrinfo("..localmachine", "8080", &hints, &result);
  if (rc != 0 || result == 0) {
    return fail("local machine", rc);
  }
  for (it = result; it != 0; it = it->ai_next) {
    in_port_t port;

    if ((it->ai_family != AF_INET && it->ai_family != AF_INET6) || (family != AF_UNSPEC && it->ai_family != family) ||
        it->ai_socktype != SOCK_STREAM || it->ai_addr->sa_family != it->ai_family) {
      return fail("address family", it->ai_family);
    }
    port = it->ai_family == AF_INET ? ((const struct sockaddr_in*)it->ai_addr)->sin_port
                                    : ((const struct sockaddr_in6*)it->ai_addr)->sin6_port;
    if (port != htons(8080)) {
      return fail("port", 0);
    }
  }
  freeaddrinfo(result);
  return 0;
}

int main(void) {
  struct addrinfo* result = 0;
  char long_name[400];
  int rc;

  if (check_local(AF_UNSPEC, 0) != 0 || check_local(AF_INET, 0) != 0 || check_local(AF_INET, AI_ADDRCONFIG) != 0) {
    return 1;
  }
  /* RFC 6761 reserves .invalid; without a network the resolver can only say "try again". */
  rc = getaddrinfo("name.invalid", "80", 0, &result);
  if ((rc != EAI_NODATA && rc != EAI_AGAIN) || result != 0) {
    return fail("name that does not exist", rc);
  }
  memset(long_name, 'a', sizeof(long_name) - 1);
  long_name[sizeof(long_name) - 1] = 0;
  rc = getaddrinfo(long_name, "80", 0, &result);
  if (rc != EAI_FAIL || result != 0) {
    return fail("name too long", rc);
  }
  printf("dns_system_test: ok\n");
  return 0;
}
