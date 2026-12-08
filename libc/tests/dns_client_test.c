/* The built-in resolver against DNS servers of this process on loopback addresses, so no network is involved. */
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <private/crt_dns.h>

#define TYPE_A 1
#define TYPE_CNAME 5
#define TYPE_AAAA 28
#define BIG_COUNT 40

/* The same port on: 127.0.0.1 (answers), ::1 (answers, if the host has it), 127.0.0.2 (never replies) and
 * 127.0.0.3 (always SERVFAIL). Nothing listens on 127.0.0.4. */
static int udp_fd = -1;
static int tcp_fd = -1;
static int udp6_fd = -1;
static int tcp6_fd = -1;
static int silent_fd = -1;
static int fail_fd = -1;
static int failed_queries;
static char config_path[] = "/tmp/dns_client_test.XXXXXX";
static int stopping;
static int udp_a_queries;
static int udp_aaaa_queries;
static int tcp_queries;
static int dropped;

static int fail(const char* message, int rc) {
  fprintf(stderr, "dns_client_test: %s (rc=%d %s)\n", message, rc, gai_strerror(rc));
  return 1;
}

/* --- server --------------------------------------------------------- */

struct reply {
  unsigned char bytes[2048];
  size_t length;
};

/* The query's header and question turned into a response with the given RCODE. */
static void reply_begin(struct reply* reply, const unsigned char* query, size_t question_end, int rcode) {
  memcpy(reply->bytes, query, question_end);
  reply->bytes[2] = 0x81;
  reply->bytes[3] = (unsigned char)(0x80 | rcode);
  reply->length = question_end;
}

static void reply_record(struct reply* reply, int type, const void* data, size_t size) {
  unsigned char* out = reply->bytes + reply->length;

  out[0] = 0xc0; /* the name: a pointer to the question */
  out[1] = 12;
  out[2] = 0;
  out[3] = (unsigned char)type;
  out[4] = 0;
  out[5] = 1; /* IN */
  out[6] = out[7] = out[8] = 0;
  out[9] = 60; /* TTL */
  out[10] = 0;
  out[11] = (unsigned char)size;
  memcpy(out + 12, data, size);
  reply->length += 12 + size;
  reply->bytes[7] = (unsigned char)(reply->bytes[7] + 1);
}

static void reply_address(struct reply* reply, int type, const char* text) {
  unsigned char data[16];

  inet_pton(type == TYPE_A ? AF_INET : AF_INET6, text, data);
  reply_record(reply, type, data, type == TYPE_A ? 4 : 16);
}

static void question_name(const unsigned char* query, size_t length, char* name, size_t size) {
  size_t pos = 12;
  size_t out = 0;

  while (pos < length && query[pos] != 0 && out + query[pos] + 2 < size) {
    if (out != 0) {
      name[out++] = '.';
    }
    memcpy(name + out, query + pos + 1, query[pos]);
    out += query[pos];
    pos += 1 + (size_t)query[pos];
  }
  name[out] = 0;
}

