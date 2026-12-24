/* Implementation of <private/crt_windows_demand.h>. kernel32 only, no libc: the startup safety net
 * (dwarf_unwind_safety_net.c, linked into every image) includes it with CRT_DEMAND_API static, and
 * demand_commit.c compiles the libc copy. */
#include <stddef.h>
#include <stdint.h>

#include <private/crt_windows_demand.h>

#define CRT_DEMAND_SLOTS 1024
#define CRT_DEMAND_CHUNK ((uintptr_t)0x10000)

#define CRT_DEMAND_MEM_COMMIT 0x1000UL
#define CRT_DEMAND_MEM_RESERVE 0x2000UL
#define CRT_DEMAND_MEM_DECOMMIT 0x4000UL
#define CRT_DEMAND_PAGE_READONLY 0x02UL
#define CRT_DEMAND_PAGE_READWRITE 0x04UL
#define CRT_DEMAND_PAGE_EXECUTE 0x10UL
#define CRT_DEMAND_PAGE_EXECUTE_READ 0x20UL
#define CRT_DEMAND_PAGE_EXECUTE_READWRITE 0x40UL
#define CRT_DEMAND_FILE_MAP_ALL_ACCESS 0xF001FUL

struct crt_demand_memory_information {
  void* BaseAddress;
  void* AllocationBase;
  unsigned long AllocationProtect;
  unsigned short PartitionId;
  size_t RegionSize;
  unsigned long State;
  unsigned long Protect;
  unsigned long Type;
};

struct crt_demand_range {
  uintptr_t base; /* the AllocationBase: ranges of different allocations are never merged */
  uintptr_t start;
  uintptr_t stop;
  unsigned long protect;
};

struct crt_demand_ranges {
  long count;
  struct crt_demand_range ranges[CRT_DEMAND_SLOTS];
};

/* Two copies of the table; the low bit of the version names the current one.
 *
 * Readers (the fault handlers among them) never wait: a thread can be suspended while it changes the
 * table (a garbage collector suspends its mutators and then reads their heap, faulting pages in). A
 * reader counts itself on the current copy for as long as it acts on what it read. A writer changes
 * the other copy, publishes it, and then waits for the old copy's readers to leave before it returns:
 * the caller's VirtualFree or VirtualProtect so comes after every commit made from the old table, and
 * no copy is written while somebody reads it. */
struct crt_demand_table {
  volatile long lock; /* writers only */
  volatile unsigned long version;
  volatile long readers[2];
  struct crt_demand_ranges copy[2];
};

__declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void*, size_t, unsigned long);
__declspec(dllimport) size_t __stdcall VirtualQuery(const void*, void*, size_t);
__declspec(dllimport) void* __stdcall CreateFileMappingA(void*, void*, unsigned long, unsigned long,
                                                         unsigned long, const char*);
__declspec(dllimport) void* __stdcall MapViewOfFile(void*, unsigned long, unsigned long, unsigned long, size_t);
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long);
__declspec(dllimport) int __stdcall SwitchToThread(void);

/* This image's view of the process table. A fork() child has its parent's values until it looks at
 * its own process id. */
static struct crt_demand_table* crt_demand_view;
static unsigned long crt_demand_view_pid;

static struct crt_demand_table* crt_demand_open(void) {
  unsigned long pid = GetCurrentProcessId();
  struct crt_demand_table* view = __atomic_load_n(&crt_demand_view, __ATOMIC_ACQUIRE);
  struct crt_demand_table* expected;
  char name[] = "Local\\crt-demand-00000000";
  unsigned long digits = pid;
  void* section;
  int i;

