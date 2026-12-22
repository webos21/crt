/* Demand commit for large MAP_NORESERVE mappings on Windows.
 *
 * Windows has no overcommit: committed memory is charged in full when it is committed. A large
 * MAP_NORESERVE mapping is address space that the program expects to touch only in part
 * (JavaScriptCore keeps a 4 GiB structure heap and a 1 GiB JIT pool that way), so the PAL only
 * reserves it and commits pages when they are first accessed, from a vectored exception handler.
 *
 * The kernel does not raise that exception for its own accesses: a system call that is handed a
 * reserved page fails instead. The PAL's I/O entries therefore commit their buffers first, and only
 * reservations of CRT_DEMAND_MINIMUM or more are committed on demand, so that ordinary heap memory,
 * which programs pass to any Win32 API, stays committed as before.
 *
 * The ranges are kept in a section named after the process, because a process can hold several
 * copies of this code (every image links the startup handler, and the CRT can be linked more than
 * once) and whichever handler runs first has to know them. The implementation is
 * libc/src/arch/windows/common/demand_commit_impl.h. */
#ifndef CRT_PRIVATE_CRT_WINDOWS_DEMAND_H
#define CRT_PRIVATE_CRT_WINDOWS_DEMAND_H

#include <stddef.h>
#include <stdint.h>

#define CRT_DEMAND_MINIMUM ((size_t)64 << 20)

/* Access kinds, as EXCEPTION_RECORD.ExceptionInformation[0] numbers them. */
#define CRT_DEMAND_READ 0
#define CRT_DEMAND_WRITE 1
#define CRT_DEMAND_EXECUTE 8

#ifndef CRT_DEMAND_STATIC
/* Installs this image's handler once. */
void __crt_windows_demand_install(void);
/* Records a reserved range of the allocation at base; 0 when the table is full. */
int __crt_windows_demand_add(void* base, void* start, size_t length, unsigned long protect);
/* The range is no longer mapped. */
void __crt_windows_demand_remove(void* start, size_t length);
/* mprotect(): pages committed from now on get the new protection. */
void __crt_windows_demand_protect(void* start, size_t length, unsigned long protect);
/* Non-zero when address is in a recorded range; *stop is that range's end. */
int __crt_windows_demand_covered(const void* address, void** stop);
/* Commits the recorded pages of a range: a buffer handed to the kernel, or MADV_WILLNEED. */
void __crt_windows_demand_commit(const void* start, size_t length);
/* MADV_DONTNEED: gives the recorded pages of a range back; they read as zero when next touched. */
void __crt_windows_demand_decommit(void* start, size_t length);
#endif

#endif