/* Fills `replies` (at most 3) with what the server sends back, in order; returns how many. */
static int answer(const unsigned char* query, size_t length, int over_tcp, struct reply* replies) {
  char name[256];
  struct reply* reply = &replies[0];
  size_t end = 12;
  int type;

  if (length < 17) {
    return 0;
  }
  while (end < length && query[end] != 0) {
    end += 1 + (size_t)query[end];
  }
  if (end + 5 > length) {
    return 0;
  }
  type = query[end + 2];
  end += 5;
  question_name(query, length, name, sizeof(name));
  if (over_tcp) {
    __atomic_add_fetch(&tcp_queries, 1, __ATOMIC_SEQ_CST);
  } else {
    __atomic_add_fetch(type == TYPE_A ? &udp_a_queries : &udp_aaaa_queries, 1, __ATOMIC_SEQ_CST);
  }

  reply_begin(reply, query, end, 0);
  if (strcmp(name, "both.test") == 0) {
    reply_address(reply, type, type == TYPE_A ? "127.0.0.1" : "::1");
  } else if (strcmp(name, "order.test") == 0) {
    reply_address(reply, type, type == TYPE_A ? "127.0.0.1" : "fc00::1");
  } else if (strcmp(name, "v6.test") == 0) {
    if (type == TYPE_AAAA) {
      reply_address(reply, type, "2001:db8::6");
    }
  } else if (strcmp(name, "v4.test") == 0) {
    if (type == TYPE_A) {
      reply_address(reply, type, "192.0.2.4");
    }
  } else if (strcmp(name, "alias.test") == 0) {
    static const unsigned char target[] = {1, 'x', 4, 't', 'e', 's', 't', 0};
    reply_record(reply, TYPE_CNAME, target, sizeof(target));
    if (type == TYPE_A) {
      reply_address(reply, type, "192.0.2.5");
    }
  } else if (strcmp(name, "big.test") == 0) {
    if (type == TYPE_A) {
      if (!over_tcp) {
        reply->bytes[2] |= 0x02; /* TC, with nothing in the answer */
      } else {
        int i;
        for (i = 0; i < BIG_COUNT; ++i) {
          unsigned char data[4] = {198, 51, 100, 0};
          data[3] = (unsigned char)(i + 1);
          reply_record(reply, TYPE_A, data, sizeof(data));
        }
      }
    }
  } else if (strcmp(name, "missing.test") == 0) {
    reply_begin(reply, query, end, 3);
  } else if (strcmp(name, "broken.test") == 0) {
    reply_begin(reply, query, end, 2);
  } else if (strcmp(name, "formerr.test") == 0) {
    reply_begin(reply, query, end, 1);
  } else if (strcmp(name, "half.test") == 0) {
    if (type == TYPE_AAAA) {
      reply_begin(reply, query, end, 2);
    } else {
      reply_address(reply, type, "192.0.2.7");
    }
  } else if (strcmp(name, "spoof.test") == 0) {
    const char* wrong = type == TYPE_A ? "203.0.113.66" : "2001:db8::bad";
    reply_address(&replies[0], type, wrong);
    replies[0].bytes[1] ^= 0x55; /* another query's ID */
    reply_begin(&replies[1], query, end, 0);
    reply_address(&replies[1], type, wrong);
    replies[1].bytes[13] ^= 0x01; /* another name */
    reply_begin(&replies[2], query, end, 0);
    reply_address(&replies[2], type, type == TYPE_A ? "192.0.2.8" : "2001:db8::8");
    replies[2].bytes[13] ^= 0x20; /* the same name in another case */
    return 3;
  } else if (strcmp(name, "retry.test") == 0) {
    if (__atomic_add_fetch(&dropped, 1, __ATOMIC_SEQ_CST) == 1) {
      return 0;
    }
    reply_address(reply, type, "192.0.2.9");
  } else {
    return 0; /* silent.test */
  }
  return 1;
}

static void serve_udp(int server_fd) {
  unsigned char query[512];
  struct reply replies[3];
  struct sockaddr_in6 peer; /* large enough for either family */
  socklen_t peer_size = sizeof(peer);
  ssize_t n = recvfrom(server_fd, query, sizeof(query), 0, (struct sockaddr*)&peer, &peer_size);
  int count, i;

  if (n <= 12) {
    return;
  }
  if (server_fd == fail_fd) {
    __atomic_add_fetch(&failed_queries, 1, __ATOMIC_SEQ_CST);
    query[2] = 0x81;
    query[3] = 0x82; /* SERVFAIL */
    sendto(server_fd, query, (size_t)n, 0, (struct sockaddr*)&peer, peer_size);
    return;
  }
  count = answer(query, (size_t)n, 0, replies);
  for (i = 0; i < count; ++i) {
    sendto(server_fd, replies[i].bytes, replies[i].length, 0, (struct sockaddr*)&peer, peer_size);
  }
}

static void serve_tcp(int listener) {
  unsigned char query[514];
  struct reply replies[3];
  unsigned char prefix[2];
  size_t have = 0;
  int fd = accept(listener, 0, 0);

  if (fd < 0) {
    return;
  }
  while (have < 2 || have < 2 + (size_t)((query[0] << 8) | query[1])) {
    ssize_t n = recv(fd, query + have, sizeof(query) - have, 0);
    if (n <= 0) {
      close(fd);
      return;
    }
    have += (size_t)n;
  }
  if (answer(query + 2, have - 2, 1, replies) == 1) {
    prefix[0] = (unsigned char)(replies[0].length >> 8);
    prefix[1] = (unsigned char)replies[0].length;
    /* In pieces, so the client has to reassemble. */
    send(fd, prefix, 1, 0);
    send(fd, prefix + 1, 1, 0);
    send(fd, replies[0].bytes, 20, 0);
    send(fd, replies[0].bytes + 20, replies[0].length - 20, 0);
  }
  close(fd);
}