  if (view != 0 && __atomic_load_n(&crt_demand_view_pid, __ATOMIC_ACQUIRE) == pid) {
    return view;
  }
  for (i = (int)sizeof(name) - 2; i >= (int)sizeof(name) - 9; --i, digits >>= 4) {
    name[i] = "0123456789abcdef"[digits & 15];
  }
  /* A pagefile section, zero filled when new; the handle stays open so the name stays findable. */
  section = CreateFileMappingA((void*)(intptr_t)-1, 0, CRT_DEMAND_PAGE_READWRITE, 0,
                               (unsigned long)sizeof(struct crt_demand_table), name);
  if (section == 0) {
    return 0;
  }
  expected = view;
  view = (struct crt_demand_table*)MapViewOfFile(section, CRT_DEMAND_FILE_MAP_ALL_ACCESS, 0, 0, 0);
  if (view == 0) {
    CloseHandle(section);
    return 0;
  }
  if (!__atomic_compare_exchange_n(&crt_demand_view, &expected, view, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
    UnmapViewOfFile(view);
    CloseHandle(section);
    view = expected;
  }
  /* The view first: a matching pid never goes with a parent's view. */
  __atomic_store_n(&crt_demand_view_pid, pid, __ATOMIC_RELEASE);
  return view;
}

/* Returns the current copy, which stays unchanged until crt_demand_leave(). */
static const struct crt_demand_ranges* crt_demand_enter(struct crt_demand_table* table, unsigned long* side) {
  for (;;) {
    unsigned long version = __atomic_load_n(&table->version, __ATOMIC_SEQ_CST);

    *side = version & 1;
    __atomic_add_fetch(&table->readers[*side], 1, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&table->version, __ATOMIC_SEQ_CST) == version) return &table->copy[*side];
    __atomic_sub_fetch(&table->readers[*side], 1, __ATOMIC_SEQ_CST);
  }
}

static void crt_demand_leave(struct crt_demand_table* table, unsigned long side) {
  __atomic_sub_fetch(&table->readers[side], 1, __ATOMIC_SEQ_CST);
}

/* Takes the lock and returns the copy to change, holding what is current. */
static struct crt_demand_ranges* crt_demand_begin(struct crt_demand_table* table) {
  const struct crt_demand_ranges* from;
  struct crt_demand_ranges* to;
  unsigned long version;
  long i;

  while (__atomic_exchange_n(&table->lock, 1, __ATOMIC_ACQUIRE) != 0) {
    SwitchToThread();
  }
  version = __atomic_load_n(&table->version, __ATOMIC_RELAXED);
  from = &table->copy[version & 1];
  to = &table->copy[(version & 1) ^ 1];
  to->count = from->count;
  for (i = 0; i < from->count; ++i) to->ranges[i] = from->ranges[i];
  return to;
}

static void crt_demand_publish(struct crt_demand_table* table) {
  unsigned long version = __atomic_load_n(&table->version, __ATOMIC_RELAXED);

  __atomic_store_n(&table->version, version + 1, __ATOMIC_SEQ_CST);
  while (__atomic_load_n(&table->readers[version & 1], __ATOMIC_SEQ_CST) != 0) {
    SwitchToThread();
  }
  __atomic_store_n(&table->lock, 0, __ATOMIC_RELEASE);
}

/* The first range that ends above from and starts below stop. */
static int crt_demand_find(const struct crt_demand_ranges* current, uintptr_t from, uintptr_t stop,
                           struct crt_demand_range* found) {
  int any = 0;
  long i;

  for (i = 0; i < current->count; ++i) {
    struct crt_demand_range range = current->ranges[i];

    if (range.stop <= from || stop <= range.start) continue;
    if (!any || range.start < found->start) *found = range;
    any = 1;
  }
  return any;
}

/* crt_demand_find() for a caller that only asks, and commits nothing from the answer. */
static int crt_demand_next(struct crt_demand_table* table, uintptr_t from, uintptr_t stop,
                           struct crt_demand_range* found) {
  unsigned long side;
  int any = crt_demand_find(crt_demand_enter(table, &side), from, stop, found);

  crt_demand_leave(table, side);
  return any;
}

static int crt_demand_allows(unsigned long protect, uintptr_t access) {
  if (access == CRT_DEMAND_WRITE) {
    return protect == CRT_DEMAND_PAGE_READWRITE || protect == CRT_DEMAND_PAGE_EXECUTE_READWRITE;
  }
  if (access == CRT_DEMAND_EXECUTE) {
    return protect == CRT_DEMAND_PAGE_EXECUTE || protect == CRT_DEMAND_PAGE_EXECUTE_READ ||
           protect == CRT_DEMAND_PAGE_EXECUTE_READWRITE;
  }
  return protect == CRT_DEMAND_PAGE_READONLY || protect == CRT_DEMAND_PAGE_READWRITE ||
         protect == CRT_DEMAND_PAGE_EXECUTE_READ || protect == CRT_DEMAND_PAGE_EXECUTE_READWRITE;
}

