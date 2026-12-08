/* A small stub resolver for getaddrinfo() on Linux, and the IPv4 fallback behind the system resolver on macOS.
 * Windows asks its own resolver instead.
 *
 * It asks the servers of /etc/resolv.conf for A and AAAA records over UDP, repeats a truncated answer over TCP and
 * accepts only a reply that matches the query it sent. There is no public fallback server. Error codes and the
 * A/AAAA behavior follow Android's DnsResolver. There is no search-domain handling, cache or hosts file; see
 * docs/design/dns_resolver.md. */
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <private/crt_dns.h>

#define DNS_PORT 53
#define DNS_MAX_SERVERS 4
#define DNS_TIMEOUT_MS 5000
#define DNS_ATTEMPTS 2
#define DNS_HEADER_SIZE 12
#define DNS_NAME_MAX 253
#define DNS_QUERY_SIZE (DNS_HEADER_SIZE + DNS_NAME_MAX + 2 + 4)
#define DNS_UDP_SIZE 1500
#define DNS_TCP_SIZE 65535

#define DNS_TYPE_A 1
#define DNS_TYPE_AAAA 28
#define DNS_CLASS_IN 1

enum dns_reply {
  DNS_IGNORE,    /* not the answer to this query: keep waiting */
  DNS_FINAL,     /* the server's answer; query->status says what it was */
  DNS_TRANSIENT, /* the server could not answer now: worth another attempt */
  DNS_TRUNCATED  /* ask again over TCP */
};

union dns_server {
  struct sockaddr sa;
  struct sockaddr_in in4;
  struct sockaddr_in6 in6;
};

struct dns_query {
  uint16_t type;
  unsigned char message[DNS_QUERY_SIZE];
  size_t length;
  int fd;
  int done;
  int waiting;
  int status; /* EAI_* of a query without addresses */
  size_t count;
  struct crt_dns_address found[CRT_DNS_MAX_ADDRESSES];
};

static const char* test_config;
static uint16_t test_port;
static int test_timeout_ms;

void __crt_dns_set_config_for_test(const char* resolv_conf, uint16_t port, int timeout_ms) {
  test_config = resolv_conf;
  test_port = port;
  test_timeout_ms = timeout_ms;
}

static socklen_t dns_server_size(const union dns_server* server) {
  return server->sa.sa_family == AF_INET6 ? (socklen_t)sizeof(server->in6) : (socklen_t)sizeof(server->in4);
}

/* The zone of a link-local server: a number, or an interface name (this libc has no if_nametoindex()). */
static uint32_t dns_zone_index(const char* zone) {
  static const char prefix[] = "/sys/class/net/";
  static const char suffix[] = "/ifindex";
  char path[sizeof(prefix) + 64 + sizeof(suffix)];
  char text[16];
  size_t length = strlen(zone);
  const char* digits = zone;
  uint32_t value = 0;

  if (length == 0 || length > 63 || strchr(zone, '/') != 0) {
    return 0;
  }
  if (*zone < '0' || *zone > '9') {
    ssize_t n;
    int fd;

    memcpy(path, prefix, sizeof(prefix) - 1);
    memcpy(path + sizeof(prefix) - 1, zone, length);
    memcpy(path + sizeof(prefix) - 1 + length, suffix, sizeof(suffix));
    fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
      return 0;
    }
    n = read(fd, text, sizeof(text) - 1);
    close(fd);
    text[n > 0 ? n : 0] = 0;
    digits = text;
  }
  while (*digits >= '0' && *digits <= '9') {
    value = value * 10U + (uint32_t)(*digits++ - '0');
  }
  return value;
}

static int dns_parse_server(char* text, uint16_t port, union dns_server* out) {
  char* zone = strchr(text, '%');

  memset(out, 0, sizeof(*out));
  if (zone == 0 && inet_pton(AF_INET, text, &out->in4.sin_addr) == 1) {
    out->in4.sin_family = AF_INET;
    out->in4.sin_port = htons(port);
    return 1;
  }
  if (zone != 0) {
    *zone++ = 0;
  }
  if (inet_pton(AF_INET6, text, &out->in6.sin6_addr) != 1) {
    return 0;
  }
  out->in6.sin6_family = AF_INET6;
  out->in6.sin6_port = htons(port);
  if (zone != 0) {
    out->in6.sin6_scope_id = dns_zone_index(zone);
    return out->in6.sin6_scope_id != 0;
  }
  return 1;
}

