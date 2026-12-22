/* Large MAP_NORESERVE mappings are usable wherever they are touched, and cost only what is touched.
 * JavaScriptCore keeps its structure heap (4 GiB) and JIT pool (1 GiB) that way. Windows commits
 * memory when it is committed, so its PAL reserves such a mapping and commits pages on first access;
 * a process used to hold 5 GiB of commit charge right after start. */
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

#define PAGE ((size_t)4096)
#define UNIT ((size_t)64 * 1024)
#define HUGE_SIZE ((size_t)8 << 30)

#if defined(_WIN32)
struct memory_information {
  void* base;
  void* allocation_base;
  unsigned long allocation_protect;
  unsigned short partition;
  size_t region_size;
  unsigned long state;
  unsigned long protect;
  unsigned long type;
};
__declspec(dllimport) size_t __stdcall VirtualQuery(const void*, void*, size_t);

static int committed(const void* p) {
  struct memory_information info;
  return VirtualQuery(p, &info, sizeof(info)) != 0 && info.state == 0x1000;
}
#endif

/* Readable or writable: what a page that was guarded or unmapped must not become. */
static int accessible(const void* p) {
#if defined(_WIN32)
  struct memory_information info;
  return VirtualQuery(p, &info, sizeof(info)) != 0 && info.state == 0x1000 && info.protect != 0x01;
#else
  (void)p;
  return 0;
#endif
}

static int failures;

