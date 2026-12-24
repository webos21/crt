/* POSIX partial munmap and PROT_NONE reservations. WTF::OSAllocator (JavaScriptCore) reserves
 * `bytes + alignment` with mmap(PROT_NONE), then munmap()s the unaligned head and tail to keep
 * an aligned region, and it reserves multi-GiB regions it never fully uses. On Windows munmap()
 * released the whole VirtualAlloc allocation (or failed for an interior address) and PROT_NONE was
 * charged against the commit limit, so JavaScriptCore aborted in tryReserveUncommittedAligned. */
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#define UNIT (64UL * 1024UL)

static int failures;

#define CHECK(condition, message)                                   \
  do {                                                              \
    if (!(condition)) {                                             \
      fprintf(stderr, "mmap_partial_test: %s (line %d)\n", message, __LINE__); \
      ++failures;                                                   \
    }                                                               \
  } while (0)

static void fill(unsigned char* p, size_t n, unsigned char seed) {
  size_t i;
  for (i = 0; i < n; ++i) p[i] = (unsigned char)(seed + i * 7);
}

static int check(const unsigned char* p, size_t n, unsigned char seed) {
  size_t i;
  for (i = 0; i < n; ++i) if (p[i] != (unsigned char)(seed + i * 7)) return 0;
  return 1;
}

/* A trim must never give the kept pages back to the host, even for a moment: other threads are
 * mapping memory all the time, and one that takes the range makes the trim fail (and the caller's
 * reservation is no longer its own). */
#define TRIM_ROUNDS 20000
#define CHURN_THREADS 4

static int churn_done;