/* Commits what is still only reserved in [start, stop), with protect. */
static int crt_demand_commit_reserved(uintptr_t start, uintptr_t stop, unsigned long protect) {
  int complete = 1;

  if (!crt_demand_allows(protect, CRT_DEMAND_READ) && !crt_demand_allows(protect, CRT_DEMAND_EXECUTE)) {
    return 1;
  }
  while (start < stop) {
    struct crt_demand_memory_information info;
    uintptr_t end;

    if (VirtualQuery((void*)start, &info, sizeof(info)) == 0) {
      return 0;
    }
    end = (uintptr_t)info.BaseAddress + info.RegionSize;
    if (end > stop) end = stop;
    if (info.State == CRT_DEMAND_MEM_RESERVE &&
        VirtualAlloc((void*)start, end - start, CRT_DEMAND_MEM_COMMIT, protect) == 0) {
      complete = 0;
    }
    start = end;
  }
  return complete;
}

/* Writer only. */
static int crt_demand_append(struct crt_demand_ranges* table, struct crt_demand_range range) {
  long i = 0;

  while (i < table->count) {
    struct crt_demand_range* other = &table->ranges[i];

    if (other->base == range.base && other->protect == range.protect && other->start <= range.stop &&
        range.start <= other->stop) {
      if (other->start < range.start) range.start = other->start;
      if (other->stop > range.stop) range.stop = other->stop;
      *other = table->ranges[--table->count];
      i = 0;
    } else {
      ++i;
    }
  }
  if (table->count >= CRT_DEMAND_SLOTS) {
    return 0;
  }
  table->ranges[table->count++] = range;
  return 1;
}

/* Writer only. Takes [start, stop) out of the table. A split that finds no free slot commits the
 * upper piece instead, so it stays usable. */
static void crt_demand_subtract(struct crt_demand_ranges* table, uintptr_t start, uintptr_t stop) {
  long i = 0;

  while (i < table->count) {
    struct crt_demand_range range = table->ranges[i];

    if (range.stop <= start || stop <= range.start) {
      ++i;
    } else if (start <= range.start && range.stop <= stop) {
      table->ranges[i] = table->ranges[--table->count];
    } else if (range.start < start && stop < range.stop) {
      table->ranges[i].stop = start;
      range.start = stop;
      if (table->count < CRT_DEMAND_SLOTS) {
        table->ranges[table->count++] = range;
      } else {
        crt_demand_commit_reserved(range.start, range.stop, range.protect);
      }
      ++i;
    } else {
      if (range.start < start) {
        table->ranges[i].stop = start;
      } else {
        table->ranges[i].start = stop;
      }
      ++i;
    }
  }
}

static uintptr_t crt_demand_page_up(uintptr_t value) {
  return (value + 0xFFF) & ~(uintptr_t)0xFFF;
}

/* The exception handlers' entry: non-zero when the faulting access can be retried. */
__attribute__((unused)) static int crt_demand_fault(uintptr_t address, uintptr_t access) {
  unsigned long last_error = GetLastError();
  struct crt_demand_table* table = crt_demand_open();
  struct crt_demand_range range;
  struct crt_demand_memory_information info;
  int handled = 0;

  if (table != 0 && address != UINTPTR_MAX) {
    unsigned long side;

    if (crt_demand_find(crt_demand_enter(table, &side), address, address + 1, &range) &&
        VirtualQuery((void*)(address & ~(uintptr_t)0xFFF), &info, sizeof(info)) != 0) {
      if (info.State == CRT_DEMAND_MEM_COMMIT) {
        /* Another thread committed it between the fault and now. */
        handled = crt_demand_allows(info.Protect, access);
      } else if (info.State == CRT_DEMAND_MEM_RESERVE && crt_demand_allows(range.protect, access)) {
        uintptr_t start = address & ~(CRT_DEMAND_CHUNK - 1);
        uintptr_t stop = start + CRT_DEMAND_CHUNK;

        if (start < range.start) start = range.start;
        if (stop > range.stop) stop = range.stop;
        handled = crt_demand_commit_reserved(start, stop, range.protect);
      }
    }
    crt_demand_leave(table, side);
  }
  SetLastError(last_error);
  return handled;
}