static void* server(void* unused) {
  (void)unused;
  while (!__atomic_load_n(&stopping, __ATOMIC_SEQ_CST)) {
    struct pollfd entries[5];
    int i;

    entries[0].fd = udp_fd;
    entries[1].fd = udp6_fd; /* poll() skips a negative descriptor */
    entries[2].fd = fail_fd;
    entries[3].fd = tcp_fd;
    entries[4].fd = tcp6_fd;
    for (i = 0; i < 5; ++i) {
      entries[i].events = POLLIN;
      entries[i].revents = 0;
    }
    if (poll(entries, 5, 50) <= 0) {
      continue;
    }
    for (i = 0; i < 5; ++i) {
      if (entries[i].revents & POLLIN) {
        if (i < 3) {
          serve_udp(entries[i].fd);
        } else {
          serve_tcp(entries[i].fd);
        }
      }
    }
  }
  return 0;
}

static int bind_ipv4(int type, uint32_t host, uint16_t port) {
  struct sockaddr_in address;
  int fd = socket(AF_INET, type, 0);

  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(host);
  address.sin_port = htons(port);
  if (fd >= 0 && (bind(fd, (struct sockaddr*)&address, sizeof(address)) != 0 ||
                  (type == SOCK_STREAM && listen(fd, 4) != 0))) {
    close(fd);
    fd = -1;
  }
  return fd;
}

static int bind_ipv6_loopback(int type, uint16_t port) {
  struct sockaddr_in6 address;
  int fd = socket(AF_INET6, type, 0);

  memset(&address, 0, sizeof(address));
  address.sin6_family = AF_INET6;
  address.sin6_addr = in6addr_loopback;
  address.sin6_port = htons(port);
  if (fd >= 0 && (bind(fd, (struct sockaddr*)&address, sizeof(address)) != 0 ||
                  (type == SOCK_STREAM && listen(fd, 4) != 0))) {
    close(fd);
    fd = -1;
  }
  return fd;
}

static void close_servers(void) {
  int* fds[] = {&udp_fd, &tcp_fd, &udp6_fd, &tcp6_fd, &silent_fd, &fail_fd};
  size_t i;

  for (i = 0; i < sizeof(fds) / sizeof(fds[0]); ++i) {
    if (*fds[i] >= 0) {
      close(*fds[i]);
      *fds[i] = -1;
    }
  }
}

/* One port that is free on every address used. */
static int open_servers(uint16_t* port) {
  int attempt;

  for (attempt = 0; attempt < 20; ++attempt) {
    struct sockaddr_in address;
    socklen_t size = sizeof(address);

    udp_fd = bind_ipv4(SOCK_DGRAM, INADDR_LOOPBACK, 0);
    if (udp_fd < 0 || getsockname(udp_fd, (struct sockaddr*)&address, &size) != 0) {
      return -1;
    }
    *port = ntohs(address.sin_port);
    tcp_fd = bind_ipv4(SOCK_STREAM, INADDR_LOOPBACK, *port);
    silent_fd = bind_ipv4(SOCK_DGRAM, INADDR_LOOPBACK + 1, *port);
    fail_fd = bind_ipv4(SOCK_DGRAM, INADDR_LOOPBACK + 2, *port);
    if (tcp_fd >= 0 && silent_fd >= 0 && fail_fd >= 0) {
      udp6_fd = bind_ipv6_loopback(SOCK_DGRAM, *port);
      tcp6_fd = bind_ipv6_loopback(SOCK_STREAM, *port);
      return 0;
    }
    close_servers();
  }
  return -1;
}

/* Replaces the resolver configuration read by the next lookup. */
static int configure(const char* text, uint16_t port, int timeout_ms) {
  FILE* file = fopen(config_path, "w");

  if (file == 0 || fputs(text, file) < 0 || fclose(file) != 0) {
    return -1;
  }
  __crt_dns_set_config_for_test(config_path, port, timeout_ms);
  return 0;
}

/* --- client --------------------------------------------------------- */

static int lookup(const char* name, int family, struct addrinfo** out) {
  struct addrinfo hints;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = family;
  hints.ai_socktype = SOCK_STREAM;
  *out = 0;
  return getaddrinfo(name, "8080", &hints, out);
}

static int list_length(const struct addrinfo* it) {
  int count = 0;

  for (; it != 0; it = it->ai_next) {
    ++count;
  }
  return count;
}