static void* churn(void* argument) {
  (void)argument;
  while (!__atomic_load_n(&churn_done, __ATOMIC_ACQUIRE)) {
    void* held[16];
    int i;

    for (i = 0; i < 16; ++i) held[i] = mmap(0, UNIT, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    for (i = 0; i < 16; ++i)
      if (held[i] != MAP_FAILED) munmap(held[i], UNIT);
  }
  return 0;
}

static void trim_while_other_threads_map(void) {
  const size_t size = 16 * UNIT;
  const size_t align = 16 * UNIT;
  const size_t total = size + align;
  pthread_t threads[CHURN_THREADS];
  int started = 0;
  int round;
  int failed = 0;
  int first_errno = 0;

  while (started < CHURN_THREADS && pthread_create(&threads[started], 0, churn, 0) == 0) ++started;
  CHECK(started == CHURN_THREADS, "the churn threads start");
  for (round = 0; round < TRIM_ROUNDS; ++round) {
    unsigned char* m = mmap(0, total, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    unsigned char* aligned;
    size_t head;
    size_t tail;
    int bad;

    if (m == MAP_FAILED) {
      if (!failed++) first_errno = errno;
      continue;
    }
    aligned = (unsigned char*)(((uintptr_t)m + align - 1) & ~(uintptr_t)(align - 1));
    head = (size_t)(aligned - m);
    tail = total - head - size;
    bad = head != 0 && munmap(m, head) != 0;
    if (!bad && tail != 0) bad = munmap(aligned + size, tail) != 0;
    if (!bad) bad = munmap(aligned, size) != 0;
    if (bad && !failed++) first_errno = errno;
  }
  __atomic_store_n(&churn_done, 1, __ATOMIC_RELEASE);
  while (started > 0) pthread_join(threads[--started], 0);
  if (failed != 0) fprintf(stderr, "mmap_partial_test: %d of %d trims failed, errno %d\n", failed, TRIM_ROUNDS, first_errno);
  CHECK(failed == 0, "reserve-and-trim holds while other threads map memory");
}

/* Unmapped piece by piece, a reservation is given back as a whole: the same range can be mapped
 * again. */
static void released_when_every_piece_is_unmapped(void) {
  const size_t total = 8 * UNIT;
  unsigned char* m = mmap(0, total, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  void* again;

  CHECK(m != MAP_FAILED, "a reservation to unmap in pieces");
  if (m == MAP_FAILED) return;
  CHECK(mprotect(m + 3 * UNIT, 2 * UNIT, PROT_READ | PROT_WRITE) == 0, "two units in the middle are committed");
  CHECK(munmap(m + 6 * UNIT, 2 * UNIT) == 0, "the last piece");
  CHECK(munmap(m, 2 * UNIT) == 0, "the first piece");
  CHECK(munmap(m + 4 * UNIT, 2 * UNIT) == 0, "a middle piece");
  CHECK(munmap(m + 4 * UNIT, 2 * UNIT) == 0, "the same piece again");
  CHECK(munmap(m + 2 * UNIT, 2 * UNIT) == 0, "the last hole");
  again = mmap(m, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  CHECK(again == (void*)m, "the whole range is free again");
  if (again != MAP_FAILED) CHECK(munmap(again, total) == 0, "and is released");
}

/* A trim of 4 GiB or more: JavaScriptCore keeps a 4 GiB aligned structure heap out of an 8 GiB
 * reservation, so the tail is exactly 4 GiB when the reservation happens to start aligned. The
 * Windows PAL rounded that length through a 32-bit mask, to nothing, and the munmap() failed. */
static void trim_of_four_gib_and_more(void) {
  const size_t four_gib = (size_t)4 << 30;
  unsigned char* m = mmap(0, 2 * four_gib, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  CHECK(m != MAP_FAILED, "an 8 GiB PROT_NONE reservation");
  if (m == MAP_FAILED) return;
  CHECK(munmap(m + four_gib, four_gib) == 0, "a 4 GiB tail is unmapped");
  CHECK(munmap(m, four_gib) == 0, "the 4 GiB head is unmapped");

  m = mmap(0, 2 * four_gib, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(m != MAP_FAILED, "another 8 GiB reservation");
  if (m == MAP_FAILED) return;
  CHECK(munmap(m + UNIT, four_gib + UNIT) == 0, "a piece of more than 4 GiB is unmapped");
  CHECK(munmap(m, UNIT) == 0, "what is before it");
  CHECK(munmap(m + four_gib + 2 * UNIT, four_gib - 2 * UNIT) == 0, "what is after it");
  /* Every piece is unmapped, so the range is free again; a truncated length keeps it reserved. */
  CHECK(mmap(m, 2 * four_gib, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == (void*)m,
        "the whole 8 GiB is free again");
  CHECK(munmap(m, 2 * four_gib) == 0, "and is released");
}

int main(void) {
  /* A very large PROT_NONE reservation costs no memory. */
  {
    size_t huge = (size_t)16 << 30;
    void* r = mmap(0, huge, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    CHECK(r != MAP_FAILED, "a 16 GiB PROT_NONE reservation succeeds");
    if (r != MAP_FAILED) {
      CHECK(mprotect(r, UNIT, PROT_READ | PROT_WRITE) == 0, "the first unit of the reservation can be committed");
      fill(r, UNIT, 3);
      CHECK(check(r, UNIT, 3), "the committed unit holds data");
      CHECK(munmap(r, huge) == 0, "the whole reservation is released");
    }
  }

  /* Reserve more than needed and trim the head and the tail: what is kept stays usable. */
  {
    size_t total = 8 * UNIT;
    unsigned char* m = mmap(0, total, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    unsigned char* aligned;

    CHECK(m != MAP_FAILED, "8-unit PROT_NONE reservation");
    if (m != MAP_FAILED) {
      aligned = (unsigned char*)(((uintptr_t)m + UNIT - 1) & ~(uintptr_t)(UNIT - 1));
      if (aligned != m) {
        CHECK(munmap(m, (size_t)(aligned - m)) == 0, "the unaligned head is unmapped");
      }
      CHECK(munmap(aligned + 6 * UNIT, (size_t)((m + total) - (aligned + 6 * UNIT))) == 0, "the tail is unmapped");
      CHECK(mprotect(aligned, 6 * UNIT, PROT_READ | PROT_WRITE) == 0, "the kept middle is made accessible");
      fill(aligned, 6 * UNIT, 11);
      CHECK(check(aligned, 6 * UNIT, 11), "the kept middle holds data");

      /* An interior hole in committed memory: the pieces around it keep their data. */
      CHECK(munmap(aligned + 2 * UNIT, UNIT) == 0, "an interior unit is unmapped");
      CHECK(check(aligned, 2 * UNIT, 11), "the head piece is intact after the hole");
      CHECK(check(aligned + 3 * UNIT, 3 * UNIT, (unsigned char)(11 + 3 * UNIT * 7)),
            "the tail piece is intact after the hole");
      CHECK(munmap(aligned, 2 * UNIT) == 0, "the head piece is unmapped");
      CHECK(munmap(aligned + 3 * UNIT, 3 * UNIT) == 0, "the tail piece is unmapped");
    }
  }

  released_when_every_piece_is_unmapped();
  trim_of_four_gib_and_more();
  trim_while_other_threads_map();

  if (failures != 0) return 1;
  printf("mmap_partial_test: ok\n");
  return 0;
}