CRT_DEMAND_API int __crt_windows_demand_add(void* base, void* start, size_t length, unsigned long protect) {
  struct crt_demand_table* table = crt_demand_open();
  struct crt_demand_ranges* next;
  struct crt_demand_range range;
  int added;

  if (table == 0) return 0;
  range.base = (uintptr_t)base;
  range.start = (uintptr_t)start;
  range.stop = crt_demand_page_up((uintptr_t)start + length);
  range.protect = protect;
  next = crt_demand_begin(table);
  crt_demand_subtract(next, range.start, range.stop);
  added = crt_demand_append(next, range);
  crt_demand_publish(table);
  return added;
}

CRT_DEMAND_API void __crt_windows_demand_remove(void* start, size_t length) {
  struct crt_demand_table* table = crt_demand_open();
  uintptr_t first = (uintptr_t)start;
  uintptr_t stop = crt_demand_page_up(first + length);
  struct crt_demand_range found;

  /* Most memory is not recorded: do not take the lock for it. */
  if (table == 0 || !crt_demand_next(table, first, stop, &found)) return;
  crt_demand_subtract(crt_demand_begin(table), first, stop);
  crt_demand_publish(table);
}

CRT_DEMAND_API void __crt_windows_demand_protect(void* start, size_t length, unsigned long protect) {
  struct crt_demand_table* table = crt_demand_open();
  uintptr_t first = (uintptr_t)start;
  uintptr_t stop = crt_demand_page_up(first + length);
  struct crt_demand_ranges* next;
  struct crt_demand_range found;
  long i = 0;

  if (table == 0 || !crt_demand_next(table, first, stop, &found)) return;
  next = crt_demand_begin(table);
  while (i < next->count) {
    struct crt_demand_range part = next->ranges[i];

    if (part.protect == protect || part.stop <= first || stop <= part.start) {
      ++i;
      continue;
    }
    if (part.start < first) part.start = first;
    if (part.stop > stop) part.stop = stop;
    crt_demand_subtract(next, part.start, part.stop);
    part.protect = protect;
    if (!crt_demand_append(next, part)) {
      crt_demand_commit_reserved(part.start, part.stop, protect);
    }
    i = 0; /* the table was rearranged */
  }
  crt_demand_publish(table);
}

CRT_DEMAND_API int __crt_windows_demand_covered(const void* address, void** stop) {
  struct crt_demand_table* table = crt_demand_open();
  struct crt_demand_range range;

  if (table == 0 || !crt_demand_next(table, (uintptr_t)address, (uintptr_t)address + 1, &range)) return 0;
  *stop = (void*)range.stop;
  return 1;
}

/* Calls commit or decommit for every recorded part of [start, start + length). */
static void crt_demand_apply(uintptr_t start, size_t length, int commit) {
  unsigned long last_error = GetLastError();
  struct crt_demand_table* table = crt_demand_open();
  uintptr_t stop = crt_demand_page_up(start + length);
  struct crt_demand_range range;

  if (table != 0 && length != 0) {
    start &= ~(uintptr_t)0xFFF;
    unsigned long side;
    const struct crt_demand_ranges* current = crt_demand_enter(table, &side);

    while (start < stop && crt_demand_find(current, start, stop, &range)) {
      uintptr_t low = range.start > start ? range.start : start;
      uintptr_t high = range.stop < stop ? range.stop : stop;

      if (commit) {
        crt_demand_commit_reserved(low, high, range.protect);
      } else {
        VirtualFree((void*)low, high - low, CRT_DEMAND_MEM_DECOMMIT);
      }
      start = high;
    }
    crt_demand_leave(table, side);
  }
  SetLastError(last_error);
}

CRT_DEMAND_API void __crt_windows_demand_commit(const void* start, size_t length) {
  crt_demand_apply((uintptr_t)start, length, 1);
}

CRT_DEMAND_API void __crt_windows_demand_decommit(void* start, size_t length) {
  crt_demand_apply((uintptr_t)start, length, 0);
}