static int is_address(const struct addrinfo* it, const char* expected) {
  char text[INET6_ADDRSTRLEN];
  const void* address;
  in_port_t port;

  if (it == 0 || it->ai_socktype != SOCK_STREAM) {
    return 0;
  }
  if (it->ai_family == AF_INET) {
    address = &((const struct sockaddr_in*)it->ai_addr)->sin_addr;
    port = ((const struct sockaddr_in*)it->ai_addr)->sin_port;
  } else {
    address = &((const struct sockaddr_in6*)it->ai_addr)->sin6_addr;
    port = ((const struct sockaddr_in6*)it->ai_addr)->sin6_port;
  }
  return port == htons(8080) && inet_ntop(it->ai_family, address, text, sizeof(text)) != 0 &&
         strcmp(text, expected) == 0;
}

static int has_address(const struct addrinfo* it, const char* expected) {
  for (; it != 0; it = it->ai_next) {
    if (is_address(it, expected)) {
      return 1;
    }
  }
  return 0;
}

/* A lookup that must give exactly one address. */
static int expect_one(const char* name, int family, const char* expected) {
  struct addrinfo* result;
  int rc = lookup(name, family, &result);

  if (rc != 0 || list_length(result) != 1 || !is_address(result, expected)) {
    freeaddrinfo(result);
    return fail(name, rc);
  }
  freeaddrinfo(result);
  return 0;
}

static int expect_error(const char* name, int family, int expected) {
  struct addrinfo* result;
  int rc = lookup(name, family, &result);

  if (rc != expected || result != 0) {
    freeaddrinfo(result);
    return fail(name, rc);
  }
  return 0;
}

static int run_server_selection(uint16_t port) {
  /* Comments and other keywords are skipped; a server that refuses, stays silent or fails hands over. */
  configure("# comment\nsearch corp.test\n\tnameserver\t127.0.0.4\r\nnameserver 127.0.0.1\r\n", port, 5000);
  if (expect_one("v4.test", AF_UNSPEC, "192.0.2.4") != 0) {
    return fail("after a server that refuses", 0);
  }
  configure("nameserver 127.0.0.2\nnameserver 127.0.0.1\n", port, 200);
  if (expect_one("v4.test", AF_UNSPEC, "192.0.2.4") != 0) {
    return fail("after a silent server", 0);
  }
  failed_queries = 0;
  configure("nameserver 127.0.0.3\nnameserver 127.0.0.1\n", port, 5000);
  if (expect_one("v4.test", AF_INET, "192.0.2.4") != 0 || failed_queries != 1) {
    return fail("after SERVFAIL", failed_queries);
  }
  /* "No such name" is an answer: the next server is not asked. */
  failed_queries = 0;
  configure("nameserver 127.0.0.1\nnameserver 127.0.0.3\n", port, 5000);
  if (expect_error("missing.test", AF_UNSPEC, EAI_NODATA) != 0 || failed_queries != 0) {
    return fail("NXDOMAIN is final", failed_queries);
  }
  /* Only the first four servers are used. */
  configure("nameserver 127.0.0.4\nnameserver 127.0.0.4\nnameserver 127.0.0.4\nnameserver 127.0.0.4\n"
            "nameserver 127.0.0.1\n", port, 200);
  if (expect_error("v4.test", AF_INET, EAI_AGAIN) != 0) {
    return 1;
  }
  /* No server means no lookup: there is no public fallback. */
  udp_a_queries = udp_aaaa_queries = 0;
  configure("search corp.test\nnameserver not-an-address\nnameserver ::1%nosuchinterface\n", port, 200);
  if (expect_error("v4.test", AF_UNSPEC, EAI_AGAIN) != 0 || udp_a_queries + udp_aaaa_queries != 0) {
    return fail("no usable server", 0);
  }
  __crt_dns_set_config_for_test("/nonexistent/resolv.conf", port, 200);
  if (expect_error("v4.test", AF_UNSPEC, EAI_AGAIN) != 0 || udp_a_queries + udp_aaaa_queries != 0) {
    return fail("no configuration file", 0);
  }
  if (udp6_fd < 0 || tcp6_fd < 0) {
    printf("dns_client_test: no ::1, IPv6 server cases skipped\n");
    return 0;
  }
  configure("nameserver ::1\n", port, 5000);
  tcp_queries = 0;
  if (expect_one("v4.test", AF_UNSPEC, "192.0.2.4") != 0) {
    return fail("IPv6 server", 0);
  }
  {
    struct addrinfo* result;
    int rc = lookup("big.test", AF_INET, &result);
    if (rc != 0 || list_length(result) != BIG_COUNT || tcp_queries != 1) {
      return fail("TCP to an IPv6 server", rc);
    }
    freeaddrinfo(result);
  }
  configure("nameserver ::1%lo\n", port, 5000);
  if (expect_one("v4.test", AF_INET, "192.0.2.4") != 0) {
    return fail("server with an interface zone", 0);
  }
  return 0;
}