/* The "nameserver" lines of /etc/resolv.conf, in order. None means no server: nothing public is assumed. */
static size_t dns_servers(union dns_server* out, size_t capacity) {
  char buf[4096];
  size_t total = 0;
  size_t count = 0;
  char* line;
  char* saveptr = 0;
  uint16_t port = test_port != 0 ? test_port : DNS_PORT;
  int fd = open(test_port != 0 ? test_config : "/etc/resolv.conf", O_RDONLY | O_CLOEXEC);

  if (fd < 0) {
    return 0;
  }
  while (total < sizeof(buf) - 1) {
    ssize_t n = read(fd, buf + total, sizeof(buf) - 1 - total);
    if (n <= 0) {
      break;
    }
    total += (size_t)n;
  }
  close(fd);
  buf[total] = 0;
  for (line = strtok_r(buf, "\n", &saveptr); line != 0 && count < capacity; line = strtok_r(0, "\n", &saveptr)) {
    char* text;
    char* end;

    while (*line == ' ' || *line == '\t') {
      ++line;
    }
    if (strncmp(line, "nameserver", 10) != 0 || (line[10] != ' ' && line[10] != '\t')) {
      continue;
    }
    text = line + 10;
    while (*text == ' ' || *text == '\t') {
      ++text;
    }
    end = text;
    while (*end != 0 && *end != ' ' && *end != '\t' && *end != '\r') {
      ++end;
    }
    *end = 0;
    if (dns_parse_server(text, port, &out[count])) {
      ++count;
    }
  }
  return count;
}

static long long now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* Header with RD set and one question: `name` as length-prefixed labels, then QTYPE and QCLASS=IN. */
static int dns_build_query(struct dns_query* query, const char* name) {
  unsigned char* out = query->message;
  size_t pos = DNS_HEADER_SIZE;
  const char* p = name;
  uint16_t id = 0;

  if (strlen(name) > DNS_NAME_MAX + 1) { /* + a trailing dot */
    return -1;
  }
  if (getentropy(&id, sizeof(id)) != 0) {
    id = (uint16_t)(now_ms() ^ (long long)getpid());
  }
  memset(out, 0, DNS_HEADER_SIZE);
  out[0] = (unsigned char)(id >> 8);
  out[1] = (unsigned char)id;
  out[2] = 0x01; /* RD */
  out[5] = 0x01; /* QDCOUNT */
  while (*p != 0) {
    const char* label = p;
    size_t length;
    while (*p != 0 && *p != '.') {
      ++p;
    }
    length = (size_t)(p - label);
    if (length == 0 || length > 63 || pos + 1 + length + 1 + 4 > sizeof(query->message)) {
      return -1;
    }
    out[pos++] = (unsigned char)length;
    memcpy(out + pos, label, length);
    pos += length;
    if (*p == '.') {
      ++p;
    }
  }
  out[pos++] = 0;
  out[pos++] = (unsigned char)(query->type >> 8);
  out[pos++] = (unsigned char)query->type;
  out[pos++] = 0;
  out[pos++] = DNS_CLASS_IN;
  query->length = pos;
  return 0;
}

/* Steps over one NAME (labels or a compression pointer); the names themselves are never needed. */
static int dns_skip_name(const unsigned char* buf, size_t length, size_t* pos) {
  size_t at = *pos;

  while (at < length) {
    unsigned char label = buf[at];
    if (label == 0) {
      *pos = at + 1;
      return 0;
    }
    if ((label & 0xc0U) == 0xc0U) {
      if (at + 2 > length) {
        return -1;
      }
      *pos = at + 2;
      return 0;
    }
    at += 1 + (size_t)label;
  }
  return -1;
}

static unsigned char dns_lower(unsigned char c) {
  return c >= 'A' && c <= 'Z' ? (unsigned char)(c - 'A' + 'a') : c;
}

/* Same ID, a response, and the question that was asked (names compare without case). */
static int dns_matches(const struct dns_query* query, const unsigned char* buf, size_t length) {
  size_t i;

  if (length < query->length || buf[0] != query->message[0] || buf[1] != query->message[1] || (buf[2] & 0x80U) == 0 ||
      buf[4] != 0 || buf[5] != 1) {
    return 0;
  }
  for (i = DNS_HEADER_SIZE; i < query->length; ++i) {
    if (dns_lower(buf[i]) != dns_lower(query->message[i])) {
      return 0;
    }
  }
  return 1;
}