#define CHECK(condition, message)                                      \
  do {                                                                 \
    if (!(condition)) {                                                \
      fprintf(stderr, "mmap_noreserve_test: %s (line %d)\n", message, __LINE__); \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

static unsigned char* reserve(size_t size) {
  void* m = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  return m == MAP_FAILED ? 0 : (unsigned char*)m;
}

static void touched_pages_work(unsigned char* m) {
  static const size_t at[] = {0, PAGE - 1, UNIT + 5, (size_t)1 << 30, ((size_t)5 << 30) + 123, HUGE_SIZE - 1};
  size_t i;

  for (i = 0; i < sizeof(at) / sizeof(at[0]); ++i) {
    CHECK(m[at[i]] == 0, "an untouched byte reads as zero");
    m[at[i]] = (unsigned char)(i + 1);
    CHECK(m[at[i]] == (unsigned char)(i + 1), "and holds what is written");
  }
#if defined(_WIN32)
  CHECK(committed(m), "a touched page is committed");
  CHECK(!committed(m + ((size_t)3 << 30)), "a page nobody touched is not");
#endif
}

static void advice_and_protection(unsigned char* m) {
  unsigned char* p = m + ((size_t)2 << 30);

  memset(p, 0x5a, 4 * UNIT);
  CHECK(madvise(p, UNIT, MADV_WILLNEED) == 0, "MADV_WILLNEED");
#if !defined(__APPLE__)
  CHECK(madvise(p + UNIT, UNIT, MADV_DONTNEED) == 0, "MADV_DONTNEED");
  CHECK(p[UNIT] == 0 && p[2 * UNIT - 1] == 0, "gives zero pages back");
  CHECK(p[0] == 0x5a && p[2 * UNIT] == 0x5a, "and leaves the neighbours");
  p[UNIT] = 7;
  CHECK(p[UNIT] == 7, "a page given back is usable again");
#endif
  CHECK(mprotect(p + 2 * UNIT, UNIT, PROT_NONE) == 0, "a guard in the middle");
  CHECK(mprotect(p + 2 * UNIT, UNIT, PROT_READ | PROT_WRITE) == 0, "and lifted");
  CHECK(p[2 * UNIT] == 0x5a, "keeps the data");
  CHECK(mprotect(p + 8 * UNIT, 4 * UNIT, PROT_READ) == 0, "untouched pages made read-only");
  CHECK(p[9 * UNIT] == 0, "read as zero");
  CHECK(mprotect(p + 8 * UNIT, 4 * UNIT, PROT_READ | PROT_WRITE) == 0, "and writable again");
  p[10 * UNIT] = 3;
  CHECK(p[10 * UNIT] == 3, "takes a write");
}

/* The kernel writes into and reads from pages the program has not touched. */
static void system_calls_take_untouched_pages(unsigned char* m) {
  unsigned char* out = m + ((size_t)6 << 30);
  unsigned char* in = out + 16 * UNIT;
  unsigned char data[3 * PAGE];
  unsigned char copy[3 * PAGE];
  int pipes[2];
  int pair[2];
  FILE* file;

  memset(data, 0x33, sizeof(data));
  CHECK(pipe(pipes) == 0, "a pipe");
  CHECK(write(pipes[1], data, PAGE) == (ssize_t)PAGE, "write to the pipe");
  CHECK(read(pipes[0], out, PAGE) == (ssize_t)PAGE, "read() into untouched memory");
  CHECK(out[0] == 0x33 && out[PAGE - 1] == 0x33, "arrives");
  CHECK(write(pipes[1], in, PAGE) == (ssize_t)PAGE, "write() from untouched memory");
  CHECK(read(pipes[0], copy, PAGE) == (ssize_t)PAGE && copy[0] == 0 && copy[PAGE - 1] == 0, "sends zeros");
  close(pipes[0]);
  close(pipes[1]);

  CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0, "a stream pair");
  CHECK(send(pair[0], data, PAGE, 0) == (ssize_t)PAGE, "send");
  CHECK(recv(pair[1], out + 2 * UNIT, PAGE, 0) == (ssize_t)PAGE, "recv() into untouched memory");
  CHECK(out[2 * UNIT] == 0x33, "arrives by socket");
  close(pair[0]);
  close(pair[1]);

  CHECK(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair) == 0, "a record pair");
  CHECK(send(pair[0], data, PAGE, 0) == (ssize_t)PAGE, "send a record");
  CHECK(recv(pair[1], out + 4 * UNIT, PAGE, 0) == (ssize_t)PAGE, "recv() a record into untouched memory");
  CHECK(out[4 * UNIT] == 0x33, "arrives as a record");
  close(pair[0]);
  close(pair[1]);

  file = tmpfile();
  CHECK(file != 0, "a temporary file");
  if (file != 0) {
    int fd = fileno(file);
    CHECK(pwrite(fd, data, sizeof(data), 0) == (ssize_t)sizeof(data), "pwrite");
    CHECK(pread(fd, out + 6 * UNIT, sizeof(data), 0) == (ssize_t)sizeof(data), "pread() into untouched memory");
    CHECK(out[6 * UNIT + sizeof(data) - 1] == 0x33, "arrives from the file");
    fclose(file);
  }
}

struct toucher {
  unsigned char* m;
  int index;
};

static void* touch(void* argument) {
  struct toucher* t = argument;
  size_t i;

  for (i = 0; i < 512; ++i) t->m[i * PAGE + t->index] = (unsigned char)(t->index + 1);
  return 0;
}

static void threads_touch_the_same_pages(unsigned char* m) {
  pthread_t threads[4];
  struct toucher t[4];
  size_t i;
  int n;
  int bad = 0;

  for (n = 0; n < 4; ++n) {
    t[n].m = m + ((size_t)7 << 30);
    t[n].index = n;
    CHECK(pthread_create(&threads[n], 0, touch, &t[n]) == 0, "a thread");
  }
  for (n = 0; n < 4; ++n) pthread_join(threads[n], 0);
  for (i = 0; i < 512; ++i)
    for (n = 0; n < 4; ++n) bad += m[((size_t)7 << 30) + i * PAGE + n] != (unsigned char)(n + 1);
  CHECK(bad == 0, "every write of every thread is there");
}

/* One thread's first touch commits a whole chunk; another guards or unmaps a page of that chunk at
 * the same moment. The page must end up guarded or gone whichever came first. */