static int run(uint16_t port) {
  struct addrinfo* result;
  char long_label[80];
  int rc;

  rc = lookup("both.test", AF_UNSPEC, &result);
  if (rc != 0 || list_length(result) != 2 || !has_address(result, "127.0.0.1") || !has_address(result, "::1")) {
    return fail("A and AAAA", rc);
  }
  freeaddrinfo(result);
  /* A reachable IPv4 destination goes before a unique-local IPv6 one (or an unreachable one). */
  rc = lookup("order.test", AF_UNSPEC, &result);
  if (rc != 0 || list_length(result) != 2 || !is_address(result, "127.0.0.1") ||
      !is_address(result->ai_next, "fc00::1")) {
    return fail("order", rc);
  }
  freeaddrinfo(result);

  udp_a_queries = udp_aaaa_queries = 0;
  if (expect_one("both.test", AF_INET, "127.0.0.1") != 0 || udp_aaaa_queries != 0) {
    return fail("AF_INET asks for A only", 0);
  }
  udp_a_queries = udp_aaaa_queries = 0;
  if (expect_one("both.test", AF_INET6, "::1") != 0 || udp_a_queries != 0) {
    return fail("AF_INET6 asks for AAAA only", 0);
  }

  if (expect_one("v6.test", AF_UNSPEC, "2001:db8::6") != 0 || expect_one("v4.test", AF_UNSPEC, "192.0.2.4") != 0 ||
      expect_one("alias.test", AF_UNSPEC, "192.0.2.5") != 0 || expect_one("half.test", AF_UNSPEC, "192.0.2.7") != 0 ||
      expect_one("spoof.test", AF_INET, "192.0.2.8") != 0 ||
      expect_one("spoof.test", AF_INET6, "2001:db8::8") != 0) {
    return 1;
  }

  tcp_queries = 0;
  rc = lookup("big.test", AF_UNSPEC, &result);
  if (rc != 0 || list_length(result) != BIG_COUNT || !has_address(result, "198.51.100.1") ||
      !has_address(result, "198.51.100.40") || tcp_queries != 1) {
    return fail("truncated answer over TCP", rc);
  }
  freeaddrinfo(result);

  if (expect_error("v4.test", AF_INET6, EAI_NODATA) != 0 || expect_error("missing.test", AF_UNSPEC, EAI_NODATA) != 0 ||
      expect_error("broken.test", AF_UNSPEC, EAI_AGAIN) != 0 ||
      expect_error("formerr.test", AF_UNSPEC, EAI_FAIL) != 0 || expect_error("a..test", AF_UNSPEC, EAI_FAIL) != 0) {
    return 1;
  }
  memset(long_label, 'a', 64);
  strcpy(long_label + 64, ".test");
  if (expect_error(long_label, AF_UNSPEC, EAI_FAIL) != 0) {
    return 1;
  }

  udp_a_queries = 0;
  configure("nameserver 127.0.0.1\n", port, 100);
  if (expect_error("silent.test", AF_INET, EAI_AGAIN) != 0 || udp_a_queries != 2) {
    return fail("two attempts without a reply", udp_a_queries);
  }
  configure("nameserver 127.0.0.1\n", port, 1000);
  if (expect_one("retry.test", AF_INET, "192.0.2.9") != 0 || run_server_selection(port) != 0) {
    return 1;
  }

  udp_a_queries = udp_aaaa_queries = 0;
  rc = lookup("app.localhost", AF_UNSPEC, &result);
  if (rc != 0 || list_length(result) != 2 || !is_address(result, "::1") ||
      !is_address(result->ai_next, "127.0.0.1") || udp_a_queries + udp_aaaa_queries != 0) {
    return fail("localhost without a query", rc);
  }
  freeaddrinfo(result);
  return 0;
}

int main(void) {
  pthread_t thread;
  uint16_t port = 0;
  int status;
  int fd = mkstemp(config_path);

  if (fd < 0 || close(fd) != 0 || open_servers(&port) != 0 || pthread_create(&thread, 0, server, 0) != 0) {
    return fail("server", EAI_SYSTEM);
  }
  configure("nameserver 127.0.0.1\n", port, 5000);
  status = run(port);
  __atomic_store_n(&stopping, 1, __ATOMIC_SEQ_CST);
  pthread_join(thread, 0);
  close_servers();
  unlink(config_path);
  if (status == 0) {
    printf("dns_client_test: ok\n");
  }
  return status;
}