static enum dns_reply dns_parse(struct dns_query* query, const unsigned char* buf, size_t length, int over_tcp) {
  size_t pos = query->length;
  size_t want = query->type == DNS_TYPE_A ? 4 : 16;
  unsigned int rcode;
  unsigned int answers;
  unsigned int i;

  if (!dns_matches(query, buf, length)) {
    return DNS_IGNORE;
  }
  if ((buf[2] & 0x02U) != 0 && !over_tcp) {
    return DNS_TRUNCATED;
  }
  rcode = buf[3] & 0x0fU;
  if (rcode == 2 || rcode == 4 || rcode == 5) { /* SERVFAIL, NOTIMP, REFUSED */
    query->status = EAI_AGAIN;
    return DNS_TRANSIENT;
  }
  if (rcode != 0) {
    query->status = rcode == 3 ? EAI_NODATA : EAI_FAIL; /* NXDOMAIN, else FORMERR and unknown */
    return DNS_FINAL;
  }
  query->count = 0;
  answers = (unsigned int)((buf[6] << 8) | buf[7]);
  for (i = 0; i < answers && query->count < CRT_DNS_MAX_ADDRESSES; ++i) {
    unsigned int type, cls;
    size_t rdlength;

    if (dns_skip_name(buf, length, &pos) != 0 || pos + 10 > length) {
      break;
    }
    type = (unsigned int)((buf[pos] << 8) | buf[pos + 1]);
    cls = (unsigned int)((buf[pos + 2] << 8) | buf[pos + 3]);
    rdlength = (size_t)((buf[pos + 8] << 8) | buf[pos + 9]);
    pos += 10;
    if (pos + rdlength > length) {
      break;
    }
    if (type == query->type && cls == DNS_CLASS_IN && rdlength == want) {
      struct crt_dns_address* found = &query->found[query->count++];
      memset(found, 0, sizeof(*found));
      found->family = query->type == DNS_TYPE_A ? AF_INET : AF_INET6;
      memcpy(found->bytes, buf + pos, want);
    }
    pos += rdlength;
  }
  query->status = EAI_NODATA;
  return DNS_FINAL;
}

static int dns_wait(int fd, short events, long long deadline) {
  for (;;) {
    struct pollfd entry;
    long long left = deadline - now_ms();
    int ready;

    if (left <= 0) {
      return -1;
    }
    entry.fd = fd;
    entry.events = events;
    entry.revents = 0;
    ready = poll(&entry, 1, (int)left);
    if (ready > 0) {
      return 0;
    }
    if (ready == 0 || errno != EINTR) {
      return -1;
    }
  }
}

static int dns_transfer(int fd, unsigned char* buf, size_t length, int sending, long long deadline) {
  size_t done = 0;

  while (done < length) {
    ssize_t n;
    if (dns_wait(fd, sending ? POLLOUT : POLLIN, deadline) != 0) {
      return -1;
    }
    n = sending ? send(fd, buf + done, length - done, MSG_NOSIGNAL) : recv(fd, buf + done, length - done, 0);
    if (n > 0) {
      done += (size_t)n;
    } else if (n == 0 || (errno != EINTR && errno != EAGAIN)) {
      return -1;
    }
  }
  return 0;
}

/* The same query over TCP, each message preceded by its 16-bit length. */
static void dns_ask_over_tcp(struct dns_query* query, const union dns_server* server, int timeout_ms) {
  unsigned char request[2 + DNS_QUERY_SIZE];
  unsigned char prefix[2];
  unsigned char* reply = 0;
  long long deadline = now_ms() + timeout_ms;
  int fd = socket(server->sa.sa_family, SOCK_STREAM | SOCK_CLOEXEC, 0);
  int flags;

  query->status = EAI_AGAIN;
  if (fd < 0) {
    return;
  }
  flags = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, (flags < 0 ? 0 : flags) | O_NONBLOCK);
  if (connect(fd, &server->sa, dns_server_size(server)) != 0) {
    int error = 0;
    socklen_t size = sizeof(error);
    if ((errno != EINPROGRESS && errno != EAGAIN && errno != EINTR) || dns_wait(fd, POLLOUT, deadline) != 0 ||
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) != 0 || error != 0) {
      close(fd);
      return;
    }
  }
  request[0] = (unsigned char)(query->length >> 8);
  request[1] = (unsigned char)query->length;
  memcpy(request + 2, query->message, query->length);
  reply = (unsigned char*)malloc(DNS_TCP_SIZE);
  if (reply != 0 && dns_transfer(fd, request, 2 + query->length, 1, deadline) == 0 &&
      dns_transfer(fd, prefix, sizeof(prefix), 0, deadline) == 0) {
    size_t length = (size_t)((prefix[0] << 8) | prefix[1]);
    if (length >= DNS_HEADER_SIZE && dns_transfer(fd, reply, length, 0, deadline) == 0 &&
        dns_parse(query, reply, length, 1) != DNS_IGNORE) {
      query->done = query->status != EAI_AGAIN;
    }
  }
  free(reply);
  close(fd);
}