static unsigned char* race_address;
static int race_go;
static int race_done;

static void* race_touch(void* argument) {
  int rounds = *(int*)argument;
  int i;

  for (i = 1; i <= rounds; ++i) {
    while (__atomic_load_n(&race_go, __ATOMIC_ACQUIRE) != i) sched_yield();
    race_address[0] = 1;
    __atomic_store_n(&race_done, i, __ATOMIC_RELEASE);
  }
  return 0;
}

static void guards_and_unmaps_survive_concurrent_first_touches(void) {
  int rounds = 20000;
  /* Guard and unmap whole host pages: 16 KiB on macOS/arm64. */
  size_t page = (size_t)sysconf(_SC_PAGESIZE);
  unsigned char* m = reserve(HUGE_SIZE);
  pthread_t thread;
  int reopened = 0;
  int i;

  CHECK(m != 0, "a mapping to race on");
  if (m == 0) return;
  CHECK(pthread_create(&thread, 0, race_touch, &rounds) == 0, "a touching thread");
  for (i = 1; i <= rounds; ++i) {
    int unmap = (i & 1) == 0;
    unsigned char* own = unmap ? reserve((size_t)64 << 20) : 0;
    unsigned char* chunk = unmap ? own : m + (size_t)i * UNIT;
    volatile int spin;

    if (chunk == 0) break;
    race_address = chunk;
    __atomic_store_n(&race_go, i, __ATOMIC_RELEASE);
    for (spin = 0; spin < (i % 97) * 20; ++spin) {
    }
    if (unmap) {
      CHECK(munmap(chunk + page, page) == 0, "unmap beside a touch");
    } else {
      CHECK(mprotect(chunk + page, page, PROT_NONE) == 0, "guard beside a touch");
    }
    while (__atomic_load_n(&race_done, __ATOMIC_ACQUIRE) != i) sched_yield();
    reopened += accessible(chunk + page);
    if (unmap) {
      munmap(own, (size_t)64 << 20);
    } else {
      mprotect(chunk + page, page, PROT_READ | PROT_WRITE);
      madvise(chunk, UNIT, MADV_DONTNEED);
    }
  }
  pthread_join(thread, 0);
  CHECK(reopened == 0, "a guarded or unmapped page was committed again");
  if (reopened != 0) fprintf(stderr, "mmap_noreserve_test: %d of %d rounds\n", reopened, rounds);
  CHECK(munmap(m, HUGE_SIZE) == 0, "released after the race");
}

int main(void) {
  unsigned char* m = reserve(HUGE_SIZE);

  CHECK(m != 0, "an 8 GiB MAP_NORESERVE mapping");
  if (m != 0) {
    touched_pages_work(m);
    advice_and_protection(m);
    system_calls_take_untouched_pages(m);
    threads_touch_the_same_pages(m);
    CHECK(munmap(m + ((size_t)4 << 30), (size_t)4 << 30) == 0, "the upper half is unmapped");
    m[123] = 9;
    CHECK(m[123] == 9, "the lower half still works");
    CHECK(munmap(m, (size_t)4 << 30) == 0, "and is unmapped");
  }

  {
    /* Many of them together: far more than any machine could commit. */
    unsigned char* many[16];
    int i;
    for (i = 0; i < 16; ++i) {
      many[i] = reserve(HUGE_SIZE);
      CHECK(many[i] != 0, "128 GiB of MAP_NORESERVE mappings");
      if (many[i] != 0) many[i][(size_t)i << 28] = 1;
    }
    for (i = 0; i < 16; ++i)
      if (many[i] != 0) CHECK(munmap(many[i], HUGE_SIZE) == 0, "released");
  }

  guards_and_unmaps_survive_concurrent_first_touches();

  if (failures != 0) return 1;
  printf("mmap_noreserve_test: ok\n");
  return 0;
}
