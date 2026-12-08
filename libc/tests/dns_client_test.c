/* The built-in resolver against a DNS server of this process on 127.0.0.1, so no network is involved. */
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <private/crt_dns.h>

#define TYPE_A 1
#define TYPE_CNAME 5
#define TYPE_AAAA 28
#define BIG_COUNT 40

static int udp_fd = -1;
static int tcp_fd = -1;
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

static void serve_udp(void) {
  unsigned char query[512];
  struct reply replies[3];
  struct sockaddr_in peer;
  socklen_t peer_size = sizeof(peer);
  ssize_t n = recvfrom(udp_fd, query, sizeof(query), 0, (struct sockaddr*)&peer, &peer_size);
  int count, i;

  if (n <= 0) {
    return;
  }
  count = answer(query, (size_t)n, 0, replies);
  for (i = 0; i < count; ++i) {
    sendto(udp_fd, replies[i].bytes, replies[i].length, 0, (struct sockaddr*)&peer, peer_size);
  }
}

static void serve_tcp(void) {
  unsigned char query[514];
  struct reply replies[3];
  unsigned char prefix[2];
  size_t have = 0;
  int fd = accept(tcp_fd, 0, 0);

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
    struct pollfd entries[2];

    entries[0].fd = udp_fd;
    entries[1].fd = tcp_fd;
    entries[0].events = entries[1].events = POLLIN;
    entries[0].revents = entries[1].revents = 0;
    if (poll(entries, 2, 50) <= 0) {
      continue;
    }
    if (entries[0].revents & POLLIN) {
      serve_udp();
    }
    if (entries[1].revents & POLLIN) {
      serve_tcp();
    }
  }
  return 0;
}

/* One port that is free for both UDP and TCP. */
static int open_server(struct sockaddr_in* address) {
  int attempt;

  for (attempt = 0; attempt < 20; ++attempt) {
    socklen_t size = sizeof(*address);

    memset(address, 0, sizeof(*address));
    address->sin_family = AF_INET;
    address->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (udp_fd >= 0 && tcp_fd >= 0 && bind(udp_fd, (struct sockaddr*)address, sizeof(*address)) == 0 &&
        getsockname(udp_fd, (struct sockaddr*)address, &size) == 0 &&
        bind(tcp_fd, (struct sockaddr*)address, sizeof(*address)) == 0 && listen(tcp_fd, 4) == 0) {
      return 0;
    }
    close(udp_fd);
    close(tcp_fd);
  }
  return -1;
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
  __crt_dns_set_server_for_test(htonl(INADDR_LOOPBACK), port, 100);
  if (expect_error("silent.test", AF_INET, EAI_AGAIN) != 0 || udp_a_queries != 2) {
    return fail("two attempts without a reply", udp_a_queries);
  }
  __crt_dns_set_server_for_test(htonl(INADDR_LOOPBACK), port, 1000);
  if (expect_one("retry.test", AF_INET, "192.0.2.9") != 0) {
    return 1;
  }

#if !defined(CRT_TARGET_OS_MACOS)
  udp_a_queries = udp_aaaa_queries = 0;
  rc = lookup("app.localhost", AF_UNSPEC, &result);
  if (rc != 0 || list_length(result) != 2 || !is_address(result, "::1") ||
      !is_address(result->ai_next, "127.0.0.1") || udp_a_queries + udp_aaaa_queries != 0) {
    return fail("localhost without a query", rc);
  }
  freeaddrinfo(result);
#endif
  return 0;
}

int main(void) {
  struct sockaddr_in address;
  pthread_t thread;
  int status;

  if (open_server(&address) != 0 || pthread_create(&thread, 0, server, 0) != 0) {
    return fail("server", EAI_SYSTEM);
  }
  __crt_dns_set_server_for_test(address.sin_addr.s_addr, ntohs(address.sin_port), 5000);
  status = run(ntohs(address.sin_port));
  __atomic_store_n(&stopping, 1, __ATOMIC_SEQ_CST);
  pthread_join(thread, 0);
  close(udp_fd);
  close(tcp_fd);
  if (status == 0) {
    printf("dns_client_test: ok\n");
  }
  return status;
}