/* Sends every unanswered query to one server and collects replies until each has one or the attempt times out. */
static void dns_attempt(struct dns_query* queries, size_t count, const union dns_server* server, int timeout_ms) {
  long long deadline = now_ms() + timeout_ms;
  size_t i;

  for (i = 0; i < count; ++i) {
    struct dns_query* query = &queries[i];

    query->fd = -1;
    query->waiting = 0;
    if (query->done) {
      continue;
    }
    /* Connected, so only datagrams from this server are delivered. */
    query->fd = socket(server->sa.sa_family, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    query->waiting = query->fd >= 0 && connect(query->fd, &server->sa, dns_server_size(server)) == 0 &&
                     send(query->fd, query->message, query->length, MSG_NOSIGNAL) == (ssize_t)query->length;
  }
  for (;;) {
    struct pollfd entries[2];
    size_t waiting[2];
    nfds_t pending = 0;
    long long left;
    int ready;

    for (i = 0; i < count; ++i) {
      if (queries[i].waiting) {
        entries[pending].fd = queries[i].fd;
        entries[pending].events = POLLIN;
        entries[pending].revents = 0;
        waiting[pending++] = i;
      }
    }
    left = deadline - now_ms();
    if (pending == 0 || left <= 0) {
      break;
    }
    ready = poll(entries, pending, (int)left);
    if (ready < 0 && errno == EINTR) {
      continue;
    }
    if (ready <= 0) {
      break;
    }
    for (i = 0; i < pending; ++i) {
      struct dns_query* query = &queries[waiting[i]];
      unsigned char reply[DNS_UDP_SIZE];
      ssize_t n;

      if (entries[i].revents == 0) {
        continue;
      }
      n = recv(query->fd, reply, sizeof(reply), 0);
      if (n < 0) {
        /* Anything but "try again" ends this attempt, for example when nothing listens at the server. */
        query->waiting = errno == EAGAIN || errno == EINTR;
        continue;
      }
      switch (dns_parse(query, reply, (size_t)n, 0)) {
        case DNS_IGNORE:
          break;
        case DNS_FINAL:
          query->done = 1;
          query->waiting = 0;
          break;
        case DNS_TRANSIENT:
          query->waiting = 0;
          break;
        case DNS_TRUNCATED:
          dns_ask_over_tcp(query, server, timeout_ms);
          query->waiting = 0;
          break;
      }
    }
  }
  for (i = 0; i < count; ++i) {
    if (queries[i].fd >= 0) {
      close(queries[i].fd);
    }
  }
}

/* Whether this host has a source address for the destination. Connecting a datagram socket sends nothing. */
static int dns_reachable(const struct crt_dns_address* address) {
  struct sockaddr_in in4;
  struct sockaddr_in6 in6;
  int result;
  int fd = socket(address->family, SOCK_DGRAM | SOCK_CLOEXEC, 0);

  if (fd < 0) {
    return 0;
  }
  if (address->family == AF_INET) {
    memset(&in4, 0, sizeof(in4));
    in4.sin_family = AF_INET;
    in4.sin_port = htons(DNS_PORT);
    memcpy(&in4.sin_addr, address->bytes, 4);
    result = connect(fd, (const struct sockaddr*)&in4, sizeof(in4));
  } else {
    memset(&in6, 0, sizeof(in6));
    in6.sin6_family = AF_INET6;
    in6.sin6_port = htons(DNS_PORT);
    memcpy(&in6.sin6_addr, address->bytes, 16);
    result = connect(fd, (const struct sockaddr*)&in6, sizeof(in6));
  }
  close(fd);
  return result == 0;
}

/* RFC 6724 default policy table: precedence of a destination. */
static int dns_precedence(const struct crt_dns_address* address) {
  static const unsigned char loopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
  const unsigned char* a = address->bytes;

  if (address->family == AF_INET) {
    return 35;
  }
  if (memcmp(a, loopback, 16) == 0) {
    return 50;
  }
  if ((a[0] & 0xfeU) == 0xfcU) {
    return 3; /* unique local */
  }
  if (a[0] == 0x20 && a[1] == 0x02) {
    return 30; /* 6to4 */
  }
  if (a[0] == 0x20 && a[1] == 0x01 && a[2] == 0 && a[3] == 0) {
    return 5; /* Teredo */
  }
  return 40;
}

/* RFC 6724 rules 1 (avoid unusable destinations), 6 (higher precedence) and 10 (otherwise keep the order). */
static void dns_order(struct crt_dns_address* addresses, size_t count) {
  int rank[2 * CRT_DNS_MAX_ADDRESSES];
  size_t i, j;

  for (i = 0; i < count; ++i) {
    rank[i] = (dns_reachable(&addresses[i]) ? 100 : 0) + dns_precedence(&addresses[i]);
  }
  for (i = 1; i < count; ++i) { /* stable insertion sort, highest rank first */
    struct crt_dns_address address = addresses[i];
    int value = rank[i];
    for (j = i; j > 0 && rank[j - 1] < value; --j) {
      addresses[j] = addresses[j - 1];
      rank[j] = rank[j - 1];
    }
    addresses[j] = address;
    rank[j] = value;
  }
}

/* AI_ADDRCONFIG, probed as Android does: is there a route to a global address of the family? */
static int dns_family_configured(int family) {
  struct crt_dns_address probe;

  memset(&probe, 0, sizeof(probe));
  probe.family = family;
  if (family == AF_INET) {
    probe.bytes[0] = 8;
    probe.bytes[1] = 8;
    probe.bytes[2] = 8;
    probe.bytes[3] = 8;
  } else {
    probe.bytes[0] = 0x20; /* 2000:: */
  }
  return dns_reachable(&probe);
}

int __crt_dns_lookup(const char* name, int family, int flags, struct crt_dns_address* out, size_t capacity,
                     size_t* count) {
  struct dns_query* queries;
  struct crt_dns_address all[2 * CRT_DNS_MAX_ADDRESSES];
  union dns_server servers[DNS_MAX_SERVERS];
  size_t server_count;
  size_t server;
  size_t wanted = 0;
  size_t total = 0;
  size_t i;
  int timeout_ms = test_port != 0 ? test_timeout_ms : DNS_TIMEOUT_MS;
  int attempt;
  int result = 0;

  *count = 0;
  queries = (struct dns_query*)calloc(2, sizeof(*queries));
  if (queries == 0) {
    return EAI_MEMORY;
  }
  /* AAAA first: of two equally preferred answers the IPv6 one stays in front. */
  if (family != AF_INET && ((flags & AI_ADDRCONFIG) == 0 || dns_family_configured(AF_INET6))) {
    queries[wanted++].type = DNS_TYPE_AAAA;
  }
  if (family != AF_INET6 && ((flags & AI_ADDRCONFIG) == 0 || dns_family_configured(AF_INET))) {
    queries[wanted++].type = DNS_TYPE_A;
  }
  if (wanted == 0) {
    free(queries);
    return EAI_NODATA;
  }

  for (i = 0; i < wanted; ++i) {
    queries[i].status = EAI_AGAIN; /* until a server says otherwise */
    if (dns_build_query(&queries[i], name) != 0) {
      result = EAI_FAIL;
      break;
    }
  }
  /* Each attempt goes through the servers in order, as Android does; an answered query is not asked again. */
  server_count = result == 0 ? dns_servers(servers, DNS_MAX_SERVERS) : 0;
  for (attempt = 0; attempt < DNS_ATTEMPTS; ++attempt) {
    for (server = 0; server < server_count; ++server) {
      if (!queries[0].done || (wanted == 2 && !queries[1].done)) {
        dns_attempt(queries, wanted, &servers[server], timeout_ms);
      }
    }
  }

  if (result == 0) {
    int again = 0;
    int failed = 0;
    for (i = 0; i < wanted; ++i) {
      memcpy(all + total, queries[i].found, queries[i].count * sizeof(all[0]));
      total += queries[i].count;
      again |= queries[i].count == 0 && queries[i].status == EAI_AGAIN;
      failed |= queries[i].count == 0 && queries[i].status == EAI_FAIL;
    }
    if (total == 0) {
      result = again ? EAI_AGAIN : failed ? EAI_FAIL : EAI_NODATA;
    } else {
      dns_order(all, total);
      *count = total < capacity ? total : capacity;
      memcpy(out, all, *count * sizeof(out[0]));
    }
  }
  free(queries);
  return result;
}
