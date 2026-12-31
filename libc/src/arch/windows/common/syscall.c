#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/vfs.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <private/crt_signal_channel.h>
#include <private/crt_signal_wait.h>
#include <private/crt_atomic.h>
#include <private/crt_dns.h>
#include <private/crt_fd_table.h>
#include <private/crt_fork_memcopy.h>
#include <private/crt_signal.h>
#include <private/crt_signal_backend.h>
#include <private/crt_spawn.h>
#include <private/crt_windows_demand.h>
#include <private/crt_windows_path_list.h>

typedef void* HANDLE;
typedef uintptr_t SOCKET;
typedef unsigned long DWORD;
typedef unsigned long ULONG;
typedef uint16_t WORD;
typedef int BOOL;
struct sockaddr;
struct crt_filetime;
typedef struct crt_overlapped {
  uintptr_t Internal;
  uintptr_t InternalHigh;
  union {
    struct {
      DWORD Offset;
      DWORD OffsetHigh;
    };
    void* Pointer;
  };
  HANDLE hEvent;
} OVERLAPPED;

struct crt_coord {
  short X;
  short Y;
};

struct crt_small_rect {
  short Left;
  short Top;
  short Right;
  short Bottom;
};

struct crt_console_screen_buffer_info {
  struct crt_coord dwSize;
  struct crt_coord dwCursorPosition;
  WORD wAttributes;
  struct crt_small_rect srWindow;
  struct crt_coord dwMaximumWindowSize;
};

struct crt_system_info {
  union {
    DWORD dwOemId;
    struct {
      WORD wProcessorArchitecture;
      WORD wReserved;
    };
  };
  DWORD dwPageSize;
  void* lpMinimumApplicationAddress;
  void* lpMaximumApplicationAddress;
  uintptr_t dwActiveProcessorMask;
  DWORD dwNumberOfProcessors;
  DWORD dwProcessorType;
  DWORD dwAllocationGranularity;
  WORD wProcessorLevel;
  WORD wProcessorRevision;
};

struct crt_memory_status_ex {
  DWORD dwLength;
  DWORD dwMemoryLoad;
  unsigned long long ullTotalPhys;
  unsigned long long ullAvailPhys;
  unsigned long long ullTotalPageFile;
  unsigned long long ullAvailPageFile;
  unsigned long long ullTotalVirtual;
  unsigned long long ullAvailVirtual;
  unsigned long long ullAvailExtendedVirtual;
};

#define CRT_FD_TABLE_SIZE 64

#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
#define GENERIC_READ ((DWORD)0x80000000)
#define GENERIC_WRITE ((DWORD)0x40000000)
#define DELETE 0x00010000
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define FILE_SHARE_DELETE 0x00000004
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_READONLY 0x00000001
#define FILE_ATTRIBUTE_NORMAL 0x00000080
#define MOVEFILE_REPLACE_EXISTING 0x00000001
/* FILE_INFO_BY_HANDLE_CLASS's FileRenameInfoEx entry (Windows 10 1709+)
 * and its own Flags bits -- see windows_rename_posix_semantics()'s own
 * comment for why this is worth reaching for. */
#define CRT_FILE_RENAME_INFO_EX 22
#define CRT_FILE_RENAME_FLAG_REPLACE_IF_EXISTS 0x00000001UL
#define CRT_FILE_RENAME_FLAG_POSIX_SEMANTICS 0x00000002UL
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400
#define FILE_TYPE_DISK 0x0001
#define FILE_TYPE_CHAR 0x0002
#define FILE_TYPE_PIPE 0x0003
#define INVALID_FILE_ATTRIBUTES ((DWORD)0xffffffffUL)
#define SYMBOLIC_LINK_FLAG_DIRECTORY 0x00000001
#define SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE 0x00000002
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000
/* FSCTL_GET_REPARSE_POINT = CTL_CODE(FILE_DEVICE_FILE_SYSTEM=9, 42,
 * METHOD_BUFFERED=0, FILE_ANY_ACCESS=0) = (9<<16)|(0<<14)|(42<<2)|0. */
#define FSCTL_GET_REPARSE_POINT 0x000900A8
#define IO_REPARSE_TAG_SYMLINK 0xA000000CUL
#define MAXIMUM_REPARSE_DATA_BUFFER_SIZE 16384
#define FILE_WRITE_ATTRIBUTES 0x00000100
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_RELEASE 0x00008000
#define MEM_DECOMMIT 0x00004000
#define MEM_FREE 0x00010000
#define MEM_PRIVATE 0x00020000
#define MEM_MAPPED 0x00040000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE 0x10
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define FILE_MAP_COPY 0x00000001
#define FILE_MAP_WRITE 0x00000002
#define FILE_MAP_READ 0x00000004
#define FILE_MAP_EXECUTE 0x00000020
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define WINDOWS_TICK 10000000ULL
#define SEC_TO_UNIX_EPOCH 11644473600ULL
#define DUPLICATE_SAME_ACCESS 0x00000002
#define HANDLE_FLAG_INHERIT 0x00000001
#define LOCKFILE_FAIL_IMMEDIATELY 0x00000001
#define LOCKFILE_EXCLUSIVE_LOCK 0x00000002
#define INVALID_SOCKET ((SOCKET)~(uintptr_t)0)
#define SOCKET_ERROR (-1)
#define SD_RECEIVE 0
#define SD_SEND 1
#define SD_BOTH 2
#define CRT_PUBLIC_SOL_SOCKET 1
#define CRT_PUBLIC_SO_REUSEADDR 2
#define CRT_PUBLIC_SO_ERROR 4
#define CRT_PUBLIC_SO_TYPE 3
#define CRT_PUBLIC_SHUT_RD 0
#define CRT_PUBLIC_SHUT_WR 1
#define CRT_WS_SOL_SOCKET 0xffff
#define CRT_WS_SO_REUSEADDR 0x0004
#define CRT_WS_SO_ERROR 0x1007
#define CRT_WS_SO_TYPE 0x1008
#define CRT_PUBLIC_AF_INET6 10
#define CRT_WS_AF_INET6 23
#define CRT_PUBLIC_IPPROTO_IPV6 41
#define CRT_WS_FIONREAD 0x4004667fUL
#define CRT_WS_FIONBIO 0x8004667eUL
#define CRT_WSAEWOULDBLOCK 10035
#define CRT_FD_KIND_NONE 0
#define CRT_FD_KIND_FILE 1
#define CRT_FD_KIND_SOCKET 2
/* A synthetic fd kind for /dev/urandom and /dev/random (see path_is_dev_
 * urandom()'s own comment): serviced entirely in-process by
 * __crt_sys_read() calling RtlGenRandom() directly, with no real
 * Windows HANDLE/SOCKET backing it at all -- fd_table[] holds an
 * arbitrary nonzero placeholder for this kind purely so alloc/close
 * bookkeeping (which already keys off "fd_table[fd] != 0" for a live
 * slot) keeps working unchanged. */
#define CRT_FD_KIND_URANDOM 3
/* Same synthetic-fd shape as CRT_FD_KIND_URANDOM, for /dev/zero: no real
 * Windows device name maps to it (unlike /dev/null -> the real "NUL"
 * device), and Windows has no "ZERO" device of its own. Serviced
 * in-process by __crt_sys_read() zero-filling the caller's buffer and
 * __crt_sys_write() discarding input, matching real /dev/zero semantics on
 * Linux/macOS (where this already works today via a real host device file,
 * no code needed there -- see path_is_dev_zero()'s own comment). */
#define CRT_FD_KIND_ZERO 4
/* Unlike CRT_FD_KIND_URANDOM/CRT_FD_KIND_ZERO above, this one IS backed
 * by a real Windows HANDLE -- a manual-reset Event object used purely as
 * a wait/wake primitive (never touched by ReadFile()/WriteFile()) so a
 * blocking read() on an empty eventfd can actually block efficiently in
 * the kernel instead of busy-polling, and so poll()/select() can learn
 * "readable" the same way they already do for a real handle. The actual
 * eventfd counter/semaphore-mode state lives in the parallel
 * fd_eventfd_counter[]/fd_eventfd_semaphore[] arrays below (see
 * __crt_sys_eventfd2()'s own comment for the full read()/write()
 * semantics and eventfd_lock's own comment for why one coarse global
 * lock is enough here). Gives real, working eventfd() on Windows for
 * the first time -- previously a permanent ENOSYS stub (see
 * libc/src/eventfd.c and HISTORY.md's 2026-08-17 entry) that a portable
 * consumer's own configure-time feature probe could still misdetect as
 * usable, exactly the bug this fixes for real rather than routing
 * around (see the curl Windows regression writeup in this same
 * session's HISTORY.md entry). */
#define CRT_FD_KIND_EVENTFD 5
/* ERROR_NO_DATA (232): a genuinely overloaded Win32 error code -- also
 * the exact error ReadFile() returns on an anonymous pipe placed into
 * PIPE_NOWAIT mode (via SetNamedPipeHandleState()) when no data is
 * currently available to read, per MSDN's own documented behavior for
 * nonblocking pipe reads. Historically mapped alongside
 * CRT_ERROR_BROKEN_PIPE straight to EPIPE below (its OTHER, more common
 * meaning: WriteFile() to a pipe whose read end has fully closed) --
 * left as EPIPE there for that case, and special-cased to EAGAIN only
 * inside __crt_sys_read()'s own pipe path, gated on this fd actually
 * being in this project's own O_NONBLOCK-tracked state (see
 * __crt_fd_set_status_flags), so a real broken-pipe WriteFile() failure
 * elsewhere is never reinterpreted as "try again". */
#define CRT_ERROR_NO_DATA 232
/* PIPE_NOWAIT/PIPE_WAIT: SetNamedPipeHandleState()'s wait-mode bit.
 * Anonymous pipes from CreatePipe() are always byte-mode
 * (PIPE_READMODE_BYTE, value 0, never message mode), so these two
 * values are a complete mode word on their own -- no need to read the
 * current mode back first. */
#define CRT_PIPE_NOWAIT 0x00000001UL
#define CRT_PIPE_WAIT 0x00000000UL
#define CRT_WAIT_OBJECT_0 0
#define CRT_WAIT_TIMEOUT 258
#define CRT_WAIT_FAILED 0xffffffffUL
#define CRT_INFINITE 0xffffffffUL
#define CRT_STARTF_USESTDHANDLES 0x00000100
#define CRT_CREATE_NEW_PROCESS_GROUP 0x00000200
#define CRT_CREATE_SUSPENDED 0x00000004
#define CRT_ERROR_BROKEN_PIPE 109
#define CRT_ERROR_HANDLE_EOF 38
#define CRT_ERROR_FILE_NOT_FOUND 2
#define CRT_STATUS_SUCCESS 0x00000000UL
#define CRT_STATUS_PROCESS_CLONED 0x00000129UL
#define CRT_RTL_CLONE_PROCESS_FLAGS_INHERIT_HANDLES 0x00000002UL
#define CRT_FROM_PROTOCOL_INFO (-1)
#define CRT_ENABLE_PROCESSED_INPUT 0x0001
#define CRT_ENABLE_LINE_INPUT 0x0002
#define CRT_ENABLE_ECHO_INPUT 0x0004
#define CRT_ENABLE_PROCESSED_OUTPUT 0x0001
#define CRT_ENABLE_WRAP_AT_EOL_OUTPUT 0x0002

/* CreatePipe()'s buffer size: NOT the system default (nSize=0, observed
 * ~4096 bytes on this host). Every pipe this file creates -- the general
 * pipe() syscall, the fd-snapshot bootstrap pipes used by posix_spawn()
 * and the aarch64 fork-capable self-relaunch's fd handoff -- has a
 * synchronous, pre-resume/pre-fork write into it on one side, so a
 * default-sized buffer deadlocks the moment that write exceeds it (there
 * is nothing to drain the pipe until the writer returns). Confirmed for
 * mksh's Windows port specifically: MKSH_CRT_SHELL_CHILD_SPEC
 * (shell/mksh/src/jobs.c's exchild()) deliberately skips a real fork()
 * for a pipeline stage that's a plain TCOM, to avoid the cost of this
 * platform's memory-copy fork() when the stage turns out to be an
 * external command (which can instead posix_spawn() directly,
 * concurrently with the rest of the pipeline). But when such a stage
 * resolves to a shell BUILTIN (e.g. `echo long-string | sed ...`)
 * instead, nothing ever forks a concurrent process for it -- the
 * builtin's write() into this pipe runs synchronously, in-process,
 * *before* the reader is ever spawned. Empirically confirmed via binary
 * search: writes up to ~4051 bytes completed, 4101+ hung indefinitely --
 * observed for real via GNU Autoconf's own `checking for a sed that does
 * not truncate output` self test, which pipes an ~11KB doubled string
 * built by `echo` into `sed`. A generous fixed buffer sidesteps this for
 * any realistic single synchronous write without touching mksh's
 * job-control/fork semantics or the fd-snapshot protocol's own
 * suspend/resume ordering; it is not a fix for true producer/consumer
 * concurrency (a write larger than this would still deadlock), just a
 * large enough ceiling that it doesn't matter in practice. See
 * docs/design/windows_fork_emulation.md for the fork()-cost background. */
#define CRT_PIPE_BUFFER_SIZE (4 * 1024 * 1024)

#if defined(_M_IX86) || defined(__i386__)
#define CRT_WINAPI __stdcall
#else
#define CRT_WINAPI
#endif

struct crt_startupinfo {
  DWORD cb;
  char* lpReserved;
  char* lpDesktop;
  char* lpTitle;
  DWORD dwX;
  DWORD dwY;
  DWORD dwXSize;
  DWORD dwYSize;
  DWORD dwXCountChars;
  DWORD dwYCountChars;
  DWORD dwFillAttribute;
  DWORD dwFlags;
  WORD wShowWindow;
  WORD cbReserved2;
  unsigned char* lpReserved2;
  HANDLE hStdInput;
  HANDLE hStdOutput;
  HANDLE hStdError;
};

struct crt_process_information {
  HANDLE hProcess;
  HANDLE hThread;
  DWORD dwProcessId;
  DWORD dwThreadId;
};

struct crt_client_id {
  HANDLE UniqueProcess;
  HANDLE UniqueThread;
};

struct crt_rtl_user_process_information {
  ULONG Length;
  HANDLE Process;
  HANDLE Thread;
  struct crt_client_id ClientId;
  unsigned char ImageInformation[256];
};

__declspec(dllimport) HANDLE CRT_WINAPI GetStdHandle(DWORD nStdHandle);
/* Used by windows_posix_drive_letter() below -- see its comment. */
__declspec(dllimport) DWORD CRT_WINAPI GetLogicalDrives(void);
/* TEMPORARY, for the 2026-09-10 handle-leak investigation -- see
 * crt_debug_spawn_trace()'s own comment. Remove together with it. */
__declspec(dllimport) BOOL CRT_WINAPI GetProcessHandleCount(HANDLE hProcess, DWORD* pdwHandleCount);
__declspec(dllimport) DWORD CRT_WINAPI GetLastError(void);
__declspec(dllimport) void CRT_WINAPI SetLastError(DWORD dwErrCode);
__declspec(dllimport) BOOL CRT_WINAPI GetConsoleMode(HANDLE hConsoleHandle, DWORD* lpMode);
__declspec(dllimport) BOOL CRT_WINAPI SetConsoleMode(HANDLE hConsoleHandle, DWORD dwMode);
__declspec(dllimport) HANDLE CRT_WINAPI LoadLibraryA(const char* lpLibFileName);
__declspec(dllimport) void* CRT_WINAPI GetProcAddress(HANDLE hModule, const char* lpProcName);
__declspec(dllimport) DWORD CRT_WINAPI GetModuleFileNameA(
    HANDLE hModule,
    char* lpFilename,
    DWORD nSize);
__declspec(dllimport) BOOL CRT_WINAPI CreateProcessA(
    const char* lpApplicationName,
    char* lpCommandLine,
    void* lpProcessAttributes,
    void* lpThreadAttributes,
    BOOL bInheritHandles,
    DWORD dwCreationFlags,
    void* lpEnvironment,
    const char* lpCurrentDirectory,
    struct crt_startupinfo* lpStartupInfo,
    struct crt_process_information* lpProcessInformation);
__declspec(dllimport) DWORD CRT_WINAPI SearchPathA(
    const char* lpPath,
    const char* lpFileName,
    const char* lpExtension,
    DWORD nBufferLength,
    char* lpBuffer,
    char** lpFilePart);
__declspec(dllimport) DWORD CRT_WINAPI WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
__declspec(dllimport) DWORD CRT_WINAPI WaitForMultipleObjects(
    DWORD nCount,
    const HANDLE* lpHandles,
    BOOL bWaitAll,
    DWORD dwMilliseconds);
__declspec(dllimport) HANDLE CRT_WINAPI CreateEventA(
    void* lpEventAttributes,
    BOOL bManualReset,
    BOOL bInitialState,
    const char* lpName);
__declspec(dllimport) BOOL CRT_WINAPI SetEvent(HANDLE hEvent);
__declspec(dllimport) BOOL CRT_WINAPI ResetEvent(HANDLE hEvent);
__declspec(dllimport) BOOL CRT_WINAPI GetExitCodeProcess(HANDLE hProcess, DWORD* lpExitCode);
__declspec(dllimport) DWORD CRT_WINAPI ResumeThread(HANDLE hThread);
__declspec(dllimport) BOOL CRT_WINAPI TerminateProcess(HANDLE hProcess, unsigned int uExitCode);
__declspec(dllimport) HANDLE CRT_WINAPI CreateJobObjectA(void* attributes, const char* name);
__declspec(dllimport) BOOL CRT_WINAPI SetInformationJobObject(HANDLE job, int info_class, void* info, DWORD length);
__declspec(dllimport) BOOL CRT_WINAPI InitializeProcThreadAttributeList(void* list, DWORD count, DWORD flags,
                                                                       size_t* size);
__declspec(dllimport) BOOL CRT_WINAPI UpdateProcThreadAttribute(void* list, DWORD flags, size_t attribute,
                                                               void* value, size_t size, void* previous,
                                                               size_t* returned);
__declspec(dllimport) void CRT_WINAPI DeleteProcThreadAttributeList(void* list);
__declspec(dllimport) BOOL CRT_WINAPI AssignProcessToJobObject(HANDLE job, HANDLE process);
__declspec(dllimport) BOOL CRT_WINAPI TerminateJobObject(HANDLE job, unsigned int exit_code);
__declspec(dllimport) BOOL CRT_WINAPI IsProcessInJob(HANDLE process, HANDLE job, BOOL* result);
__declspec(dllimport) BOOL CRT_WINAPI WriteProcessMemory(
    HANDLE process, void* address, const void* buffer, size_t size, size_t* written);
__declspec(dllimport) BOOL CRT_WINAPI QueryInformationJobObject(
    HANDLE job, int information_class, void* information, DWORD size, DWORD* returned);
struct crt_job_accounting {
  int64_t user_time, kernel_time, period_user_time, period_kernel_time;
  DWORD page_faults, total_processes, active_processes, terminated_processes;
};
__declspec(dllimport) HANDLE CRT_WINAPI CreateFileA(
    const char* lpFileName,
    DWORD dwDesiredAccess,
    DWORD dwShareMode,
    void* lpSecurityAttributes,
    DWORD dwCreationDisposition,
    DWORD dwFlagsAndAttributes,
    HANDLE hTemplateFile);
__declspec(dllimport) BOOL CRT_WINAPI ReadFile(
    HANDLE hFile,
    void* lpBuffer,
    DWORD nNumberOfBytesToRead,
    DWORD* lpNumberOfBytesRead,
    void* lpOverlapped);
__declspec(dllimport) BOOL CRT_WINAPI WriteFile(
    HANDLE hFile,
    const void* lpBuffer,
    DWORD nNumberOfBytesToWrite,
    DWORD* lpNumberOfBytesWritten,
    void* lpOverlapped);
__declspec(dllimport) BOOL CRT_WINAPI CloseHandle(HANDLE hObject);
__declspec(dllimport) BOOL CRT_WINAPI DeleteFileA(const char* lpFileName);
__declspec(dllimport) DWORD CRT_WINAPI GetTempPathA(DWORD nBufferLength, char* lpBuffer);
__declspec(dllimport) unsigned int CRT_WINAPI GetWindowsDirectoryA(char* lpBuffer, unsigned int uSize);
__declspec(dllimport) BOOL CRT_WINAPI MoveFileExA(
    const char* lpExistingFileName,
    const char* lpNewFileName,
    DWORD dwFlags);
__declspec(dllimport) BOOL CRT_WINAPI CreateDirectoryA(
    const char* lpPathName,
    void* lpSecurityAttributes);
__declspec(dllimport) BOOL CRT_WINAPI RemoveDirectoryA(const char* lpPathName);
__declspec(dllimport) BOOL CRT_WINAPI SetCurrentDirectoryA(const char* lpPathName);
__declspec(dllimport) DWORD CRT_WINAPI GetCurrentDirectoryA(DWORD nBufferLength, char* lpBuffer);
__declspec(dllimport) DWORD CRT_WINAPI GetFileAttributesA(const char* lpFileName);
__declspec(dllimport) BOOL CRT_WINAPI SetFileAttributesA(const char* lpFileName, DWORD dwFileAttributes);
/* Real winnt.h/winbase.h declare this returning BOOLEAN (a single byte), not
 * BOOL (a 4-byte int) -- but kernel32's compiled implementation zero-extends
 * the byte result into the full return register on both x86_64 and aarch64
 * (the universal ABI convention for small integer returns), so treating it
 * as BOOL and checking for zero/nonzero works correctly, matching how
 * mingw-w64 and other third-party bindings commonly declare it too. */
__declspec(dllimport) BOOL CRT_WINAPI CreateSymbolicLinkA(
    const char* lpSymlinkFileName,
    const char* lpTargetFileName,
    DWORD dwFlags);
/* Same BOOL-return zero-extension ABI note as CreateSymbolicLinkA above. */
__declspec(dllimport) BOOL CRT_WINAPI CreateHardLinkA(
    const char* lpFileName,
    const char* lpExistingFileName,
    void* lpSecurityAttributes);
__declspec(dllimport) void CRT_WINAPI GetSystemInfo(struct crt_system_info* lpSystemInfo);
__declspec(dllimport) BOOL CRT_WINAPI GlobalMemoryStatusEx(
    struct crt_memory_status_ex* lpBuffer);
__declspec(dllimport) DWORD CRT_WINAPI GetFullPathNameA(
    const char* lpFileName,
    DWORD nBufferLength,
    char* lpBuffer,
    char** lpFilePart);
__declspec(dllimport) DWORD CRT_WINAPI GetFinalPathNameByHandleA(
    HANDLE hFile,
    char* lpszFilePath,
    DWORD cchFilePath,
    DWORD dwFlags);
__declspec(dllimport) BOOL CRT_WINAPI DeviceIoControl(
    HANDLE hDevice,
    DWORD dwIoControlCode,
    void* lpInBuffer,
    DWORD nInBufferSize,
    void* lpOutBuffer,
    DWORD nOutBufferSize,
    DWORD* lpBytesReturned,
    void* lpOverlapped);
/* CP_ACP=0: convert using the system default (non-Unicode) ANSI code
 * page -- matching every other narrow-char *A Win32 API this file
 * already calls (CreateFileA, GetFullPathNameA, ...), so a symlink
 * target read back via readlink() round-trips through the same encoding
 * a caller's own path strings (passed to symlink()/open()/etc, all *A
 * APIs) already use. */
__declspec(dllimport) int CRT_WINAPI WideCharToMultiByte(
    unsigned int CodePage,
    DWORD dwFlags,
    const uint16_t* lpWideCharStr,
    int cchWideChar,
    char* lpMultiByteStr,
    int cbMultiByte,
    const char* lpDefaultChar,
    BOOL* lpUsedDefaultChar);
/* The reverse direction of WideCharToMultiByte above, same CP_ACP=0
 * reasoning -- needed to build the wide FileName field
 * windows_rename_posix_semantics() hands to SetFileInformationByHandle()
 * below, since that API (unlike every other Win32 call this file makes)
 * has no narrow-char *A entry point at all. */
__declspec(dllimport) int CRT_WINAPI MultiByteToWideChar(
    unsigned int CodePage,
    DWORD dwFlags,
    const char* lpMultiByteStr,
    int cbMultiByte,
    uint16_t* lpWideCharStr,
    int cchWideChar);
__declspec(dllimport) BOOL CRT_WINAPI SetFileInformationByHandle(
    HANDLE hFile,
    DWORD FileInformationClass,
    const void* lpFileInformation,
    DWORD dwBufferSize);
__declspec(dllimport) HANDLE CRT_WINAPI GetCurrentProcess(void);
struct crt_win_process_memory_counters {
  DWORD cb;
  DWORD PageFaultCount;
  size_t PeakWorkingSetSize;
  size_t WorkingSetSize;
  size_t QuotaPeakPagedPoolUsage;
  size_t QuotaPagedPoolUsage;
  size_t QuotaPeakNonPagedPoolUsage;
  size_t QuotaNonPagedPoolUsage;
  size_t PagefileUsage;
  size_t PeakPagefileUsage;
};
/* kernel32's export of psapi's GetProcessMemoryInfo (Windows 7 and later). */
__declspec(dllimport) BOOL CRT_WINAPI K32GetProcessMemoryInfo(
    HANDLE hProcess,
    struct crt_win_process_memory_counters* counters,
    DWORD cb);
__declspec(dllimport) HANDLE CRT_WINAPI OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId);
__declspec(dllimport) BOOL CRT_WINAPI DuplicateHandle(
    HANDLE hSourceProcessHandle,
    HANDLE hSourceHandle,
    HANDLE hTargetProcessHandle,
    HANDLE* lpTargetHandle,
    DWORD dwDesiredAccess,
    BOOL bInheritHandle,
    DWORD dwOptions);
__declspec(dllimport) BOOL CRT_WINAPI GetHandleInformation(
    HANDLE hObject,
    DWORD* lpdwFlags);
__declspec(dllimport) BOOL CRT_WINAPI SetHandleInformation(
    HANDLE hObject,
    DWORD dwMask,
    DWORD dwFlags);
__declspec(dllimport) BOOL CRT_WINAPI CreatePipe(
    HANDLE* hReadPipe,
    HANDLE* hWritePipe,
    void* lpPipeAttributes,
    DWORD nSize);
__declspec(dllimport) DWORD CRT_WINAPI GetFileType(HANDLE hFile);
__declspec(dllimport) BOOL CRT_WINAPI PeekNamedPipe(
    HANDLE hNamedPipe,
    void* lpBuffer,
    DWORD nBufferSize,
    DWORD* lpBytesRead,
    DWORD* lpTotalBytesAvail,
    DWORD* lpBytesLeftThisMessage);
__declspec(dllimport) BOOL CRT_WINAPI SetNamedPipeHandleState(
    HANDLE hNamedPipe,
    DWORD* lpMode,
    DWORD* lpMaxCollectionCount,
    DWORD* lpCollectDataTimeout);
__declspec(dllimport) BOOL CRT_WINAPI GetConsoleScreenBufferInfo(
    HANDLE hConsoleOutput,
    struct crt_console_screen_buffer_info* lpConsoleScreenBufferInfo);
__declspec(dllimport) BOOL CRT_WINAPI GetNumberOfConsoleInputEvents(
    HANDLE hConsoleInput,
    DWORD* lpcNumberOfEvents);
__declspec(dllimport) BOOL CRT_WINAPI SetFilePointerEx(
    HANDLE hFile,
    long long liDistanceToMove,
    long long* lpNewFilePointer,
    DWORD dwMoveMethod);
__declspec(dllimport) BOOL CRT_WINAPI SetEndOfFile(HANDLE hFile);
__declspec(dllimport) BOOL CRT_WINAPI FlushFileBuffers(HANDLE hFile);
__declspec(dllimport) BOOL CRT_WINAPI FlushConsoleInputBuffer(HANDLE hConsoleInput);
__declspec(dllimport) BOOL CRT_WINAPI LockFileEx(
    HANDLE hFile,
    DWORD dwFlags,
    DWORD dwReserved,
    DWORD nNumberOfBytesToLockLow,
    DWORD nNumberOfBytesToLockHigh,
    OVERLAPPED* lpOverlapped);
__declspec(dllimport) BOOL CRT_WINAPI UnlockFileEx(
    HANDLE hFile,
    DWORD dwReserved,
    DWORD nNumberOfBytesToUnlockLow,
    DWORD nNumberOfBytesToUnlockHigh,
    OVERLAPPED* lpOverlapped);
__declspec(dllimport) BOOL CRT_WINAPI SetFileTime(
    HANDLE hFile,
    const struct crt_filetime* lpCreationTime,
    const struct crt_filetime* lpLastAccessTime,
    const struct crt_filetime* lpLastWriteTime);
__declspec(dllimport) BOOL CRT_WINAPI GetDiskFreeSpaceExA(
    const char* lpDirectoryName,
    unsigned long long* lpFreeBytesAvailableToCaller,
    unsigned long long* lpTotalNumberOfBytes,
    unsigned long long* lpTotalNumberOfFreeBytes);
__declspec(dllimport) void* CRT_WINAPI VirtualAlloc(
    void* lpAddress,
    size_t dwSize,
    DWORD flAllocationType,
    DWORD flProtect);
struct crt_memory_basic_information {
  void* BaseAddress;
  void* AllocationBase;
  DWORD AllocationProtect;
  DWORD PartitionId;
  size_t RegionSize;
  DWORD State;
  DWORD Protect;
  DWORD Type;
};
__declspec(dllimport) size_t CRT_WINAPI VirtualQuery(
    const void* lpAddress,
    struct crt_memory_basic_information* lpBuffer,
    size_t dwLength);
__declspec(dllimport) BOOL CRT_WINAPI VirtualFree(
    void* lpAddress,
    size_t dwSize,
    DWORD dwFreeType);
__declspec(dllimport) BOOL CRT_WINAPI VirtualProtect(
    void* lpAddress,
    size_t dwSize,
    DWORD flNewProtect,
    DWORD* lpflOldProtect);
__declspec(dllimport) HANDLE CRT_WINAPI CreateFileMappingA(
    HANDLE hFile,
    void* lpFileMappingAttributes,
    DWORD flProtect,
    DWORD dwMaximumSizeHigh,
    DWORD dwMaximumSizeLow,
    const char* lpName);
__declspec(dllimport) void* CRT_WINAPI MapViewOfFileEx(
    HANDLE hFileMappingObject,
    DWORD dwDesiredAccess,
    DWORD dwFileOffsetHigh,
    DWORD dwFileOffsetLow,
    size_t dwNumberOfBytesToMap,
    void* lpBaseAddress);
__declspec(dllimport) BOOL CRT_WINAPI UnmapViewOfFile(const void* lpBaseAddress);
__declspec(dllimport) BOOL CRT_WINAPI FlushViewOfFile(
    const void* lpBaseAddress,
    size_t dwNumberOfBytesToFlush);
__declspec(dllimport) BOOL CRT_WINAPI VirtualLock(void* lpAddress, size_t dwSize);
__declspec(dllimport) BOOL CRT_WINAPI VirtualUnlock(void* lpAddress, size_t dwSize);
struct crt_filetime {
  DWORD low;
  DWORD high;
};
struct crt_by_handle_file_information {
  DWORD file_attributes;
  struct crt_filetime creation_time;
  struct crt_filetime last_access_time;
  struct crt_filetime last_write_time;
  DWORD volume_serial_number;
  DWORD file_size_high;
  DWORD file_size_low;
  DWORD number_of_links;
  DWORD file_index_high;
  DWORD file_index_low;
};
__declspec(dllimport) void CRT_WINAPI GetSystemTimeAsFileTime(struct crt_filetime* lpSystemTimeAsFileTime);
__declspec(dllimport) BOOL CRT_WINAPI GetFileInformationByHandle(
    HANDLE hFile,
    struct crt_by_handle_file_information* lpFileInformation);
__declspec(dllimport) BOOL CRT_WINAPI QueryPerformanceCounter(long long* lpPerformanceCount);
__declspec(dllimport) BOOL CRT_WINAPI QueryPerformanceFrequency(long long* lpFrequency);
__declspec(dllimport) void CRT_WINAPI Sleep(DWORD dwMilliseconds);
__declspec(dllimport) DWORD CRT_WINAPI GetCurrentThreadId(void);
__declspec(dllimport) DWORD CRT_WINAPI GetCurrentProcessId(void);
__declspec(dllimport) void CRT_WINAPI ExitThread(DWORD dwExitCode);
__declspec(dllimport) void CRT_WINAPI ExitProcess(unsigned int uExitCode);
__declspec(dllimport) char* CRT_WINAPI GetEnvironmentStringsA(void);
__declspec(dllimport) BOOL CRT_WINAPI FreeEnvironmentStringsA(char* lpszEnvironmentBlock);

static HANDLE fd_table[CRT_FD_TABLE_SIZE];
/* Keep a slot's handle and metadata under the same allocator ownership. */
static crt_spinlock fd_slots_lock = CRT_SPINLOCK_INIT;
static int fd_kind[CRT_FD_TABLE_SIZE];
static int fd_flags[CRT_FD_TABLE_SIZE];
/* O_NONBLOCK, tracked separately from fd_flags (an fcntl "fd flag" --
 * F_GETFD/F_SETFD -- namespace; O_NONBLOCK is a "file status flag" --
 * F_GETFL/F_SETFL -- namespace, kept apart the same way real fcntl(2)
 * keeps them apart) -- see __crt_fd_get_status_flags/
 * __crt_fd_set_status_flags below for the real implementation this
 * backs. */
static int fd_nonblock[CRT_FD_TABLE_SIZE];
/* AF_UNIX SOCK_SEQPACKET (see the "AF_UNIX on Windows" block): a Winsock stream socket this PAL frames. */
struct crt_seq_rx;
static unsigned char fd_socket_seqpacket[CRT_FD_TABLE_SIZE];
static struct crt_seq_rx* fd_seq_rx[CRT_FD_TABLE_SIZE];
static DWORD fd_seq_peer_pid[CRT_FD_TABLE_SIZE];
/* Set only for the write end of an anonymous pipe (see __crt_sys_pipe()
 * below). Windows' own PeekNamedPipe() -- what poll_handle() otherwise
 * calls unconditionally on any FILE_TYPE_PIPE handle to answer POLLIN --
 * does not behave the documented way when given a write-only pipe
 * handle: found for real via toybox's `timeout` applet hanging, root-
 * caused with a minimal standalone repro showing poll() on a fresh,
 * nothing-ever-written-to pipe's write end reports POLLIN ready almost
 * instantly instead of correctly blocking. A write end can never
 * legitimately satisfy POLLIN (there is nothing to read from it), so
 * poll_handle() below skips the PeekNamedPipe() call entirely for a
 * fd flagged here rather than trusting its result. */
static unsigned char fd_pipe_write_only[CRT_FD_TABLE_SIZE];
/* CRT_FD_KIND_EVENTFD's own counter/semaphore-mode state -- see that
 * fd kind's own comment above and __crt_sys_eventfd2()'s own comment
 * below for the real read()/write() semantics these back. Both arrays,
 * and the Event HANDLE in fd_table[]'s own signaled state, are only
 * ever touched while holding eventfd_lock. */
static unsigned long long fd_eventfd_counter[CRT_FD_TABLE_SIZE];
static unsigned char fd_eventfd_semaphore[CRT_FD_TABLE_SIZE];
/* One coarse, global lock for every eventfd's counter + its Event
 * HANDLE's signaled state together, rather than a per-fd lock: eventfd
 * is not a hot path anywhere in this project (curl, its first real
 * consumer, ends up NOT using it at all -- see curl.json's own notes --
 * this exists for future/general portable-code consumers), and a single
 * lock makes "the counter and the event's signaled state can never be
 * observed out of sync by another thread" trivially true instead of
 * something a per-fd lock would need just as much care to prove. */
static crt_spinlock eventfd_lock = CRT_SPINLOCK_INIT;
/* __crt_sys_tcgetattr()/__crt_sys_tcsetattr() round-trip fidelity: Windows
 * console mode (SetConsoleMode/GetConsoleMode) only exposes three of the
 * ~30 POSIX termios bits this PAL cares about (ISIG/IEXTEN via
 * ENABLE_PROCESSED_INPUT, ICANON via ENABLE_LINE_INPUT, and ECHO+ECHOE+
 * ECHOK collapsed into the single ENABLE_ECHO_INPUT bit -- Windows has no
 * separate "visually erase on backspace" vs. "visually erase whole line on
 * kill char" concept, both ride on the one echo bit). Before this shadow
 * was added, tcgetattr() just re-derived c_iflag/c_oflag/c_cflag/c_cc[]/
 * speeds from hardcoded constants every call and ignored whatever
 * tcsetattr() had actually been asked to set for anything outside those
 * three real bits -- found for real via toybox's `stty` applet: `stty
 * -echo` legitimately suppresses real console echo (ENABLE_ECHO_INPUT
 * cleared correctly), but the immediate tcgetattr()-based verify every
 * well-behaved stty implementation does afterward then read back
 * ECHO|ECHOE|ECHOK all bundled-clear together, even though the caller
 * only asked to clear ECHO -- a real, general round-trip mismatch, not an
 * stty-specific one. Once tcsetattr() has been called on an fd at least
 * once, fd_termios_shadow[fd] holds the exact struct termios it was last
 * asked to set (valid iff fd_termios_shadow_valid[fd]), and tcgetattr()
 * returns that verbatim instead of re-deriving defaults -- full POSIX
 * round-trip fidelity for every field, even the ones (c_cc[], speeds,
 * most of c_iflag/c_oflag/c_cflag) Windows' console has no real backing
 * for at all, matching how a real termios-capable OS lets you "set" values
 * a particular device doesn't act on but still reports back faithfully.
 * A never-set fd keeps today's original behavior: derive a sane initial
 * reading from the real console mode bits. See TODO.md/HISTORY.md's
 * 2026-08-16 entries. */
static struct termios fd_termios_shadow[CRT_FD_TABLE_SIZE];
static unsigned char fd_termios_shadow_valid[CRT_FD_TABLE_SIZE];
static int fd_table_initialized;
static int winsock_initialized;
/* RtlGenRandom (exported as SystemFunction036 from advapi32.dll): backs
 * the real /dev/urandom device below. See that device's own comment
 * and init_rng_source()/__crt_sys_urandom_fill() for the full trail --
 * loaded via GetProcAddress the same way winsock is, not a static
 * import-library dependency (this project's default Windows link set
 * only pulls in kernel32.lib/synchronization.lib). Real winnt.h
 * declares this returning BOOLEAN (a single byte), not BOOL (a 4-byte
 * int) -- same zero-extension ABI reasoning as CreateSymbolicLinkA's
 * own comment above applies here too, so declaring it BOOL is safe. */
typedef BOOL(CRT_WINAPI* crt_rtl_gen_random_fn)(void*, unsigned long);
static crt_rtl_gen_random_fn rtl_gen_random;
static DWORD rng_process_id;
static unsigned long long windows_fork_epoch;

unsigned long long __crt_windows_fork_epoch(void) {
  return __atomic_load_n(&windows_fork_epoch, __ATOMIC_RELAXED);
}
#if !defined(__aarch64__) && !defined(_M_ARM64) && !defined(__x86_64__) && !defined(_M_X64)
static int ntdll_initialized;
#endif
/* Set once, in the RtlCloneUserProcess child branch of __crt_sys_fork().
 * A process with this flag set is a raw NT-level clone that never went
 * through CreateProcess's CSRSS registration handshake: CreateProcessA
 * (and anything else that needs a working CSR connection) crashes if
 * called directly from here. See docs/design/windows_fork_emulation.md, "Chosen
 * Direction: Spawn Broker". */
static int windows_unregistered_clone;
static HANDLE child_process_table[CRT_FD_TABLE_SIZE];
static DWORD child_pid_table[CRT_FD_TABLE_SIZE];
/* Parallel to child_process_table: 1 once a live, not-yet-reaped child's
 * process handle has been observed signaled (exited) by
 * __crt_windows_take_sigchld() below, so the same exit is not
 * reported as a fresh SIGCHLD-worthy event on every subsequent check --
 * matches real SIGCHLD's edge-triggered semantics (delivered once per state
 * transition, not repeatedly while a zombie sits unreaped). See
 * docs/design/signal_delivery.md, "Windows". */
static unsigned char child_notified_table[CRT_FD_TABLE_SIZE];
static HANDLE private_wait_process;
static DWORD private_wait_pid;

/* Only groups created by this process's spawn are cancellable here. A private, non-inheritable
 * job captures descendants, including native host tools, before the leader can run. Keep it
 * independently of waitpid's child registry: reaping a leader must not orphan its live tree.
 * Jobs have no breakaway or kill-on-close policy; normal parent exit keeps POSIX children alive.
 * This is owned-tree cancellation, not general setpgid/session or catchable-signal support. */
/* The first half of the table holds spawned groups. The second holds one job per fork() child,
 * empty until that child joins it with setpgid(0, 0): the group exists while the job has members. */
#define CRT_GROUP_SLOTS (2 * CRT_FD_TABLE_SIZE)
static HANDLE owned_spawn_jobs[CRT_GROUP_SLOTS];
static DWORD owned_spawn_pids[CRT_GROUP_SLOTS];
/* Pin the leader's process object even after waitpid closes its handle, preventing Windows
 * from reusing its PID while descendants still make that owned group addressable. */
static HANDLE owned_spawn_leaders[CRT_GROUP_SLOTS];
/* fork(): the job of the child being made; in a child, its handle to join with (0: none). */
static HANDLE forking_group_job;
static HANDLE own_group_job;
/* The counter section of each job above (signal_channel.c), and the same pair for fork(). */
static struct crt_signal_channel owned_group_sections[CRT_GROUP_SLOTS];
static HANDLE forking_group_section;
static HANDLE own_group_section;
static crt_spinlock owned_spawn_lock = CRT_SPINLOCK_INIT;

static int map_windows_error(DWORD error);
static void unmapped_after_fork_child(void);

static int owned_spawn_job_empty(HANDLE job) {
  struct crt_job_accounting info;
  return QueryInformationJobObject(job, 1 /* JobObjectBasicAccountingInformation */,
      &info, sizeof(info), 0) && info.active_processes == 0;
}

static void release_group_slot(int i) {
  CloseHandle(owned_spawn_jobs[i]);
  __crt_windows_channel_discard(&owned_group_sections[i]);
  if (owned_spawn_leaders[i] != 0) CloseHandle(owned_spawn_leaders[i]);
  owned_spawn_leaders[i] = 0;
  owned_spawn_jobs[i] = 0;
  owned_spawn_pids[i] = 0;
}

/* Under owned_spawn_lock. A slot with pid zero is an in-flight spawn or fork(). An empty job is done
 * with only once its leader ended: until then a fork() child may still join it. */
static void reclaim_group_slot(int i) {
  if (owned_spawn_jobs[i] != 0 && owned_spawn_pids[i] != 0 && owned_spawn_job_empty(owned_spawn_jobs[i]) &&
      WaitForSingleObject(owned_spawn_leaders[i], 0) == CRT_WAIT_OBJECT_0) {
    release_group_slot(i);
  }
}

static long reserve_owned_spawn_job(int* slot, HANDLE* job) {
  int i;
  HANDLE created = CreateJobObjectA(0, 0);
  if (created == 0) return -map_windows_error(GetLastError());
  crt_spin_lock(&owned_spawn_lock);
  for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
    reclaim_group_slot(i);
    if (owned_spawn_jobs[i] == 0) {
      owned_spawn_jobs[i] = created;
      owned_spawn_pids[i] = 0;
      (void)__crt_windows_group_create(&owned_group_sections[i]);
      *slot = i;
      *job = created;
      crt_spin_unlock(&owned_spawn_lock);
      return 0;
    }
  }
  crt_spin_unlock(&owned_spawn_lock);
  CloseHandle(created);
  return -EAGAIN;
}

static long attach_owned_spawn_job(int slot, HANDLE job, HANDLE process) {
  HANDLE leader = 0;
  if (!DuplicateHandle(GetCurrentProcess(), process, GetCurrentProcess(), &leader,
                       0, 0, DUPLICATE_SAME_ACCESS)) return -map_windows_error(GetLastError());
  if (!AssignProcessToJobObject(job, process)) {
    long result = -map_windows_error(GetLastError());
    CloseHandle(leader);
    return result;
  }
  crt_spin_lock(&owned_spawn_lock);
  owned_spawn_leaders[slot] = leader;
  crt_spin_unlock(&owned_spawn_lock);
  return 0;
}

static void finish_owned_spawn_job(int slot, long error, DWORD pid) {
  if (slot < 0) return;
  crt_spin_lock(&owned_spawn_lock);
  if (error != 0) {
    /* Includes assignment/resume/child-registry failure: never return an untracked live tree. */
    TerminateJobObject(owned_spawn_jobs[slot], 127);
    CloseHandle(owned_spawn_jobs[slot]);
    __crt_windows_channel_discard(&owned_group_sections[slot]);
    if (owned_spawn_leaders[slot] != 0) CloseHandle(owned_spawn_leaders[slot]);
    owned_spawn_leaders[slot] = 0;
    owned_spawn_jobs[slot] = 0;
    owned_spawn_pids[slot] = 0;
  } else {
    owned_spawn_pids[slot] = pid;
  }
  crt_spin_unlock(&owned_spawn_lock);
}

/* A job for the child fork() is about to make, or -1: that child then makes no group. */
static int reserve_fork_group(void) {
  HANDLE created = CreateJobObjectA(0, 0);
  int i;

  if (created == 0) return -1;
  crt_spin_lock(&owned_spawn_lock);
  for (i = CRT_FD_TABLE_SIZE; i < CRT_GROUP_SLOTS; ++i) {
    reclaim_group_slot(i);
    if (owned_spawn_jobs[i] == 0) {
      owned_spawn_jobs[i] = created;
      owned_spawn_pids[i] = 0;
      (void)__crt_windows_group_create(&owned_group_sections[i]);
      crt_spin_unlock(&owned_spawn_lock);
      forking_group_job = created;
      forking_group_section = owned_group_sections[i].section;
      return i;
    }
  }
  crt_spin_unlock(&owned_spawn_lock);
  CloseHandle(created);
  return -1;
}

/* In the parent after fork(): `child` is 0 when none was made. */
static void finish_fork_group(int slot, HANDLE child, DWORD pid) {
  HANDLE leader = 0;

  forking_group_job = 0;
  forking_group_section = 0;
  if (slot < 0) return;
  if (child != 0 && !DuplicateHandle(GetCurrentProcess(), child, GetCurrentProcess(), &leader,
                                     0, 0, DUPLICATE_SAME_ACCESS)) {
    leader = 0;
  }
  crt_spin_lock(&owned_spawn_lock);
  if (leader == 0) {
    release_group_slot(slot);
  } else {
    owned_spawn_leaders[slot] = leader;
    owned_spawn_pids[slot] = pid;
  }
  crt_spin_unlock(&owned_spawn_lock);
}

static void test_hold_forked_child(HANDLE process);

/* Called with the suspended fork() child, after memory was copied into it: gives it the right to
 * join its job, and nothing else. Same image, same address. Written even when empty. */
void __crt_windows_group_fork_hook(void* process) {
  HANDLE given = 0;
  size_t written = 0;

  test_hold_forked_child(process);

  if (forking_group_job != 0 &&
      !DuplicateHandle(GetCurrentProcess(), forking_group_job, (HANDLE)process, &given,
                       0x0001UL /* JOB_OBJECT_ASSIGN_PROCESS */, 0, 0)) {
    given = 0;
  }
  (void)WriteProcessMemory((HANDLE)process, &own_group_job, &given, sizeof(own_group_job), &written);
  given = 0;
  if (forking_group_section != 0 &&
      !DuplicateHandle(GetCurrentProcess(), forking_group_section, (HANDLE)process, &given, 0, 0,
                       2 /* DUPLICATE_SAME_ACCESS */)) {
    given = 0;
  }
  (void)WriteProcessMemory((HANDLE)process, &own_group_section, &given, sizeof(own_group_section), &written);
}

/* setpgid(0, 0) and setsid(): a fork() child enters its own job, and with it every process it
 * starts from now on. Other processes keep only the CRT's group number. */
long __crt_windows_join_own_group(void) {
  HANDLE job = __atomic_exchange_n(&own_group_job, 0, __ATOMIC_ACQ_REL);

  if (job == 0) return 0;
  if (!AssignProcessToJobObject(job, GetCurrentProcess())) {
    __atomic_store_n(&own_group_job, job, __ATOMIC_RELEASE);
    return -EPERM;
  }
  CloseHandle(job);
  {
    HANDLE section = __atomic_exchange_n(&own_group_section, 0, __ATOMIC_ACQ_REL);

    if (section != 0) __crt_windows_group_adopt(section);
  }
  return 0;
}

/* kill(-group, sig) on a group this process holds the job of. SIGTERM is counted on the group's
 * section: each member takes it by itself, so a member whose parent is gone is reached too. A
 * native program has no receiver to take it. Success means the request is there, not that any
 * member took it or the group ended. */
static long kill_owned_group(DWORD group, int sig) {
  long result = -ESRCH;
  int i;

  crt_spin_lock(&owned_spawn_lock);
  for (i = 0; i < CRT_GROUP_SLOTS; ++i) {
    if (owned_spawn_jobs[i] == 0 || owned_spawn_pids[i] != group) continue;
    if (owned_spawn_job_empty(owned_spawn_jobs[i])) {
      reclaim_group_slot(i);
    } else if (sig == 0) {
      result = 0;
    } else if (sig == 9 /* SIGKILL */) {
      result = TerminateJobObject(owned_spawn_jobs[i], CRT_EXIT_SIGNAL_TAG | (unsigned int)sig)
          ? 0 : -map_windows_error(GetLastError());
    } else if (sig == 15 /* SIGTERM */ && owned_group_sections[i].view != 0) {
      __crt_windows_group_post(&owned_group_sections[i]);
      result = 0;
    } else {
      result = -ENOSYS; /* a live group, a signal Windows cannot deliver */
    }
    break;
  }
  crt_spin_unlock(&owned_spawn_lock);
  return result;
}

/* The job a process that starts suspended is created in, so that this process ending, however it
 * ends, cannot leave it suspended for ever: this process keeps the only handle. Silent breakaway
 * leaves the processes the new one starts out of it. execve() keeps the handle, which ends its
 * successor with the waiter, SIGKILL of the old pid included; a spawn releases it once the child
 * runs. 0 when the job cannot be set up. */
#define CRT_CREATION_JOB_KILL_ON_CLOSE 0x2000UL
#define CRT_CREATION_JOB_SILENT_BREAKAWAY 0x1000UL
static BOOL set_creation_job_limits(HANDLE job, DWORD flags) {
  unsigned long long limits[18]; /* JOBOBJECT_EXTENDED_LIMIT_INFORMATION */

  memset(limits, 0, sizeof(limits));
  ((DWORD*)limits)[4] = flags;
  return SetInformationJobObject(job, 9 /* JobObjectExtendedLimitInformation */, limits, (DWORD)sizeof(limits));
}

static HANDLE create_creation_job(void) {
  HANDLE job = CreateJobObjectA(0, 0);

  if (job != 0 && !set_creation_job_limits(job, CRT_CREATION_JOB_KILL_ON_CLOSE | CRT_CREATION_JOB_SILENT_BREAKAWAY)) {
    CloseHandle(job);
    return 0;
  }
  return job;
}

/* The child runs: let it outlive this process. If the limit cannot be lifted, keep the handle. */
static void release_creation_job(HANDLE job) {
  if (job != 0 && set_creation_job_limits(job, CRT_CREATION_JOB_SILENT_BREAKAWAY)) {
    CloseHandle(job);
  }
}

/* The two above for fork_memcopy.c. */
void* __crt_windows_creation_job_create(void) {
  return create_creation_job();
}

void __crt_windows_creation_job_release(void* job) {
  release_creation_job((HANDLE)job);
}

long __crt_sys_geteuid(void);
static HANDLE get_fd_handle(int fd);
static SOCKET get_fd_socket(int fd);
static long crt_seq_send_buffer(int fd, const void* buf, unsigned long len, int flags);
static long crt_seq_recv_buffer(int fd, void* buf, unsigned long len, int flags);
static void crt_seq_forget(int fd);
static int crt_seq_is_seqpacket(int fd);
static void init_fd_table(void);
static long init_winsock(void);
#if !defined(__aarch64__) && !defined(_M_ARM64) && !defined(__x86_64__) && !defined(_M_X64)
static long init_ntdll(void);
#endif
static long close_fd_slot(int fd);

struct ntdll_api {
  ULONG (CRT_WINAPI* RtlCloneUserProcess)(
      ULONG,
      void*,
      void*,
      HANDLE,
      struct crt_rtl_user_process_information*);
};

#if !defined(__aarch64__) && !defined(_M_ARM64) && !defined(__x86_64__) && !defined(_M_X64)
static struct ntdll_api ntdll;
#endif

struct winsock_api {
  int (CRT_WINAPI* WSAStartup)(WORD wVersionRequested, void* lpWSAData);
  int (CRT_WINAPI* WSAGetLastError)(void);
  SOCKET (CRT_WINAPI* socket)(int af, int type, int protocol);
  int (CRT_WINAPI* bind)(SOCKET s, const struct sockaddr* name, int namelen);
  int (CRT_WINAPI* listen)(SOCKET s, int backlog);
  SOCKET (CRT_WINAPI* accept)(SOCKET s, struct sockaddr* addr, int* addrlen);
  int (CRT_WINAPI* connect)(SOCKET s, const struct sockaddr* name, int namelen);
  int (CRT_WINAPI* send)(SOCKET s, const char* buf, int len, int flags);
  int (CRT_WINAPI* recv)(SOCKET s, char* buf, int len, int flags);
  int (CRT_WINAPI* sendto)(
      SOCKET s,
      const char* buf,
      int len,
      int flags,
      const struct sockaddr* to,
      int tolen);
  int (CRT_WINAPI* recvfrom)(
      SOCKET s,
      char* buf,
      int len,
      int flags,
      struct sockaddr* from,
      int* fromlen);
  int (CRT_WINAPI* getsockname)(SOCKET s, struct sockaddr* name, int* namelen);
  int (CRT_WINAPI* getpeername)(SOCKET s, struct sockaddr* name, int* namelen);
  int (CRT_WINAPI* setsockopt)(
      SOCKET s,
      int level,
      int optname,
      const char* optval,
      int optlen);
  int (CRT_WINAPI* getsockopt)(
      SOCKET s,
      int level,
      int optname,
      char* optval,
      int* optlen);
  int (CRT_WINAPI* shutdown)(SOCKET s, int how);
  int (CRT_WINAPI* closesocket)(SOCKET s);
  int (CRT_WINAPI* ioctlsocket)(SOCKET s, long cmd, unsigned long* argp);
  int (CRT_WINAPI* WSADuplicateSocketA)(SOCKET s, DWORD dwProcessId, void* lpProtocolInfo);
  int (CRT_WINAPI* WSAIoctl)(SOCKET s, DWORD code, void* in, DWORD in_size, void* out, DWORD out_size,
                             DWORD* returned, void* overlapped, void* completion);
  SOCKET (CRT_WINAPI* WSASocketA)(
      int af,
      int type,
      int protocol,
      void* lpProtocolInfo,
      unsigned int g,
      DWORD dwFlags);
  /* Real Winsock select(), used only by poll_socket() below to answer a
   * genuine "is this socket writable/failed right now" question -- see
   * that function's own comment for why. Declared with void* fd_set/
   * timeval parameters (rather than the real Winsock types) so this file
   * never needs winsock2.h's own fd_set (array-of-SOCKET, utterly
   * unrelated to this project's own bitmask <sys/select.h> fd_set of the
   * same name) or struct timeval (Winsock's is always {long, long} even
   * in a 64-bit process -- this project's own struct timeval widens
   * tv_sec to time_t for Y2038, a real ABI mismatch) -- callers pass
   * pointers to the small, privately-defined crt_ws_fd_set1/
   * crt_ws_timeval structs below instead, byte-layout-compatible with
   * what real Winsock expects for this narrow use. */
  int (CRT_WINAPI* select)(int nfds, void* readfds, void* writefds, void* exceptfds, const void* timeout);
  int (CRT_WINAPI* GetAddrInfoW)(const uint16_t* node, const uint16_t* service, const void* hints, void* result);
  void (CRT_WINAPI* FreeAddrInfoW)(void* result);
};

static struct winsock_api winsock;

static int map_windows_error(DWORD error) {
  switch (error) {
    case 0:
      return 0;
    case 2:
    case 3:
    case 15:
    case 18:
    /* ERROR_INVALID_NAME (a path contains a character Windows never
     * allows in a real filename, e.g. '*', '?', '"', '<', '>', '|'):
     * such a path can never correspond to a real file, which is the
     * same thing ENOENT means to POSIX callers -- most concretely, `rm
     * -f` on a glob that failed to match anything (so the shell passes
     * the literal pattern through unchanged, e.g. `rm -f '*.core'`) must
     * see ENOENT here to silently succeed the way -f promises, not EIO. */
    case 123:
      return ENOENT;
    case 4:
      return EMFILE;
    case 5:
      return EACCES;
    case 6:
      return EBADF;
    case 7:
    case 8:
    case 9:
    case 14:
    case 1816:
      return ENOMEM;
    case 10:
      return E2BIG;
    case 11:
      return ENOEXEC;
    case 12:
      return EACCES;
    case 13:
    case 24:
    case 87:
      return EINVAL;
    case 16:
      return EACCES;
    case 17:
      return EXDEV;
    case 19:
      return EROFS;
    case 20:
      return ENODEV;
    case 21:
      return ENXIO;
    case 22:
    case 23:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 31:
      return EIO;
    case 32:
      return EBUSY;
    case 33:
      return EACCES;
    case 36:
      return EAGAIN;
    case 38:
      return ENODATA;
    case 80:
    case 183:
      return EEXIST;
    case 109:
    case 232:
    case 233:
      return EPIPE;
    case 145:
      return ENOTEMPTY;
    case 148:
    case 170:
    case 231:
      return EBUSY;
    case 206:
      return ENAMETOOLONG;
    case 267:
      return ENOTDIR;
    case 1314:
      /* ERROR_PRIVILEGE_NOT_HELD: e.g. CreateSymbolicLinkA() without
       * SeCreateSymbolicLinkPrivilege -- an unprivileged, non-elevated
       * process can still hit this even when it passes
       * SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE, if Windows
       * Developer Mode is not enabled on the machine. EPERM is the
       * closest POSIX match (a permission/capability problem, not a
       * missing-file/EACCES-on-the-path problem). */
      return EPERM;
    default:
      return EIO;
  }
}

static int map_wsa_error(int error) {
  switch (error) {
    case 10004:
      return EINTR;
    case 10009:
      return EBADF;
    case 10013:
      return EACCES;
    case 10014:
      return EFAULT;
    case 10022:
      return EINVAL;
    case 10035:
      return EAGAIN;
    case 10036:
      return EINPROGRESS;
    case 10037:
      return EALREADY;
    case 10038:
      return ENOTSOCK;
    case 10039:
      return EDESTADDRREQ;
    case 10040:
      return EMSGSIZE;
    case 10041:
      return EPROTOTYPE;
    case 10042:
      return ENOPROTOOPT;
    case 10043:
      return EPROTONOSUPPORT;
    case 10044:
      return ESOCKTNOSUPPORT;
    case 10047:
      return EAFNOSUPPORT;
    case 10048:
      return EADDRINUSE;
    case 10049:
      return EADDRNOTAVAIL;
    case 10050:
      return ENETDOWN;
    case 10051:
      return ENETUNREACH;
    case 10052:
      return ENETRESET;
    case 10053:
      return ECONNABORTED;
    case 10054:
      return ECONNRESET;
    case 10055:
      return ENOBUFS;
    case 10056:
      return EISCONN;
    case 10057:
      return ENOTCONN;
    case 10058:
      return ESHUTDOWN;
    case 10059:
      return ETOOMANYREFS;
    case 10060:
      return ETIMEDOUT;
    case 10061:
      return ECONNREFUSED;
    case 10064:
      return EHOSTDOWN;
    case 10065:
      return EHOSTUNREACH;
    default:
      return EIO;
  }
}

/* WSAENOTCONN (10057) right after a non-blocking connect() has already
 * been reported complete (select() writable, getsockopt(SO_ERROR) == 0)
 * is a real, reproducible Windows/Winsock quirk, not a genuine "you
 * never connected this socket" caller bug: found for real porting curl
 * once __crt_sys_connect()'s own EINPROGRESS fix let a non-blocking
 * connect complete correctly for the first time on this PAL --
 * send()/sendto() still failed WSAENOTCONN on the very first attempt,
 * confirmed transient (not a permanent failure) with a standalone
 * probe: an immediate retry after a short delay (as little as ~200ms)
 * succeeds outright, with no further connect()/select() calls in
 * between. Winsock's own AFD (Ancillary Function Driver) socket layer
 * appears to update its internal "connected" bookkeeping on a very
 * slightly different schedule than the TCP/IP stack driver posts the
 * FD_CONNECT completion select() and getsockopt(SO_ERROR) both already
 * observe as done -- a narrow, real race, not something this PAL's own
 * connect()/select()/getsockopt() implementations are getting wrong
 * individually (each already correctly forwards to and reports real
 * Winsock state). The general, correct fix: reinterpret WSAENOTCONN as
 * EAGAIN here, but ONLY for a socket this project itself already knows
 * is in non-blocking mode (fd_nonblock[]) -- exactly the scenario where
 * a caller's own non-blocking I/O retry loop (which curl, and any other
 * correct non-blocking consumer, already has for ordinary EAGAIN) will
 * naturally retry and succeed once the race resolves, matching what the
 * standalone probe already confirmed happens. A genuinely blocking
 * socket hitting a real "never connected" WSAENOTCONN is unaffected --
 * that's a real caller bug, not this race, and keeps its ordinary
 * ENOTCONN mapping. */
static int map_wsa_send_recv_error(int fd, int error) {
  if (error == 10057 && fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_nonblock[fd]) {
    return EAGAIN;
  }
  return map_wsa_error(error);
}

static long fail_last_error(void) {
  return -map_windows_error(GetLastError());
}

/* Windows delete-pending/handle-timing retry, shared by __crt_sys_open()
 * (CREATE_ALWAYS/CREATE_NEW/OPEN_ALWAYS dispositions only -- see its own
 * call site below), __crt_sys_unlink(), and __crt_sys_symlink() further
 * down. DeleteFileA() only *marks* a file for deletion when another
 * handle is still open on it (most commonly Windows Defender's real-time
 * scanner, briefly opening a file this project's own build just
 * wrote/closed, right before this project deletes or overwrites it
 * again) -- the directory entry isn't actually removed until every open
 * handle closes. A `rm -f old && ln -s new old` pair issued back-to-back
 * (libtool's own SONAME-symlink install pattern) or a plain `cp`/
 * `install -m ... src dst` overwrite (autoconf's own generated
 * `install-sh`, e.g. curl's real `make install` copying `libcurl.pc`
 * into place -- confirmed for real: a genuinely fresh `port-rebuild-curl`
 * hit `Error 5` on exactly this step, "install-pkgconfigDATA", the same
 * failure class TODO.md's "New data point" note already suspected) can
 * then observe the old entry as still present for a short window:
 * unlink()'s own DeleteFileA reports success (accepted, not yet
 * completed), and the immediately-following create -- whether
 * CreateSymbolicLinkA or a plain CreateFileA(..., CREATE_ALWAYS, ...)
 * from open() -- either still sees the old file "there"
 * (ERROR_ALREADY_EXISTS, surfacing as `ln`'s "File exists") or gets
 * refused a new create at that exact path (ERROR_ACCESS_DENIED, a
 * pending-delete file's own create restriction). See
 * libc/tests/windows_symlink_delete_race_test.c's own comment for the
 * regression this guards. Bounded, short retry loop -- the same practical
 * idiom Git for Windows/Node.js use for the identical Windows quirk, not a
 * fix for a real, persistent sharing violation, which still correctly
 * fails once the retry budget runs out. */
#define WINDOWS_DELETE_RACE_RETRY_ATTEMPTS 40
#define WINDOWS_DELETE_RACE_RETRY_SLEEP_MS 10
/* Raw Win32 error codes, named locally -- this file deliberately never
 * includes <windows.h> (see its own top-of-file convention: every other
 * error check here, e.g. map_windows_error()'s own switch just above,
 * compares against bare numbers instead), so these three get their usual
 * winerror.h names spelled out here rather than left as unexplained
 * magic numbers at each call site. */
#define CRT_WIN_ERROR_ACCESS_DENIED 5
#define CRT_WIN_ERROR_SHARING_VIOLATION 32
#define CRT_WIN_ERROR_ALREADY_EXISTS 183

static int windows_is_delete_race_error(DWORD error) {
  return error == CRT_WIN_ERROR_ACCESS_DENIED ||
         error == CRT_WIN_ERROR_SHARING_VIOLATION ||
         error == CRT_WIN_ERROR_ALREADY_EXISTS;
}

static int ascii_tolower(int c) {
  return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

static int ascii_strcasecmp(const char* a, const char* b) {
  size_t i;

  for (i = 0; a[i] != 0 && b[i] != 0; ++i) {
    int ac = ascii_tolower((unsigned char)a[i]);
    int bc = ascii_tolower((unsigned char)b[i]);

    if (ac != bc) {
      return ac - bc;
    }
  }
  return ascii_tolower((unsigned char)a[i]) - ascii_tolower((unsigned char)b[i]);
}

static int windows_path_prefix_equal(const char* a, const char* b) {
  size_t i;

  if (a == 0 || b == 0) {
    return 0;
  }
  for (i = 0; b[i] != 0; ++i) {
    int ac = a[i];
    int bc = b[i];

    if (ac == '/') {
      ac = '\\';
    }
    if (bc == '/') {
      bc = '\\';
    }
    if (ascii_tolower(ac) != ascii_tolower(bc)) {
      return 0;
    }
  }
  return a[i] == 0 || a[i] == '/' || a[i] == '\\';
}

static int windows_native_absolute_path(const char* path) {
  if (path == 0 || path[0] == 0) {
    return 0;
  }
  if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
      path[1] == ':') {
    return 1;
  }
  return (path[0] == '\\' && path[1] == '\\');
}

static const char* windows_rootfs(void) {
  const char* root = getenv("CRT_ROOTFS");

  return root != 0 && root[0] != 0 ? root : 0;
}

/*
 * Recognizes a POSIX-style Windows drive path ("/c/Users/...", the
 * MSYS2/Cygwin/WSL convention) and, only when the single letter names a
 * drive that genuinely exists on this host (checked live via
 * GetLogicalDrives(), never assumed), returns 1 with the uppercased
 * drive letter and a pointer to the remainder of the path (the part
 * after "/x"). Added 2026-09-10 so GNU autoconf/libtool-generated shell
 * code -- which only recognizes a leading "/" as an absolute path (see
 * func_normal_abspath in any vendored ltmain.sh) -- has a real, working
 * way to spell an absolute Windows path. Before this, this PAL's own
 * "/x/..." never meant anything but a CRT_ROOTFS-relative path (e.g.
 * "/system/bin"), which is why this function must run *before* that
 * fallback below and, symmetrically, why it is gated on a real,
 * existing drive letter: any CRT_ROOTFS whose own layout happened to
 * have a real single-letter top-level entry (none do today -- see
 * ROOTFS_DIRS in create_rootfs.py) could only collide with this if that
 * same single letter also names a currently-mounted Windows drive, and
 * even then only for a path that continues past the single letter
 * exactly the way a drive path would. This function does not change how
 * any existing path is interpreted: it only gives meaning to inputs
 * ("/c/...", "/d/...", etc.) nothing in this codebase has ever produced
 * before -- see the port-build side of this fix in crt-port-build.py,
 * the only place that emits this form today, for autoconf/libtool
 * `configure --prefix=...`/`--bindir=...` arguments specifically.
 */
static int windows_posix_drive_letter(
    const char* path, char* out_letter, const char** out_rest) {
  char letter;
  char upper;
  DWORD drives;

  if (path == 0 || path[0] != '/') {
    return 0;
  }
  letter = path[1];
  if (!((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'))) {
    return 0;
  }
  if (path[2] != 0 && path[2] != '/') {
    return 0;
  }
  upper = (letter >= 'a' && letter <= 'z') ? (char)(letter - 'a' + 'A') : letter;
  drives = GetLogicalDrives();
  if (drives == 0 || (drives & (1UL << (upper - 'A'))) == 0) {
    return 0;
  }
  *out_letter = upper;
  *out_rest = path[2] == '/' ? path + 3 : path + 2;
  return 1;
}

static const char* translate_path_for_host(const char* path, char buffer[4096]) {
  const char* root;
  size_t root_len;
  size_t out;
  size_t in;
  char drive_letter;
  const char* drive_rest;

  if (path == 0) {
    return 0;
  }
  if (strcmp(path, "/dev/null") == 0) {
    return "NUL";
  }
  if (strcmp(path, "/dev/tty") == 0 || strcmp(path, "/dev/console") == 0) {
    return "CON";
  }
  if (strcmp(path, "/proc/self/exe") == 0) {
    DWORD result = GetModuleFileNameA(0, buffer, 4096);

    return result != 0 && result < 4096 ? buffer : path;
  }
  if (windows_native_absolute_path(path) || path[0] != '/') {
    return path;
  }
  if (windows_posix_drive_letter(path, &drive_letter, &drive_rest)) {
    size_t rest_len = strlen(drive_rest);

    if (rest_len + 4 >= 4096) {
      return path;
    }
    buffer[0] = drive_letter;
    buffer[1] = ':';
    buffer[2] = '\\';
    out = 3;
    for (in = 0; drive_rest[in] != 0; ++in) {
      buffer[out++] = drive_rest[in] == '/' ? '\\' : drive_rest[in];
    }
    buffer[out] = 0;
    return buffer;
  }
  root = windows_rootfs();
  if (root == 0) {
    return path;
  }
  root_len = strlen(root);
  if (root_len == 0 || root_len + strlen(path) + 1 >= 4096) {
    return path;
  }
  memcpy(buffer, root, root_len);
  out = root_len;
  while (out > 0 && (buffer[out - 1] == '/' || buffer[out - 1] == '\\')) {
    --out;
  }
  in = 0;
  while (path[in] == '/') {
    ++in;
  }
  buffer[out++] = '\\';
  while (path[in] != 0 && out + 1 < 4096) {
    buffer[out++] = path[in] == '/' ? '\\' : path[in];
    ++in;
  }
  buffer[out] = 0;
  return buffer;
}

static int path_is_dev_null(const char* path) {
  return path != 0 && strcmp(path, "/dev/null") == 0;
}

static int path_is_dev_tty(const char* path) {
  return path != 0 && (strcmp(path, "/dev/tty") == 0 || strcmp(path, "/dev/console") == 0);
}

/* /dev/urandom (and /dev/random, treated identically -- like modern
 * Linux post-getrandom(), there's no real distinction to make here:
 * RtlGenRandom is a real CSPRNG, never blocks waiting on an entropy
 * pool the way legacy /dev/random once did). This project's Windows
 * PAL had no virtual device backing either path at all, and no real
 * Windows CreateFileA() name maps to one either (unlike /dev/null,
 * which Windows' own real "NUL" device already covers directly) --
 * found for real porting curl: mbedTLS's own portable entropy source
 * (library/entropy_poll.c, reached because this whole port's Windows
 * recipes route mbedTLS/curl onto their generic Unix code path via
 * -D__unix__, not native _WIN32) only defines a real getrandom()
 * wrapper for actual __linux__/__FreeBSD__/__NetBSD__/__DragonFly__ --
 * a generic __unix__ macro (what this project's own recipes define)
 * matches none of those, so it falls straight through to
 * fopen("/dev/urandom", "rb"), which failed outright with no such
 * device present. That entropy-source failure propagated up through
 * mbedtls_entropy_func()/psa_crypto_init(), silently short-circuiting
 * curl's own vtls/mbedtls.c mbedtls_init() before it ever reached its
 * mbedtls_ctr_drbg_seed() call -- leaving the global CTR_DRBG context
 * zero-initialized (no real entropy callback registered), which
 * crashed with a real NULL-function-pointer call
 * (STATUS_ACCESS_VIOLATION at address 0) the first time curl's own
 * TLS handshake needed a random ClientHello nonce
 * (mbedtls_ssl_write_client_hello -> mbedtls_ctr_drbg_random ->
 * mbedtls_ctr_drbg_reseed_internal). Root-caused with a real lldb
 * backtrace on the user's own Windows machine, not guessed -- the
 * crash frame chain pointed straight at the DRBG reseed path with no
 * other clues, and reading entropy_poll.c's own #if ladder explained
 * exactly why the fallback path was unreachable. */
static int path_is_dev_urandom(const char* path) {
  return path != 0 && (strcmp(path, "/dev/urandom") == 0 || strcmp(path, "/dev/random") == 0);
}

/* /dev/zero: real Linux and macOS both already have a genuine host device
 * at this exact path (rootfs_path_for_host()'s host_path_exists() check in
 * libc/src/fd.c finds it and passes the path straight through unchanged --
 * no PAL code needed on those two hosts), but Windows has neither a real
 * "/dev/zero" nor any built-in device name that behaves like it (compare
 * "NUL", which real Windows does provide and this file's
 * translate_path_for_host() already maps /dev/null onto). Same synthetic,
 * no-real-HANDLE approach as /dev/urandom above. */
static int path_is_dev_zero(const char* path) {
  return path != 0 && strcmp(path, "/dev/zero") == 0;
}

static int windows_has_executable_extension(const char* path) {
  const char* dot = 0;
  const char* cursor;

  if (path == 0) {
    return 0;
  }
  for (cursor = path; *cursor != 0; ++cursor) {
    if (*cursor == '/' || *cursor == '\\') {
      dot = 0;
    } else if (*cursor == '.') {
      dot = cursor;
    }
  }
  if (dot == 0) {
    return 0;
  }
  return ascii_strcasecmp(dot, ".exe") == 0 ||
         ascii_strcasecmp(dot, ".com") == 0 ||
         ascii_strcasecmp(dot, ".bat") == 0 ||
         ascii_strcasecmp(dot, ".cmd") == 0;
}

/* Windows has no on-disk "executable" permission bit at all (NTFS ACLs
 * don't map onto S_IXUSR/etc. either), so this project's stat()/access()
 * emulation has always had to infer it from file *content* instead: "MZ"
 * (a real PE binary) has counted since the very first Windows work this
 * project did. A "#!" shebang script -- e.g. autoconf's own boilerplate
 * install-sh -- is just as legitimately executable (this project's own
 * posix_spawn()/execve() emulation now resolves shebangs itself, and every
 * real Unix stat() reports S_IXUSR for a script with its execute bit set
 * regardless of content), so it must count here too: without this, mksh's
 * own access(path, X_OK) precheck (search_access() in shell/mksh/src/
 * exec.c) rejects the file as "can't execute: Permission denied" before
 * ever attempting to run it -- the shebang-resolution logic in
 * __crt_sys_posix_spawn() never even gets a chance to run. */
static int windows_handle_looks_executable(HANDLE handle) {
  unsigned char magic[2];
  DWORD bytes_read = 0;
  long long saved = 0;
  int executable = 0;

  if (handle == INVALID_HANDLE_VALUE) {
    return 0;
  }
  /* Only a real regular file (GetFileType() == FILE_TYPE_DISK) can
   * meaningfully carry an MZ/shebang signature -- a pipe or character
   * device never can. Checking this up front, before ever touching
   * SetFilePointerEx()/ReadFile(), matters for more than correctness:
   * hit a real hang building libffi with parallel make (`make -j N`),
   * root-caused with a live lldb attach (thread stuck in
   * ntdll!NtReadFile, called from this function via stat_from_handle()
   * <- __crt_sys_fstat() <- fstat() <- fcntl() <- GNU Make's own
   * jobserver_parse_auth(), which fstat()s the inherited jobserver pipe
   * fds as an auth/sanity check before ever reading a real token from
   * them). ReadFile() on a pipe with no data queued blocks
   * indefinitely (this is a plain synchronous handle, not opened with
   * FILE_FLAG_OVERLAPPED) -- unlike a disk file, where reading 2 bytes
   * either succeeds or hits EOF immediately, a pipe's writer may not
   * have produced anything yet, and here never will (nothing is meant
   * to write to a jobserver auth pipe at all). Same fix shape as the
   * pipe-lseek bug fixed earlier in this project's history
   * (GetFileType() == FILE_TYPE_PIPE checked before doing a
   * content-dependent operation) -- this function just didn't have the
   * equivalent guard yet, since nothing had called fstat()/stat() on a
   * pipe handle by way of a real regular-file executable-bit query
   * until GNU Make's jobserver auth path did. */
  if (GetFileType(handle) != FILE_TYPE_DISK) {
    return 0;
  }
  if (!SetFilePointerEx(handle, 0, &saved, FILE_CURRENT)) {
    return 0;
  }
  if (SetFilePointerEx(handle, 0, 0, FILE_BEGIN) &&
      ReadFile(handle, magic, (DWORD)sizeof(magic), &bytes_read, 0) &&
      bytes_read == sizeof(magic) &&
      ((magic[0] == 'M' && magic[1] == 'Z') ||
       (magic[0] == '#' && magic[1] == '!'))) {
    executable = 1;
  }
  (void)SetFilePointerEx(handle, saved, 0, FILE_BEGIN);
  return executable;
}

static int windows_path_is_executable_file(const char* host_path, DWORD attrs) {
  HANDLE handle;
  int executable;

  if (host_path == 0 || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    return 0;
  }
  if (windows_has_executable_extension(host_path)) {
    return 1;
  }
  handle = CreateFileA(host_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                       FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (handle == INVALID_HANDLE_VALUE) {
    return 0;
  }
  executable = windows_handle_looks_executable(handle);
  CloseHandle(handle);
  return executable;
}

/* Reads a resolved host file's first line and, if it starts with "#!",
 * parses the interpreter path and (Linux-style: at most one, unsplit)
 * optional argument out of it -- mirroring what the Linux kernel's own
 * execve() does for scripts. Windows CreateProcessA has no equivalent
 * mechanism at all (it only ever launches real PE binaries), so nothing
 * upstream of this project's posix_spawn()/execve() emulation has ever
 * been able to run a "#!/bin/sh"-style script directly; every script this
 * project has run so far has always been invoked with its interpreter
 * spelled out explicitly (e.g. "mksh script.sh"). autoconf's own
 * boilerplate install-sh breaks that pattern -- libtool's --mode=install
 * execs it directly -- so __crt_sys_posix_spawn() now checks for this
 * itself, the same way a real kernel would.
 * Returns 1 with *has_arg/interpreter/arg filled in if a shebang line was
 * found, 0 otherwise (including on any read/open failure -- callers should
 * treat that identically to "not a script" and fall through to their
 * normal exec path). */
static int windows_read_shebang(
    const char* host_path,
    char* interpreter,
    size_t interpreter_size,
    char* arg,
    size_t arg_size,
    int* has_arg) {
  HANDLE handle;
  char buffer[1024];
  DWORD bytes_read = 0;
  size_t line_end;
  size_t i;
  size_t j;

  *has_arg = 0;
  if (interpreter_size > 0) {
    interpreter[0] = 0;
  }
  if (arg_size > 0) {
    arg[0] = 0;
  }
  handle = CreateFileA(host_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                       FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (handle == INVALID_HANDLE_VALUE) {
    return 0;
  }
  if (!ReadFile(handle, buffer, (DWORD)(sizeof(buffer) - 1), &bytes_read, 0)) {
    CloseHandle(handle);
    return 0;
  }
  CloseHandle(handle);
  if (bytes_read < 2 || buffer[0] != '#' || buffer[1] != '!') {
    return 0;
  }
  line_end = 2;
  while (line_end < bytes_read && buffer[line_end] != '\n' && buffer[line_end] != '\r') {
    ++line_end;
  }
  i = 2;
  while (i < line_end && (buffer[i] == ' ' || buffer[i] == '\t')) {
    ++i;
  }
  j = 0;
  while (i < line_end && buffer[i] != ' ' && buffer[i] != '\t') {
    if (j + 1 < interpreter_size) {
      interpreter[j++] = buffer[i];
    }
    ++i;
  }
  if (interpreter_size > 0) {
    interpreter[j < interpreter_size ? j : interpreter_size - 1] = 0;
  }
  if (j == 0) {
    return 0;
  }
  while (i < line_end && (buffer[i] == ' ' || buffer[i] == '\t')) {
    ++i;
  }
  if (i < line_end) {
    size_t end = line_end;
    size_t k = 0;

    while (end > i && (buffer[end - 1] == ' ' || buffer[end - 1] == '\t')) {
      --end;
    }
    while (i < end) {
      if (k + 1 < arg_size) {
        arg[k++] = buffer[i];
      }
      ++i;
    }
    if (arg_size > 0) {
      arg[k < arg_size ? k : arg_size - 1] = 0;
    }
    if (k > 0) {
      *has_arg = 1;
    }
  }
  return 1;
}

static int append_command_arg(char* buffer, size_t size, size_t* pos, const char* arg) {
  int needs_quotes = 0;
  size_t i;

  if (*pos != 0) {
    if (*pos + 1 >= size) {
      return -E2BIG;
    }
    buffer[(*pos)++] = ' ';
  }
  if (arg == 0) {
    arg = "";
  }
  for (i = 0; arg[i] != 0; ++i) {
    if (arg[i] == ' ' || arg[i] == '\t' || arg[i] == '"') {
      needs_quotes = 1;
      break;
    }
  }
  if (needs_quotes) {
    if (*pos + 1 >= size) {
      return -E2BIG;
    }
    buffer[(*pos)++] = '"';
  }
  for (i = 0; arg[i] != 0; ++i) {
    if (arg[i] == '"') {
      if (*pos + 2 >= size) {
        return -E2BIG;
      }
      buffer[(*pos)++] = '\\';
      buffer[(*pos)++] = '"';
    } else {
      if (*pos + 1 >= size) {
        return -E2BIG;
      }
      buffer[(*pos)++] = arg[i];
    }
  }
  if (needs_quotes) {
    if (*pos + 1 >= size) {
      return -E2BIG;
    }
    buffer[(*pos)++] = '"';
  }
  buffer[*pos] = 0;
  return 0;
}

/* MSYS/Cygwin-style program lookup: a name with no extension that does not exist, but whose
 * ".exe" does, resolves to the ".exe". ICU's data Makefile runs `../bin/icupkg`, a tool its own
 * build produced as icupkg.exe, and every Unix-shaped build assumes that works. Returns the
 * ".exe" spelling in `buffer`, or 0 when the name exists as given, already has an extension,
 * or no such program exists. */
static const char* windows_exe_suffix_fallback(const char* host_path, char* buffer, size_t size) {
  const char* slash;
  const char* backslash;
  const char* base = host_path;
  size_t length;

  if (host_path == 0 || GetFileAttributesA(host_path) != INVALID_FILE_ATTRIBUTES) {
    return 0;
  }
  slash = strrchr(host_path, '/');
  backslash = strrchr(host_path, '\\');
  if (slash != 0 && slash + 1 > base) {
    base = slash + 1;
  }
  if (backslash != 0 && backslash + 1 > base) {
    base = backslash + 1;
  }
  length = strlen(host_path);
  if (*base == 0 || strchr(base, '.') != 0 || length + 5 > size) {
    return 0;
  }
  memcpy(buffer, host_path, length);
  memcpy(buffer + length, ".exe", 5);
  return GetFileAttributesA(buffer) != INVALID_FILE_ATTRIBUTES ? buffer : 0;
}

static long resolve_process_application_path(
    const char* path,
    int search_path,
    char* buffer,
    size_t size) {
  char translated_path[4096];
  char searched_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);

  if (path == 0 || buffer == 0 || size == 0) {
    return -EINVAL;
  }
  if ((search_path || windows_rootfs() != 0) &&
      strchr(host_path, '/') == 0 &&
      strchr(host_path, '\\') == 0 &&
      !(host_path[0] != 0 && host_path[1] == ':')) {
    const char* env_path = getenv("PATH");
    if (env_path != 0) {
      const char* entry = env_path;

      while (*entry != 0) {
        char candidate[4096];
        char candidate_host_buffer[4096];
        const char* next = entry;
        const char* candidate_host;
        size_t entry_len;

        entry_len = crt_windows_path_entry_length(entry);
        next = entry + entry_len;
        if (entry_len == 0) {
          candidate[0] = '.';
          candidate[1] = '/';
          entry_len = 1;
        } else if (entry_len + 1 < sizeof(candidate)) {
          memcpy(candidate, entry, entry_len);
          candidate[entry_len] = '/';
        }
        if (entry_len + 1 + strlen(path) < sizeof(candidate)) {
          memcpy(candidate + entry_len + 1, path, strlen(path) + 1);
          char with_exe[4096];
          const char* fallback;

          candidate_host = translate_path_for_host(candidate, candidate_host_buffer);
          fallback = windows_exe_suffix_fallback(candidate_host, with_exe, sizeof(with_exe));
          if (fallback != 0) {
            candidate_host = fallback; /* "name" in this directory is name.exe */
          }
          if (windows_path_is_executable_file(candidate_host, GetFileAttributesA(candidate_host))) {
            if (strlen(candidate_host) >= size) {
              return -ENAMETOOLONG;
            }
            strcpy(buffer, candidate_host);
            return 0;
          }
        }
        entry = *next == 0 ? next : next + 1;
      }
    }
    DWORD found = SearchPathA(0, host_path, ".exe", (DWORD)sizeof(searched_path), searched_path, 0);

    if (found != 0 && found < sizeof(searched_path)) {
      host_path = searched_path;
    }
  }
  {
    char with_exe[4096];
    const char* fallback = windows_exe_suffix_fallback(host_path, with_exe, sizeof(with_exe));

    if (fallback != 0) {
      if (strlen(fallback) >= size) {
        return -ENAMETOOLONG;
      }
      strcpy(buffer, fallback);
      return 0;
    }
  }
  if (strlen(host_path) >= size) {
    return -ENAMETOOLONG;
  }
  strcpy(buffer, host_path);
  return 0;
}

static long build_process_command_line(
    const char* path,
    char* const argv[],
    char* buffer,
    size_t size) {
  size_t pos = 0;
  int result;
  size_t i;

  if (path == 0 || buffer == 0 || size == 0) {
    return -EINVAL;
  }
  if (argv == 0 || argv[0] == 0) {
    result = append_command_arg(buffer, size, &pos, path);
    return result == 0 ? 0 : result;
  }
  for (i = 0; argv[i] != 0; ++i) {
    result = append_command_arg(buffer, size, &pos, argv[i]);
    if (result != 0) {
      return result;
    }
  }
  return 0;
}

struct crt_env_extra {
  const char* name;
  const char* value;
};

static int env_entry_matches_name(const char* entry, const char* name) {
  size_t name_len = strlen(name);

  return strncmp(entry, name, name_len) == 0 && entry[name_len] == '=';
}

static int env_entry_is_bootstrap_extra(
    const char* entry,
    const struct crt_env_extra* extras,
    size_t extra_count) {
  size_t i;

  for (i = 0; i < extra_count; ++i) {
    if (extras[i].name != 0 && env_entry_matches_name(entry, extras[i].name)) {
      return 1;
    }
  }
  return env_entry_matches_name(entry, CRT_FD_SNAPSHOT_ENV) ||
         env_entry_matches_name(entry, CRT_CHILD_BOOTSTRAP_ENV) ||
         env_entry_matches_name(entry, CRT_BOOTSTRAP_CWD_ENV) ||
         env_entry_matches_name(entry, CRT_BOOTSTRAP_ROOTFS_ENV) ||
         env_entry_matches_name(entry, CRT_BOOTSTRAP_SIGMASK_ENV) ||
         env_entry_matches_name(entry, CRT_BOOTSTRAP_SIGDEFAULT_ENV) ||
         env_entry_matches_name(entry, CRT_BOOTSTRAP_SIGIGNORE_ENV);
}

static size_t environment_block_total(
    char* const envp[],
    const struct crt_env_extra* extras,
    size_t extra_count,
    char** host_block_out) {
  size_t total = 1;
  size_t i;
  char* host_block = 0;

  *host_block_out = 0;
  if (envp != 0) {
    for (i = 0; envp[i] != 0; ++i) {
      if (env_entry_is_bootstrap_extra(envp[i], extras, extra_count)) {
        continue;
      }
      total += strlen(envp[i]) + 1;
    }
  } else {
    char* entry;

    host_block = GetEnvironmentStringsA();
    if (host_block == 0) {
      return 0;
    }
    *host_block_out = host_block;
    for (entry = host_block; *entry != 0; entry += strlen(entry) + 1) {
      if (env_entry_is_bootstrap_extra(entry, extras, extra_count)) {
        continue;
      }
      total += strlen(entry) + 1;
    }
  }
  for (i = 0; i < extra_count; ++i) {
    if (extras[i].name != 0 && extras[i].value != 0) {
      total += strlen(extras[i].name) + 1 + strlen(extras[i].value) + 1;
    }
  }
  return total;
}

static char* build_windows_environment_block(
    char* const envp[],
    const struct crt_env_extra* extras,
    size_t extra_count) {
  char* host_block = 0;
  size_t total = environment_block_total(envp, extras, extra_count, &host_block);
  char* block;
  size_t offset = 0;
  size_t i;

  if (total == 0) {
    return 0;
  }
  block = (char*)malloc(total + 1);
  if (block == 0) {
    if (host_block != 0) {
      FreeEnvironmentStringsA(host_block);
    }
    return 0;
  }
  if (envp != 0) {
    for (i = 0; envp[i] != 0; ++i) {
      size_t len;

      if (env_entry_is_bootstrap_extra(envp[i], extras, extra_count)) {
        continue;
      }
      len = strlen(envp[i]);
      memcpy(block + offset, envp[i], len);
      offset += len;
      block[offset++] = 0;
    }
  } else {
    char* entry;

    for (entry = host_block; *entry != 0; entry += strlen(entry) + 1) {
      size_t len;

      if (env_entry_is_bootstrap_extra(entry, extras, extra_count)) {
        continue;
      }
      len = strlen(entry);
      memcpy(block + offset, entry, len);
      offset += len;
      block[offset++] = 0;
    }
  }
  for (i = 0; i < extra_count; ++i) {
    size_t name_len;
    size_t value_len;

    if (extras[i].name == 0 || extras[i].value == 0) {
      continue;
    }
    name_len = strlen(extras[i].name);
    value_len = strlen(extras[i].value);
    memcpy(block + offset, extras[i].name, name_len);
    offset += name_len;
    block[offset++] = '=';
    memcpy(block + offset, extras[i].value, value_len);
    offset += value_len;
    block[offset++] = 0;
  }
  if (host_block != 0) {
    FreeEnvironmentStringsA(host_block);
  }
  block[offset++] = 0;
  block[offset] = 0;
  return block;
}

static void format_hex_u64(unsigned long long value, char buffer[17]) {
  static const char hex[] = "0123456789abcdef";
  int i;

  for (i = 15; i >= 0; --i) {
    buffer[i] = hex[value & 0xfU];
    value >>= 4;
  }
  buffer[16] = 0;
}

/* TEMPORARY diagnostic for the 2026-09-10 04-gfx-media isolated-stage
 * "can't fork - try again" investigation -- off unless CRT_DEBUG_SPAWN is
 * set, so it costs nothing in the normal case. Remove once the real root
 * cause of the spawn failure during FreeType's `make install` is found and
 * fixed; this is not meant to become permanent instrumentation. */
static void crt_debug_spawn_trace(const char* label, unsigned long long value) {
  /* Single buffer + single write(): earlier separate write() calls per
   * field were not atomic against other processes sharing this same
   * (inherited, redirected) stderr -- concurrent writers (a fork()ed
   * child racing its own parent, or sibling spawns) interleaved mid-line
   * and corrupted/lost trace lines. Also stamps the PID so lines from
   * different processes sharing one log can be told apart. */
  char line[160];
  char hex[17];
  DWORD pid = GetCurrentProcessId();
  size_t len;
  size_t label_len;

  if (getenv("CRT_DEBUG_SPAWN") == 0) {
    return;
  }
  format_hex_u64(value, hex);
  label_len = strlen(label);
  if (label_len > 96) {
    label_len = 96;
  }
  len = 0;
  line[len++] = 'p'; line[len++] = 'i'; line[len++] = 'd'; line[len++] = '=';
  {
    char pidbuf[11];
    int i = 10;
    DWORD v = pid;

    pidbuf[10] = 0;
    if (v == 0) {
      pidbuf[--i] = '0';
    }
    while (v > 0 && i > 0) {
      pidbuf[--i] = (char)('0' + (v % 10));
      v /= 10;
    }
    memcpy(line + len, pidbuf + i, (size_t)(10 - i));
    len += (size_t)(10 - i);
  }
  memcpy(line + len, " crt-debug: ", 12);
  len += 12;
  memcpy(line + len, label, label_len);
  len += label_len;
  memcpy(line + len, "=0x", 3);
  len += 3;
  memcpy(line + len, hex, 16);
  len += 16;
  line[len++] = '\n';
  write(2, line, len);
}

/* TEMPORARY, see crt_debug_spawn_trace() above. */
static void crt_debug_handle_count(const char* label) {
  DWORD count = 0;

  if (getenv("CRT_DEBUG_SPAWN") == 0) {
    return;
  }
  if (!GetProcessHandleCount(GetCurrentProcess(), &count)) {
    count = 0xffffffffU;
  }
  crt_debug_spawn_trace(label, (unsigned long long)count);
}

static int parse_hex_u64(const char* text, unsigned long long* value) {
  unsigned long long result = 0;
  int digits = 0;

  if (text == 0 || value == 0) {
    return -EINVAL;
  }
  while (*text != 0) {
    unsigned int digit;

    if (*text >= '0' && *text <= '9') {
      digit = (unsigned int)(*text - '0');
    } else if (*text >= 'a' && *text <= 'f') {
      digit = (unsigned int)(*text - 'a' + 10);
    } else if (*text >= 'A' && *text <= 'F') {
      digit = (unsigned int)(*text - 'A' + 10);
    } else {
      return -EINVAL;
    }
    result = (result << 4) | digit;
    ++digits;
    ++text;
  }
  if (digits == 0 || digits > 16) {
    return -EINVAL;
  }
  *value = result;
  return 0;
}

static void add_env_extra(
    struct crt_env_extra* extras,
    size_t* count,
    const char* name,
    const char* value) {
  if (name != 0 && value != 0 && value[0] != 0) {
    extras[*count].name = name;
    extras[*count].value = value;
    ++*count;
  }
}

static int snapshot_kind_from_fd_kind(int kind) {
  if (kind == CRT_FD_KIND_FILE) {
    return CRT_FD_SNAPSHOT_KIND_FILE;
  }
  if (kind == CRT_FD_KIND_SOCKET) {
    return CRT_FD_SNAPSHOT_KIND_SOCKET;
  }
  return CRT_FD_SNAPSHOT_KIND_NONE;
}

static int fd_kind_from_snapshot_kind(int kind) {
  if (kind == CRT_FD_SNAPSHOT_KIND_FILE) {
    return CRT_FD_KIND_FILE;
  }
  if (kind == CRT_FD_SNAPSHOT_KIND_SOCKET) {
    return CRT_FD_KIND_SOCKET;
  }
  return CRT_FD_KIND_NONE;
}

int __crt_fd_snapshot_export(struct crt_fd_snapshot* snapshot) {
  unsigned int count = 0;
  int fd;

  if (snapshot == 0) {
    return EINVAL;
  }
  init_fd_table();
  memset(snapshot, 0, sizeof(*snapshot));
  snapshot->magic = CRT_FD_SNAPSHOT_MAGIC;
  snapshot->version = CRT_FD_SNAPSHOT_VERSION;
  snapshot->capacity = CRT_FD_SNAPSHOT_MAX;
  crt_spin_lock(&fd_slots_lock);
  for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
    HANDLE duplicate = 0;

    /* Deliberately NOT skipping FD_CLOEXEC fds here (an earlier version of
     * this loop did): CLOEXEC only means "don't survive an exec while
     * still sitting in this fd slot" -- it says nothing about being
     * dup2()'d to a *different* fd slot first, which is exactly what
     * posix_spawn_file_actions_adddup2() legitimately does before the
     * exec ever happens (the resulting fd never inherits the source's
     * CLOEXEC flag either way). Skipping export entirely made a CLOEXEC
     * fd invisible as a dup2() *source* too, not just as something that
     * would leak into the child by default -- broke every
     * dup2(cloexec_fd, target) file action outright with EBADF. Found via
     * GNU Make's own `-jN` (N>1) design: every job after the first gets
     * stdin redirected to a deliberately CLOEXEC'd, already-EOF "bad
     * stdin" pipe fd via exactly this pattern (see GNU Make's job.c,
     * child_execute_job()) -- every job past the first failed to spawn
     * at all as a result (posix_spawn() returning EBADF outright, printed
     * by GNU Make as "<program>: Bad file descriptor", then "Error 127").
     * Whether a fd actually ends up visible in the child by default is
     * now decided by the CRT_FD_SNAPSHOT_FLAG_INHERITABLE bit below
     * (still CLOEXEC-based), consulted in
     * fd_snapshot_prepare_child_duplicates() -- not by whether the fd
     * made it into the snapshot in the first place. */
    if ((fd_kind[fd] != CRT_FD_KIND_FILE && fd_kind[fd] != CRT_FD_KIND_SOCKET) ||
        fd_table[fd] == 0 ||
        fd_table[fd] == INVALID_HANDLE_VALUE) {
      continue;
    }
    if (count == CRT_FD_SNAPSHOT_MAX) {
      crt_spin_unlock(&fd_slots_lock);
      __crt_fd_snapshot_dispose(snapshot);
      return EMFILE;
    }
    if (!DuplicateHandle(
            GetCurrentProcess(),
            fd_table[fd],
            GetCurrentProcess(),
            &duplicate,
            0,
            0,
            DUPLICATE_SAME_ACCESS)) {
      int error = map_windows_error(GetLastError());

      if (error == EBADF) {
        continue;
      }
      crt_spin_unlock(&fd_slots_lock);
      __crt_fd_snapshot_dispose(snapshot);
      return error;
    }
    snapshot->entries[count].fd = fd;
    snapshot->entries[count].kind = snapshot_kind_from_fd_kind(fd_kind[fd]);
    snapshot->entries[count].flags =
        ((fd_flags[fd] & FD_CLOEXEC) == 0 ? CRT_FD_SNAPSHOT_FLAG_INHERITABLE : 0) |
        ((fd_flags[fd] & O_APPEND) != 0 ? CRT_FD_SNAPSHOT_FLAG_APPEND : 0) |
        (fd_kind[fd] == CRT_FD_KIND_SOCKET && fd_socket_seqpacket[fd] != 0 ? CRT_FD_SNAPSHOT_FLAG_SEQPACKET : 0);
    snapshot->entries[count].handle = (uintptr_t)duplicate;
    ++count;
    snapshot->count = count;
  }
  crt_spin_unlock(&fd_slots_lock);
  return 0;
}

int __crt_fd_snapshot_import(const struct crt_fd_snapshot* snapshot) {
  unsigned int i;

  if (snapshot == 0 ||
      snapshot->magic != CRT_FD_SNAPSHOT_MAGIC ||
      snapshot->version != CRT_FD_SNAPSHOT_VERSION ||
      snapshot->count > snapshot->capacity ||
      snapshot->capacity > CRT_FD_SNAPSHOT_MAX) {
    return EINVAL;
  }
  init_fd_table();
  for (i = 0; i < snapshot->count; ++i) {
    const struct crt_fd_snapshot_entry* entry = &snapshot->entries[i];
    HANDLE duplicate = 0;
    int kind = fd_kind_from_snapshot_kind(entry->kind);

    if (entry->fd < 0 ||
        entry->fd >= CRT_FD_TABLE_SIZE ||
        kind == CRT_FD_KIND_NONE ||
        (((entry->flags & CRT_FD_SNAPSHOT_FLAG_SOCKET_DUPLICATED) == 0 ||
          kind != CRT_FD_KIND_SOCKET) &&
         (entry->handle == 0 || entry->handle == (uintptr_t)INVALID_HANDLE_VALUE))) {
      return EINVAL;
    }
    if (kind == CRT_FD_KIND_SOCKET &&
        (entry->flags & CRT_FD_SNAPSHOT_FLAG_SOCKET_DUPLICATED) != 0) {
      SOCKET socket_handle;

      if (entry->socket_protocol_info_size == 0 ||
          entry->socket_protocol_info_size > CRT_FD_SOCKET_PROTOCOL_INFO_SIZE) {
        return EINVAL;
      }
      if (init_winsock() < 0) {
        return ENOSYS;
      }
      socket_handle = winsock.WSASocketA(
          CRT_FROM_PROTOCOL_INFO,
          CRT_FROM_PROTOCOL_INFO,
          CRT_FROM_PROTOCOL_INFO,
          (void*)entry->socket_protocol_info,
          0,
          0);
      if (socket_handle == INVALID_SOCKET) {
        return map_wsa_error(winsock.WSAGetLastError());
      }
      duplicate = (HANDLE)(uintptr_t)socket_handle;
    } else {
      if (kind == CRT_FD_KIND_SOCKET && init_winsock() < 0) {
        return ENOSYS; /* closing the socket later goes through the Winsock table */
      }
      if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)entry->handle, GetCurrentProcess(),
                           &duplicate, 0, 0, DUPLICATE_SAME_ACCESS)) {
        return map_windows_error(GetLastError());
      }
      if ((entry->flags & CRT_FD_SNAPSHOT_FLAG_REMOTE_PROCESS_HANDLE) != 0) {
        CloseHandle((HANDLE)entry->handle);
      }
    }
    if (fd_kind[entry->fd] != CRT_FD_KIND_NONE &&
        fd_table[entry->fd] != 0 &&
        fd_table[entry->fd] != INVALID_HANDLE_VALUE) {
      close_fd_slot(entry->fd);
    }
    fd_table[entry->fd] = duplicate;
    fd_kind[entry->fd] = kind;
    fd_flags[entry->fd] = (entry->flags & CRT_FD_SNAPSHOT_FLAG_APPEND) != 0 ? O_APPEND : 0;
    fd_socket_seqpacket[entry->fd] =
        kind == CRT_FD_KIND_SOCKET && (entry->flags & CRT_FD_SNAPSHOT_FLAG_SEQPACKET) != 0;
    fd_seq_peer_pid[entry->fd] = 0;
  }
  return 0;
}

void __crt_fd_snapshot_dispose(struct crt_fd_snapshot* snapshot) {
  unsigned int i;

  if (snapshot == 0) {
    return;
  }
  for (i = 0; i < snapshot->count && i < CRT_FD_SNAPSHOT_MAX; ++i) {
    if (snapshot->entries[i].handle != 0 &&
        snapshot->entries[i].handle != (uintptr_t)INVALID_HANDLE_VALUE) {
      if ((snapshot->entries[i].flags & CRT_FD_SNAPSHOT_FLAG_REMOTE_PROCESS_HANDLE) != 0) {
        continue;
      }
      /* export() made every snapshot copy with DuplicateHandle(), including sockets. It is a raw
       * duplicated HANDLE, not a socket descriptor registered by socket()/WSASocket(), and must be
       * released with CloseHandle(). The child-duplication path below follows the same rule. */
      CloseHandle((HANDLE)snapshot->entries[i].handle);
    }
  }
  memset(snapshot, 0, sizeof(*snapshot));
}

static int fd_snapshot_has_socket(const struct crt_fd_snapshot* snapshot) {
  unsigned int i;

  if (snapshot == 0) {
    return 0;
  }
  for (i = 0; i < snapshot->count && i < CRT_FD_SNAPSHOT_MAX; ++i) {
    if (snapshot->entries[i].kind == CRT_FD_SNAPSHOT_KIND_SOCKET) {
      return 1;
    }
  }
  return 0;
}

static int envp_has_name(char* const envp[], const char* name) {
  size_t name_len = strlen(name);
  size_t i;

  if (envp == 0 || name == 0) {
    return 0;
  }
  for (i = 0; envp[i] != 0; ++i) {
    if (strncmp(envp[i], name, name_len) == 0 && envp[i][name_len] == '=') {
      return 1;
    }
  }
  return 0;
}

static const char* spawn_environment_value(char* const envp[], const char* name) {
  size_t i;
  size_t length = strlen(name);

  /* Bionic spawn uses envp verbatim, or environ only when envp is null.
   * Private bootstrap transport must not reintroduce a filtered parent value. */
  if (envp == 0) {
    return getenv(name);
  }
  for (i = 0; envp[i] != 0; ++i) {
    if (strncmp(envp[i], name, length) == 0 && envp[i][length] == '=') {
      return envp[i] + length + 1;
    }
  }
  return 0;
}

static long fd_snapshot_remove(struct crt_fd_snapshot* snapshot, int fd);

static long fd_snapshot_prepare_child_duplicates(
    struct crt_fd_snapshot* snapshot,
    HANDLE child_process,
    DWORD child_pid) {
  unsigned int i;
  long init_result;

  if (fd_snapshot_has_socket(snapshot)) {
    init_result = init_winsock();
    if (init_result < 0) {
      return init_result;
    }
  }
  for (i = 0; i < snapshot->count && i < CRT_FD_SNAPSHOT_MAX; ++i) {
    struct crt_fd_snapshot_entry* entry = &snapshot->entries[i];

    /* A fd that was FD_CLOEXEC in the parent (and never targeted by an
     * explicit dup2()/open() spawn action, which unconditionally sets
     * this flag -- see fd_snapshot_set_handle()) should not actually
     * appear in the child at all, matching real CLOEXEC semantics. It
     * only needed to survive export/prepare_spawn_startup as a *lookup*
     * entry so dup2() could find it as a source; now that lookup phase
     * is over, drop it rather than needlessly duplicating a handle the
     * child was never supposed to see. */
    if ((entry->flags & CRT_FD_SNAPSHOT_FLAG_INHERITABLE) == 0) {
      fd_snapshot_remove(snapshot, entry->fd);
      --i;
      continue;
    }
    if (entry->kind == CRT_FD_SNAPSHOT_KIND_FILE) {
      HANDLE child_handle = 0;

      if (entry->handle == 0 || entry->handle == (uintptr_t)INVALID_HANDLE_VALUE) {
        return -EINVAL;
      }
      if (!DuplicateHandle(
              GetCurrentProcess(),
              (HANDLE)entry->handle,
              child_process,
              &child_handle,
              0,
              0,
              DUPLICATE_SAME_ACCESS)) {
        int error = map_windows_error(GetLastError());

        if (error == EBADF) {
          fd_snapshot_remove(snapshot, entry->fd);
          --i;
          continue;
        }
        return -error;
      }
      CloseHandle((HANDLE)entry->handle);
      entry->handle = (uintptr_t)child_handle;
      entry->flags &= ~CRT_FD_SNAPSHOT_FLAG_INHERITABLE;
      entry->flags |= CRT_FD_SNAPSHOT_FLAG_REMOTE_PROCESS_HANDLE;
      continue;
    }
    if (entry->kind != CRT_FD_SNAPSHOT_KIND_SOCKET) {
      continue;
    }
    {
      /* A handle duplicated into the child, as for a file. WSADuplicateSocket's protocol
       * information names the parent's socket: once the parent closes its copy (every spawner does)
       * the child's duplicate no longer closes gracefully -- data it sent just before exiting was
       * reset away at the peer. A Microsoft-provider socket is an IFS handle and duplicates like a
       * file; the protocol-information path stays for providers that refuse. */
      HANDLE child_socket = 0;

      if (entry->handle != 0 && entry->handle != (uintptr_t)INVALID_HANDLE_VALUE &&
          DuplicateHandle(GetCurrentProcess(), (HANDLE)entry->handle, child_process, &child_socket, 0, 0,
                          DUPLICATE_SAME_ACCESS)) {
        CloseHandle((HANDLE)entry->handle); /* the snapshot's own copy: a handle, not a closesocket() */
        entry->handle = (uintptr_t)child_socket;
        entry->flags &= ~CRT_FD_SNAPSHOT_FLAG_INHERITABLE;
        entry->flags |= CRT_FD_SNAPSHOT_FLAG_REMOTE_PROCESS_HANDLE;
        continue;
      }
    }
    memset(entry->socket_protocol_info, 0, sizeof(entry->socket_protocol_info));
    if (winsock.WSADuplicateSocketA(
            (SOCKET)entry->handle,
            child_pid,
            entry->socket_protocol_info) != 0) {
      return -map_wsa_error(winsock.WSAGetLastError());
    }
    if (entry->handle != 0 && entry->handle != (uintptr_t)INVALID_HANDLE_VALUE) {
      winsock.closesocket((SOCKET)entry->handle);
    }
    entry->handle = 0;
    entry->flags |= CRT_FD_SNAPSHOT_FLAG_SOCKET_DUPLICATED;
    entry->socket_protocol_info_size = CRT_FD_SOCKET_PROTOCOL_INFO_SIZE;
  }
  return 0;
}

/* --- fd handoff for the aarch64 fork()-capable startup self-relaunch ---
 *
 * libc/src/arch/windows/common/fork_capable_relaunch.c relaunches this
 * process's own image under a mitigation policy that makes memory-copy
 * fork() viable (see docs/design/windows_fork_emulation.md). That relaunch is
 * itself an ordinary CreateProcessA() hop, so without help it only
 * forwards the 3 standard handles -- any other fd this process itself
 * received (e.g. via posix_spawn_file_actions_adddup2()) is silently
 * lost across the hop, since its handle value is only meaningful in
 * *this* process, not the relaunched one. These three functions let
 * that aarch64-only file reuse this file's existing snapshot/duplicate/
 * pipe machinery -- the same one __crt_sys_posix_spawn() itself uses --
 * instead of reinventing fd_table access and DuplicateHandle()/
 * WSADuplicateSocketA() plumbing there. Not reentrant: relies on being
 * used at most once in flight, matching the self-relaunch's own
 * once-per-process-at-startup contract. */
static int bootstrap_write_exact(HANDLE handle, const void* buffer, DWORD size);

static struct crt_fd_snapshot relaunch_fd_snapshot;
static HANDLE relaunch_fd_snapshot_pipe_write;
static int relaunch_fd_snapshot_in_progress;

int __crt_windows_fd_snapshot_relaunch_begin(unsigned long long* out_pipe_read_handle) {
  HANDLE pipe_read = 0;
  HANDLE pipe_write = 0;
  struct {
    DWORD nLength;
    void* lpSecurityDescriptor;
    BOOL bInheritHandle;
  } security_attributes;
  int result;

  if (out_pipe_read_handle == 0 || relaunch_fd_snapshot_in_progress) {
    return EINVAL;
  }
  result = __crt_fd_snapshot_export(&relaunch_fd_snapshot);
  if (result != 0) {
    return result;
  }
  security_attributes.nLength = sizeof(security_attributes);
  security_attributes.lpSecurityDescriptor = 0;
  security_attributes.bInheritHandle = 1;
  if (!CreatePipe(&pipe_read, &pipe_write, &security_attributes, CRT_PIPE_BUFFER_SIZE)) {
    result = map_windows_error(GetLastError());
    __crt_fd_snapshot_dispose(&relaunch_fd_snapshot);
    return result;
  }
  (void)SetHandleInformation(pipe_write, HANDLE_FLAG_INHERIT, 0);
  relaunch_fd_snapshot_pipe_write = pipe_write;
  relaunch_fd_snapshot_in_progress = 1;
  *out_pipe_read_handle = (unsigned long long)(uintptr_t)pipe_read;
  return 0;
}

/* Call after CreateProcessA() of the CREATE_SUSPENDED relaunch child
 * succeeds. Duplicates each snapshotted fd's handle into the child's own
 * process (and each socket fd's WSAPROTOCOL_INFO via
 * WSADuplicateSocketA(), exactly as __crt_sys_posix_spawn() does), writes
 * the encoded snapshot through the pipe opened by _begin(), and closes
 * the write end. Returns 0 on success. The caller still owns
 * ResumeThread()ing the child itself (kept outside this function since
 * it isn't fd-related) and should TerminateProcess() it if this returns
 * nonzero, matching __crt_sys_posix_spawn()'s own failure handling. */
int __crt_windows_fd_snapshot_relaunch_finish(unsigned long long child_process_handle, unsigned long child_pid) {
  HANDLE child_process = (HANDLE)(uintptr_t)child_process_handle;
  char snapshot_text[65536];
  uint32_t length;
  long result;

  if (!relaunch_fd_snapshot_in_progress) {
    return EINVAL;
  }
  result = fd_snapshot_prepare_child_duplicates(&relaunch_fd_snapshot, child_process, (DWORD)child_pid);
  if (result == 0) {
    result = __crt_fd_snapshot_encode(&relaunch_fd_snapshot, snapshot_text, sizeof(snapshot_text));
    if (result != 0) {
      result = -result;
    }
  }
  if (result == 0) {
    length = (uint32_t)strlen(snapshot_text);
    if (bootstrap_write_exact(relaunch_fd_snapshot_pipe_write, &length, (DWORD)sizeof(length)) != 0 ||
        bootstrap_write_exact(relaunch_fd_snapshot_pipe_write, snapshot_text, length) != 0) {
      result = -EIO;
    }
  }
  if (result == 0) {
    uint64_t channel_values[CRT_SIGNAL_CHANNEL_VALUES];

    __crt_windows_channel_pass_on(child_process, channel_values);
    if (bootstrap_write_exact(relaunch_fd_snapshot_pipe_write, channel_values, (DWORD)sizeof(channel_values)) != 0) {
      result = -EIO;
    }
  }
  CloseHandle(relaunch_fd_snapshot_pipe_write);
  relaunch_fd_snapshot_pipe_write = 0;
  __crt_fd_snapshot_dispose(&relaunch_fd_snapshot);
  relaunch_fd_snapshot_in_progress = 0;
  return result == 0 ? 0 : (int)-result;
}

/* Call instead of _finish() when CreateProcessA() itself failed after a
 * successful _begin(). Cleans up the pipe and the exported snapshot. */
void __crt_windows_fd_snapshot_relaunch_abort(void) {
  if (!relaunch_fd_snapshot_in_progress) {
    return;
  }
  if (relaunch_fd_snapshot_pipe_write != 0) {
    CloseHandle(relaunch_fd_snapshot_pipe_write);
    relaunch_fd_snapshot_pipe_write = 0;
  }
  __crt_fd_snapshot_dispose(&relaunch_fd_snapshot);
  relaunch_fd_snapshot_in_progress = 0;
}

/* Used by both __crt_sys_fork() paths: the RtlCloneUserProcess path needs
 * every fd temporarily inheritable because it clones the whole handle
 * table regardless of individual inherit flags; the aarch64 memory-copy
 * path's child is a real CreateProcessA(bInheritHandles=1) child, which
 * follows ordinary Win32 semantics and only inherits handles already
 * marked HANDLE_FLAG_INHERIT -- so it needs the exact same temporary
 * marking around the spawn. */
static void fd_set_inherit_for_fork(unsigned char touched[CRT_FD_TABLE_SIZE],
                                    DWORD old_flags[CRT_FD_TABLE_SIZE]) {
  int fd;

  init_fd_table();
  memset(touched, 0, CRT_FD_TABLE_SIZE);
  for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
    DWORD flags = 0;

    if (fd_kind[fd] != CRT_FD_KIND_FILE ||
        fd_table[fd] == 0 ||
        fd_table[fd] == INVALID_HANDLE_VALUE) {
      continue;
    }
    if (!GetHandleInformation(fd_table[fd], &flags)) {
      continue;
    }
    touched[fd] = 1;
    old_flags[fd] = flags;
    if ((flags & HANDLE_FLAG_INHERIT) == 0) {
      (void)SetHandleInformation(fd_table[fd], HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
  }
}

static void fd_restore_inherit_after_fork(const unsigned char touched[CRT_FD_TABLE_SIZE],
                                          const DWORD old_flags[CRT_FD_TABLE_SIZE]) {
  int fd;

  for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
    if (touched[fd] &&
        fd_kind[fd] == CRT_FD_KIND_FILE &&
        fd_table[fd] != 0 &&
        fd_table[fd] != INVALID_HANDLE_VALUE) {
      (void)SetHandleInformation(
          fd_table[fd], HANDLE_FLAG_INHERIT, old_flags[fd] & HANDLE_FLAG_INHERIT);
    }
  }
}

static void fd_clear_inherit_for_spawn(unsigned char touched[CRT_FD_TABLE_SIZE],
                                       DWORD old_flags[CRT_FD_TABLE_SIZE]) {
  int fd;

  init_fd_table();
  memset(touched, 0, CRT_FD_TABLE_SIZE);
  for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
    DWORD flags = 0;

    if (fd_kind[fd] != CRT_FD_KIND_FILE ||
        fd_table[fd] == 0 ||
        fd_table[fd] == INVALID_HANDLE_VALUE) {
      continue;
    }
    if (!GetHandleInformation(fd_table[fd], &flags)) {
      continue;
    }
    touched[fd] = 1;
    old_flags[fd] = flags;
    if ((flags & HANDLE_FLAG_INHERIT) != 0) {
      (void)SetHandleInformation(fd_table[fd], HANDLE_FLAG_INHERIT, 0);
    }
  }
}

static void fd_disable_inherit_in_current_process(void) {
  int fd;

  init_fd_table();
  for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
    if (fd_kind[fd] == CRT_FD_KIND_FILE &&
        fd_table[fd] != 0 &&
        fd_table[fd] != INVALID_HANDLE_VALUE) {
      (void)SetHandleInformation(fd_table[fd], HANDLE_FLAG_INHERIT, 0);
    }
  }
}

void __crt_fd_after_fork_child(void) {
  int i;

  fd_disable_inherit_in_current_process();
  for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
    /* CreateProcess's memory-copy fork does not inherit these private,
     * non-inheritable wait handles. Only their numbers were copied in
     * .data; a number may now name an unrelated child-owned loader/event
     * handle. Discard the registry without closing borrowed values.
     * The legacy NT clone really inherits the handle table instead. */
    if (windows_unregistered_clone &&
        child_process_table[i] != 0 && child_process_table[i] != INVALID_HANDLE_VALUE) {
      CloseHandle(child_process_table[i]);
    }
    child_process_table[i] = 0;
    child_pid_table[i] = 0;
    child_notified_table[i] = 0;
  }
  if (windows_unregistered_clone &&
      private_wait_process != 0 && private_wait_process != INVALID_HANDLE_VALUE) {
    CloseHandle(private_wait_process);
  }
  private_wait_process = 0;
  private_wait_pid = 0;
  forking_group_job = 0;
  forking_group_section = 0;
  for (i = 0; i < CRT_GROUP_SLOTS; ++i) {
    if (windows_unregistered_clone) {
      if (owned_spawn_jobs[i] != 0) CloseHandle(owned_spawn_jobs[i]);
      if (owned_spawn_leaders[i] != 0) CloseHandle(owned_spawn_leaders[i]);
      __crt_windows_channel_discard(&owned_group_sections[i]);
    }
    memset(&owned_group_sections[i], 0, sizeof(owned_group_sections[i])); /* numbers and views of the parent */
    owned_spawn_leaders[i] = 0;
    owned_spawn_jobs[i] = 0;
    owned_spawn_pids[i] = 0;
  }
  crt_atomic_store_release(&owned_spawn_lock.state, 0);
  unmapped_after_fork_child();
}

int __crt_fd_get_cloexec(int fd) {
  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] == CRT_FD_KIND_NONE) {
    errno = EBADF;
    return 0;
  }
  return (fd_flags[fd] & FD_CLOEXEC) != 0;
}

int __crt_fd_set_cloexec(int fd, int cloexec) {
  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] == CRT_FD_KIND_NONE) {
    errno = EBADF;
    return -1;
  }
  if (cloexec) {
    fd_flags[fd] |= FD_CLOEXEC;
  } else {
    fd_flags[fd] &= ~FD_CLOEXEC;
  }
  return 0;
}

/* F_GETFL/F_SETFL (real O_NONBLOCK support): unlike Linux/macOS (see
 * fd.c's own __crt_fd_get_status_flags/__crt_fd_set_status_flags),
 * Windows has no single fcntl(2)-equivalent syscall to forward to --
 * needs real per-fd-type handling, matching the TODO this function
 * used to be. Found and fixed porting curl for real (the Linux/macOS
 * fix, in fd.c, was made earlier in this same porting pass but never
 * exercised on Windows until a real Windows curl build got far enough
 * to actually reach it): curl's own internal wakeup pipe/socketpair
 * fallback (lib/socketpair.c) sets O_NONBLOCK expecting a real
 * non-blocking fd back, then does a "drain if pending, don't block
 * otherwise" read on every curl_multi_perform() call -- with this
 * still a no-op, that read blocked forever on the very first call,
 * hanging curl_easy_perform() indefinitely, the exact same shape as
 * the already-fixed Linux/macOS bug, just not yet reachable there
 * until pipe() itself was correctly detected by curl's own configure
 * (see porting/shims/win32/libtool_wrapper_compat.h's own notes for
 * that distinct, prerequisite bug). Root-caused by direct process
 * inspection (Get-Process showing 0% CPU, the fd's own process still
 * alive minutes past a 20-second CURLOPT_TIMEOUT that never fired --
 * a real blocked ReadFile(), not a busy loop), then confirmed reading
 * this exact function's own prior no-op source, not guessed.
 *
 * SOCKET fds: real winsock ioctlsocket(FIONBIO), already loaded via
 * GetProcAddress elsewhere in this file (see winsock_api). recv()/
 * send() already correctly map WSAEWOULDBLOCK to EAGAIN via
 * map_wsa_error() -- nothing else needed there.
 *
 * Pipe fds (this project's fd table classifies pipes as plain
 * CRT_FD_KIND_FILE -- see crt_fd_table.h -- so GetFileType() is the
 * only way to tell a pipe apart from a real file, the same technique
 * __crt_sys_lseek()'s own ESPIPE check above already uses):
 * SetNamedPipeHandleState(PIPE_NOWAIT), the real Win32 mechanism for a
 * non-blocking anonymous pipe (CreatePipe()'s handles are secretly
 * backed by named-pipe kernel objects under a unique generated name,
 * so this real Win32 API works on them despite never having gone
 * through CreateNamedPipe() directly -- a well-known, if slightly
 * obscure, Win32 API fact). Real regular (non-pipe, non-console) files
 * are left alone -- O_NONBLOCK is meaningless for them under POSIX
 * too, real Linux fcntl(2) silently accepts and ignores it there. The
 * resulting non-blocking-read/write behavior (ERROR_NO_DATA on an
 * empty PIPE_NOWAIT read, 0 bytes successfully "written" on a full
 * one) is translated to EAGAIN in __crt_sys_read()/__crt_sys_write()
 * below, gated on fd_nonblock[] (set here), not applied unconditionally
 * -- see CRT_ERROR_NO_DATA's own comment for why that gating matters. */
int __crt_fd_get_status_flags(int fd) {
  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] == CRT_FD_KIND_NONE) {
    errno = EBADF;
    return -1;
  }
  return O_RDWR | (fd_nonblock[fd] ? O_NONBLOCK : 0);
}

int __crt_fd_set_status_flags(int fd, int flags) {
  int want_nonblock = (flags & O_NONBLOCK) != 0;

  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] == CRT_FD_KIND_NONE) {
    errno = EBADF;
    return -1;
  }
  if (fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    unsigned long mode = want_nonblock ? 1UL : 0UL;
    SOCKET s = get_fd_socket(fd);
    if (s != INVALID_SOCKET && winsock.ioctlsocket != 0 &&
        winsock.ioctlsocket(s, (long)CRT_WS_FIONBIO, &mode) == SOCKET_ERROR) {
      errno = map_wsa_error(winsock.WSAGetLastError());
      return -1;
    }
  } else {
    HANDLE handle = get_fd_handle(fd);
    if (handle != INVALID_HANDLE_VALUE && GetFileType(handle) == FILE_TYPE_PIPE) {
      DWORD mode = want_nonblock ? CRT_PIPE_NOWAIT : CRT_PIPE_WAIT;
      if (!SetNamedPipeHandleState(handle, &mode, 0, 0)) {
        errno = map_windows_error(GetLastError());
        return -1;
      }
    }
    /* Real regular files (GetFileType() == FILE_TYPE_DISK): no-op,
     * intentionally -- see this function's own top comment. */
  }
  fd_nonblock[fd] = want_nonblock;
  return 0;
}

static int bootstrap_read_exact(HANDLE handle, void* buffer, DWORD size) {
  char* out = (char*)buffer;
  DWORD offset = 0;

  while (offset < size) {
    DWORD got = 0;

    if (!ReadFile(handle, out + offset, size - offset, &got, 0) || got == 0) {
      return -EIO;
    }
    offset += got;
  }
  return 0;
}

static int bootstrap_write_exact(HANDLE handle, const void* buffer, DWORD size) {
  const char* in = (const char*)buffer;
  DWORD offset = 0;

  while (offset < size) {
    DWORD wrote = 0;

    if (!WriteFile(handle, in + offset, size - offset, &wrote, 0) || wrote == 0) {
      return -EIO;
    }
    offset += wrote;
  }
  return 0;
}

static int bootstrap_read_fd_snapshot_from_pipe(char* buffer, DWORD size) {
  const char* pipe_text = getenv(CRT_FD_SNAPSHOT_PIPE_ENV);
  unsigned long long handle_value = 0;
  uint32_t length = 0;
  HANDLE pipe_handle;

  if (pipe_text == 0 || pipe_text[0] == 0 || buffer == 0 || size == 0) {
    return ENOENT;
  }
  if (parse_hex_u64(pipe_text, &handle_value) != 0 ||
      handle_value == 0 ||
      handle_value == (uintptr_t)INVALID_HANDLE_VALUE) {
    return EINVAL;
  }
  pipe_handle = (HANDLE)(uintptr_t)handle_value;
  if (bootstrap_read_exact(pipe_handle, &length, (DWORD)sizeof(length)) != 0 ||
      length == 0 ||
      length >= size) {
    CloseHandle(pipe_handle);
    return EINVAL;
  }
  if (bootstrap_read_exact(pipe_handle, buffer, length) != 0) {
    CloseHandle(pipe_handle);
    return EIO;
  }
  buffer[length] = 0;
  {
    /* The channel record; a parent without one just closes the pipe here. */
    uint64_t channel_values[CRT_SIGNAL_CHANNEL_VALUES];

    if (bootstrap_read_exact(pipe_handle, channel_values, (DWORD)sizeof(channel_values)) == 0) {
      __crt_windows_channel_inherit(channel_values);
    }
  }
  CloseHandle(pipe_handle);
  return 0;
}

static void child_bootstrap_apply(void) {
  const char* marker = getenv(CRT_CHILD_BOOTSTRAP_ENV);
  const char* encoded = getenv(CRT_FD_SNAPSHOT_ENV);
  const char* cwd = getenv(CRT_BOOTSTRAP_CWD_ENV);
  const char* rootfs = getenv(CRT_BOOTSTRAP_ROOTFS_ENV);
  const char* sigmask = getenv(CRT_BOOTSTRAP_SIGMASK_ENV);
  const char* sigdefault = getenv(CRT_BOOTSTRAP_SIGDEFAULT_ENV);
  const char* sigignore = getenv(CRT_BOOTSTRAP_SIGIGNORE_ENV);
  struct crt_fd_snapshot snapshot;
  char pipe_snapshot_text[65536];
  unsigned long long mask_value;
  unsigned long long default_value;
  unsigned long long ignore_value;

  if ((marker == 0 || marker[0] == 0) && (encoded == 0 || encoded[0] == 0)) {
    return;
  }
  if (rootfs != 0 && rootfs[0] != 0) {
    (void)setenv("CRT_ROOTFS", rootfs, 1);
  }
  if (cwd != 0 && cwd[0] != 0) {
    (void)SetCurrentDirectoryA(cwd);
  }
  if (sigmask != 0 && parse_hex_u64(sigmask, &mask_value) == 0) {
    __crt_signal_set_mask((sigset64_t)mask_value);
  }
  if (sigignore != 0 && parse_hex_u64(sigignore, &ignore_value) == 0) {
    __crt_signal_ignore((sigset64_t)ignore_value);
  }
  if (sigdefault != 0 && parse_hex_u64(sigdefault, &default_value) == 0) {
    __crt_signal_reset_defaults((sigset64_t)default_value);
  }
  if ((encoded == 0 || encoded[0] == 0) &&
      bootstrap_read_fd_snapshot_from_pipe(pipe_snapshot_text, sizeof(pipe_snapshot_text)) == 0) {
    encoded = pipe_snapshot_text;
  }
  if (encoded == 0 || encoded[0] == 0) {
    return;
  }
  if (__crt_fd_snapshot_decode(encoded, &snapshot) == 0) {
    if (__crt_fd_snapshot_import(&snapshot) == 0) {
      __crt_fd_snapshot_dispose(&snapshot);
    }
  }
}

/* The bootstrap variables are a transport between a CRT parent and this process, not part of the environment its
 * parent asked for. They are consumed above, so drop them from this process's environment table: a program (and the
 * CLI's "exactly the environment I passed" contract) must not see CRT_CHILD_BOOTSTRAP, CRT_BOOTSTRAP_*, or the
 * snapshot variables, and a stale CRT_FD_SNAPSHOT_PIPE handle value must not outlive its pipe. Only this process's
 * table changes: the operating-system block that a fork-capable relaunch inherits is untouched, and the relaunched
 * image runs this same function. CRT_ROOTFS, derived from CRT_BOOTSTRAP_ROOTFS above, deliberately stays. */
void __crt_child_bootstrap(void) {
  child_bootstrap_apply();
  (void)unsetenv(CRT_CHILD_BOOTSTRAP_ENV);
  (void)unsetenv(CRT_FD_SNAPSHOT_ENV);
  (void)unsetenv(CRT_FD_SNAPSHOT_PIPE_ENV);
  (void)unsetenv(CRT_BOOTSTRAP_CWD_ENV);
  (void)unsetenv(CRT_BOOTSTRAP_ROOTFS_ENV);
  (void)unsetenv(CRT_BOOTSTRAP_SIGMASK_ENV);
  (void)unsetenv(CRT_BOOTSTRAP_SIGDEFAULT_ENV);
  (void)unsetenv(CRT_BOOTSTRAP_SIGIGNORE_ENV);
}

static long open_spawn_action_handle(
    const char* path,
    int flags,
    unsigned int mode,
    HANDLE* out) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD access = 0;
  DWORD disposition = OPEN_EXISTING;
  DWORD attrs;
  DWORD file_flags = FILE_ATTRIBUTE_NORMAL;
  struct {
    DWORD nLength;
    void* lpSecurityDescriptor;
    BOOL bInheritHandle;
  } security_attributes;
  (void)mode;

  if ((flags & O_RDWR) == O_RDWR) {
    access = GENERIC_READ | GENERIC_WRITE;
  } else if (flags & O_WRONLY) {
    access = GENERIC_WRITE;
  } else {
    access = GENERIC_READ;
  }
  if ((flags & O_CREAT) && (flags & O_EXCL)) {
    disposition = CREATE_NEW;
  } else if ((flags & O_CREAT) && (flags & O_TRUNC)) {
    disposition = CREATE_ALWAYS;
  } else if (flags & O_CREAT) {
    disposition = OPEN_ALWAYS;
  } else {
    disposition = OPEN_EXISTING;
  }
  attrs = GetFileAttributesA(host_path);
  if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    file_flags = FILE_FLAG_BACKUP_SEMANTICS;
  }
  security_attributes.nLength = sizeof(security_attributes);
  security_attributes.lpSecurityDescriptor = 0;
  security_attributes.bInheritHandle = 0;
  *out = CreateFileA(host_path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     &security_attributes, disposition, file_flags, 0);
  return *out == INVALID_HANDLE_VALUE ? fail_last_error() : 0;
}

static struct crt_fd_snapshot_entry* fd_snapshot_find_entry(struct crt_fd_snapshot* snapshot, int fd) {
  unsigned int i;

  for (i = 0; i < snapshot->count; ++i) {
    if (snapshot->entries[i].fd == fd) {
      return &snapshot->entries[i];
    }
  }
  return 0;
}

static const struct crt_fd_snapshot_entry* fd_snapshot_find_const_entry(
    const struct crt_fd_snapshot* snapshot,
    int fd) {
  unsigned int i;

  for (i = 0; i < snapshot->count; ++i) {
    if (snapshot->entries[i].fd == fd) {
      return &snapshot->entries[i];
    }
  }
  return 0;
}

static void fd_snapshot_close_entry(struct crt_fd_snapshot_entry* entry) {
  if (entry->handle != 0 && entry->handle != (uintptr_t)INVALID_HANDLE_VALUE) {
    /* Snapshot entries originate in DuplicateHandle(), including socket entries. closesocket()
     * rejects that raw snapshot copy and leaks it; only an imported fd-table socket is closed with
     * closesocket(). */
    CloseHandle((HANDLE)entry->handle);
  }
  entry->handle = 0;
  entry->kind = CRT_FD_SNAPSHOT_KIND_NONE;
  entry->flags = 0;
}

static long fd_snapshot_remove(struct crt_fd_snapshot* snapshot, int fd) {
  unsigned int i;

  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE) {
    return -EBADF;
  }
  for (i = 0; i < snapshot->count; ++i) {
    if (snapshot->entries[i].fd == fd) {
      fd_snapshot_close_entry(&snapshot->entries[i]);
      if (i + 1 < snapshot->count) {
        snapshot->entries[i] = snapshot->entries[snapshot->count - 1];
      }
      --snapshot->count;
      memset(&snapshot->entries[snapshot->count], 0, sizeof(snapshot->entries[snapshot->count]));
      return 0;
    }
  }
  return 0;
}

static long fd_snapshot_set_handle(
    struct crt_fd_snapshot* snapshot,
    int fd,
    int kind,
    HANDLE handle) {
  struct crt_fd_snapshot_entry* entry;

  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE) {
    return -EBADF;
  }
  if ((kind != CRT_FD_SNAPSHOT_KIND_FILE && kind != CRT_FD_SNAPSHOT_KIND_SOCKET) ||
      handle == 0 ||
      handle == INVALID_HANDLE_VALUE) {
    return -EINVAL;
  }
  entry = fd_snapshot_find_entry(snapshot, fd);
  if (entry == 0) {
    if (snapshot->count == CRT_FD_SNAPSHOT_MAX) {
      return -EMFILE;
    }
    entry = &snapshot->entries[snapshot->count++];
    memset(entry, 0, sizeof(*entry));
    entry->fd = fd;
  } else {
    fd_snapshot_close_entry(entry);
  }
  entry->fd = fd;
  entry->kind = kind;
  entry->flags = kind == CRT_FD_SNAPSHOT_KIND_FILE ? CRT_FD_SNAPSHOT_FLAG_INHERITABLE : 0;
  entry->handle = (uintptr_t)handle;
  return 0;
}

static HANDLE fd_snapshot_handle_for_fd(const struct crt_fd_snapshot* snapshot, int fd) {
  const struct crt_fd_snapshot_entry* entry = fd_snapshot_find_const_entry(snapshot, fd);

  if (entry == 0 ||
      entry->kind != CRT_FD_SNAPSHOT_KIND_FILE ||
      entry->handle == 0 ||
      entry->handle == (uintptr_t)INVALID_HANDLE_VALUE) {
    return INVALID_HANDLE_VALUE;
  }
  return (HANDLE)entry->handle;
}

static long fd_snapshot_dup2(struct crt_fd_snapshot* snapshot, int fd, int new_fd) {
  const struct crt_fd_snapshot_entry* source_entry = fd_snapshot_find_const_entry(snapshot, fd);
  HANDLE source;
  HANDLE duplicate = 0;

  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || new_fd < 0 || new_fd >= CRT_FD_TABLE_SIZE) {
    return -EBADF;
  }
  if (source_entry == 0 ||
      (source_entry->kind != CRT_FD_SNAPSHOT_KIND_FILE &&
       source_entry->kind != CRT_FD_SNAPSHOT_KIND_SOCKET) ||
      source_entry->handle == 0 ||
      source_entry->handle == (uintptr_t)INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (fd == new_fd) {
    return 0;
  }
  source = (HANDLE)source_entry->handle;
  if (!DuplicateHandle(
          GetCurrentProcess(),
          source,
          GetCurrentProcess(),
          &duplicate,
          0,
          0,
          DUPLICATE_SAME_ACCESS)) {
    return -map_windows_error(GetLastError());
  }
  return fd_snapshot_set_handle(snapshot, new_fd, source_entry->kind, duplicate);
}

static long prepare_spawn_startup(
    const posix_spawn_file_actions_t actions,
    const posix_spawnattr_t attr,
    struct crt_startupinfo* startup,
    const char** current_directory,
    char current_directory_buffer[4096],
    struct crt_fd_snapshot* fd_snapshot,
    DWORD* creation_flags) {
  struct __posix_spawn_file_action* action;
  HANDLE std_input;
  HANDLE std_output;
  HANDLE std_error;

  memset(startup, 0, sizeof(*startup));
  startup->cb = sizeof(*startup);
  *current_directory = 0;
  *creation_flags = 0;
  if (actions != 0) {
    for (action = actions->head; action != 0; action = action->next) {
      if (action->kind == CRT_SPAWN_ACTION_OPEN) {
        HANDLE handle = 0;
        long result;

        result = open_spawn_action_handle(action->path, action->flags, action->mode, &handle);
        if (result != 0) {
          return result;
        }
        result = fd_snapshot_set_handle(
            fd_snapshot, action->new_fd, CRT_FD_SNAPSHOT_KIND_FILE, handle);
        if (result != 0) {
          CloseHandle(handle);
          return result;
        }
      } else if (action->kind == CRT_SPAWN_ACTION_CLOSE) {
        long result = fd_snapshot_remove(fd_snapshot, action->fd);

        if (result != 0) {
          return result;
        }
      } else if (action->kind == CRT_SPAWN_ACTION_DUP2) {
        long result = fd_snapshot_dup2(fd_snapshot, action->fd, action->new_fd);

        if (result != 0) {
          return result;
        }
      } else if (action->kind == CRT_SPAWN_ACTION_CHDIR) {
        const char* host_path = translate_path_for_host(action->path, current_directory_buffer);

        *current_directory = host_path;
      } else {
        return -ENOTSUP;
      }
    }
  }
  if (attr != 0 &&
      (attr->flags & (POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSID)) != 0) {
    if ((attr->flags & POSIX_SPAWN_SETPGROUP) != 0 && attr->pgroup != 0) {
      return attr->pgroup < 0 ? -EINVAL : -ENOTSUP;
    }
    *creation_flags |= CRT_CREATE_NEW_PROCESS_GROUP | CRT_CREATE_SUSPENDED;
  }
  if (attr != 0 &&
      (attr->flags & (POSIX_SPAWN_SETSCHEDPARAM | POSIX_SPAWN_SETSCHEDULER)) != 0) {
    return -ENOTSUP;
  }
  std_input = fd_snapshot_handle_for_fd(fd_snapshot, 0);
  std_output = fd_snapshot_handle_for_fd(fd_snapshot, 1);
  std_error = fd_snapshot_handle_for_fd(fd_snapshot, 2);
  startup->dwFlags = CRT_STARTF_USESTDHANDLES;
  startup->hStdInput = std_input != INVALID_HANDLE_VALUE ? std_input : INVALID_HANDLE_VALUE;
  startup->hStdOutput = std_output != INVALID_HANDLE_VALUE ? std_output : INVALID_HANDLE_VALUE;
  startup->hStdError = std_error != INVALID_HANDLE_VALUE ? std_error : INVALID_HANDLE_VALUE;
  return 0;
}

static long remember_child_process(DWORD pid, HANDLE process) {
  int i;

  for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
    if (child_process_table[i] == 0) {
      child_process_table[i] = process;
      child_pid_table[i] = pid;
      child_notified_table[i] = 0;
      crt_debug_spawn_trace("remember_child_slot", (unsigned long long)i);
      return (long)pid;
    }
  }
  crt_debug_spawn_trace("remember_child_table_full", (unsigned long long)CRT_FD_TABLE_SIZE);
  return -EMFILE;
}

static long prepare_native_windows_spawn_startup(
    const posix_spawn_file_actions_t actions,
    const posix_spawnattr_t attr,
    struct crt_startupinfo* startup,
    const char** current_directory,
    char current_directory_buffer[4096],
    struct crt_fd_snapshot* fd_snapshot,
    DWORD* creation_flags) {
  HANDLE std_input;
  HANDLE std_output;
  HANDLE std_error;

  long result = prepare_spawn_startup(
      actions,
      attr,
      startup,
      current_directory,
      current_directory_buffer,
      fd_snapshot,
      creation_flags);
  if (result != 0) {
    return result;
  }
  std_input = fd_snapshot_handle_for_fd(fd_snapshot, 0);
  std_output = fd_snapshot_handle_for_fd(fd_snapshot, 1);
  std_error = fd_snapshot_handle_for_fd(fd_snapshot, 2);
  startup->dwFlags = CRT_STARTF_USESTDHANDLES;
  startup->hStdInput = std_input != INVALID_HANDLE_VALUE ? std_input : INVALID_HANDLE_VALUE;
  startup->hStdOutput = std_output != INVALID_HANDLE_VALUE ? std_output : INVALID_HANDLE_VALUE;
  startup->hStdError = std_error != INVALID_HANDLE_VALUE ? std_error : INVALID_HANDLE_VALUE;
  return 0;
}

static void set_native_spawn_stdio_inherit(
    const struct crt_startupinfo* startup,
    HANDLE handles[3],
    DWORD old_flags[3],
    unsigned char touched[3]) {
  int i;

  handles[0] = startup->hStdInput;
  handles[1] = startup->hStdOutput;
  handles[2] = startup->hStdError;
  memset(touched, 0, 3);
  for (i = 0; i < 3; ++i) {
    DWORD flags = 0;

    if (handles[i] == 0 || handles[i] == INVALID_HANDLE_VALUE) {
      continue;
    }
    if (!GetHandleInformation(handles[i], &flags)) {
      continue;
    }
    touched[i] = 1;
    old_flags[i] = flags;
    if ((flags & HANDLE_FLAG_INHERIT) == 0) {
      (void)SetHandleInformation(handles[i], HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
  }
}

static void restore_native_spawn_stdio_inherit(
    const HANDLE handles[3],
    const DWORD old_flags[3],
    const unsigned char touched[3]) {
  int i;

  for (i = 0; i < 3; ++i) {
    if (touched[i]) {
      (void)SetHandleInformation(handles[i], HANDLE_FLAG_INHERIT, old_flags[i]);
    }
  }
}

static HANDLE find_child_process(long pid, int* index) {
  int i;

  for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
    if (child_process_table[i] != 0 &&
        (pid == -1 || child_pid_table[i] == (DWORD)pid)) {
      if (index != 0) {
        *index = i;
      }
      return child_process_table[i];
    }
  }
  return 0;
}

static void forget_child_process_at(int index) {
  crt_debug_spawn_trace("forget_child_slot", (unsigned long long)index);
  __crt_windows_channel_forget(child_pid_table[index]);
  child_process_table[index] = 0;
  child_pid_table[index] = 0;
  child_notified_table[index] = 0;
}

long __crt_sys_geteuid(void);

/* The one reading of a Windows exit code that waitpid() and SIGCHLD share (see CRT_EXIT_SIGNAL_TAG):
 * a code tagged for a signal means "killed by that signal", anything else is an exit status.
 * `killed` is 1 or 0; `value` is the signal number or the low eight bits of the exit code. */
static void decode_child_exit(DWORD exit_code, int* killed, int* value) {
  if ((exit_code & 0xFFFF0000UL) == CRT_EXIT_SIGNAL_TAG) {
    *killed = 1;
    *value = (int)(exit_code & 0x7f);
  } else {
    *killed = 0;
    *value = (int)exit_code & 0xff;
  }
}

/* The wait status waitpid() stores for that exit code. */
static int child_wait_status(DWORD exit_code) {
  int killed;
  int value;

  decode_child_exit(exit_code, &killed, &value);
  return killed ? value : value << 8;
}

static void fill_child_siginfo(siginfo_t* info, DWORD pid, DWORD exit_code) {
  int killed;
  int value;

  decode_child_exit(exit_code, &killed, &value);
  memset(info, 0, sizeof(*info));
  info->si_signo = SIGCHLD;
  info->si_code = killed ? CLD_KILLED : CLD_EXITED;
  info->si_pid = (pid_t)pid;
  info->si_uid = (uid_t)__crt_sys_geteuid();
  info->si_status = value;
}

/* Real SIGCHLD delivery for Windows -- see docs/design/signal_delivery.md, "Windows (SIGCHLD)".
 * Windows has no kernel mechanism that generates an async child-exit signal, so this replaces one:
 * a cheap, synchronous, non-blocking scan of the child registry (child_process_table), called from
 * the places a real SIGCHLD would need to be observed -- __crt_signal_backend_sigprocmask() (a child
 * exited while SIGCHLD was blocked, now unblocked, as the kernel delivers inside the unblocking
 * sigprocmask()), __crt_signal_backend_sigsuspend() and __crt_sys_poll()'s blocking loop (a child
 * exits while the call waits).
 *
 * Takes one previously-unobserved exit out of the registry and describes it the way a kernel's
 * SIGCHLD does: si_pid is the child, si_code is CLD_EXITED (si_status is the exit status) or
 * CLD_KILLED (si_status is the signal), decoded exactly as waitpid() will report the same child.
 * si_utime and si_stime stay 0. The exit's slot in child_notified_table is marked, so it is not
 * reported again: SIGCHLD is edge-triggered. If SIGCHLD is blocked nothing is marked, so a later
 * call, once unblocked, still finds the exit: "pending while blocked, delivered on unblock".
 * Several exits seen at once are returned one per call, in registry order; the registry is not
 * changed otherwise, waitpid() reaps. Returns 1 and fills `info` (which may be null), or 0 when
 * SIGCHLD is blocked or nothing new has exited. The caller dispatches the signal: it alone knows
 * whether the call must also return -EINTR (the poll loop) or just go on. */
int __crt_windows_take_sigchld(siginfo_t* info) {
  sigset64_t mask;
  int i;

  __crt_signal_get_mask(&mask);
  if ((mask & ((sigset64_t)1ULL << (SIGCHLD - 1))) != 0) {
    return 0;
  }
  for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
    DWORD exit_code = 127; /* waitpid()'s own default if the code cannot be read */

    if (child_process_table[i] == 0 || child_notified_table[i] != 0) {
      continue;
    }
    if (WaitForSingleObject(child_process_table[i], 0) != CRT_WAIT_OBJECT_0) {
      continue;
    }
    child_notified_table[i] = 1;
    if (info != 0) {
      (void)GetExitCodeProcess(child_process_table[i], &exit_code);
      fill_child_siginfo(info, child_pid_table[i], exit_code);
    }
    return 1;
  }
  return 0;
}

static time_t filetime_to_time(const struct crt_filetime* ft) {
  unsigned long long ticks = ((unsigned long long)ft->high << 32) | ft->low;

  if (ticks < SEC_TO_UNIX_EPOCH * WINDOWS_TICK) {
    return 0;
  }
  ticks -= SEC_TO_UNIX_EPOCH * WINDOWS_TICK;
  return (time_t)(ticks / WINDOWS_TICK);
}

static void time_to_filetime(time_t seconds, long microseconds, struct crt_filetime* ft) {
  unsigned long long ticks;

  if (seconds < 0) {
    seconds = 0;
  }
  if (microseconds < 0) {
    microseconds = 0;
  }
  ticks = ((unsigned long long)seconds + SEC_TO_UNIX_EPOCH) * WINDOWS_TICK;
  ticks += (unsigned long long)microseconds * 10ULL;
  ft->low = (DWORD)(ticks & 0xffffffffU);
  ft->high = (DWORD)(ticks >> 32);
}

static void init_fd_table(void) {
  if (__atomic_load_n(&fd_table_initialized, __ATOMIC_ACQUIRE)) {
    return;
  }
  crt_spin_lock(&fd_slots_lock);
  if (__atomic_load_n(&fd_table_initialized, __ATOMIC_RELAXED)) {
    crt_spin_unlock(&fd_slots_lock);
    return;
  }
  fd_table[0] = GetStdHandle(STD_INPUT_HANDLE);
  fd_table[1] = GetStdHandle(STD_OUTPUT_HANDLE);
  fd_table[2] = GetStdHandle(STD_ERROR_HANDLE);
  fd_kind[0] = CRT_FD_KIND_FILE;
  fd_kind[1] = CRT_FD_KIND_FILE;
  fd_kind[2] = CRT_FD_KIND_FILE;
  fd_flags[0] = 0;
  fd_flags[1] = 0;
  fd_flags[2] = 0;
  __atomic_store_n(&fd_table_initialized, 1, __ATOMIC_RELEASE);
  crt_spin_unlock(&fd_slots_lock);
}

static long init_winsock(void) {
  HANDLE module;
  unsigned char data[512];

  if (winsock_initialized) {
    return 0;
  }
  module = LoadLibraryA("ws2_32.dll");
  if (module == 0) {
    return -ENOSYS;
  }
  winsock.WSAStartup = (int (CRT_WINAPI*)(WORD, void*))GetProcAddress(module, "WSAStartup");
  winsock.WSAGetLastError = (int (CRT_WINAPI*)(void))GetProcAddress(module, "WSAGetLastError");
  winsock.socket = (SOCKET(CRT_WINAPI*)(int, int, int))GetProcAddress(module, "socket");
  winsock.bind =
      (int (CRT_WINAPI*)(SOCKET, const struct sockaddr*, int))GetProcAddress(module, "bind");
  winsock.listen = (int (CRT_WINAPI*)(SOCKET, int))GetProcAddress(module, "listen");
  winsock.accept =
      (SOCKET(CRT_WINAPI*)(SOCKET, struct sockaddr*, int*))GetProcAddress(module, "accept");
  winsock.connect =
      (int (CRT_WINAPI*)(SOCKET, const struct sockaddr*, int))GetProcAddress(module, "connect");
  winsock.send =
      (int (CRT_WINAPI*)(SOCKET, const char*, int, int))GetProcAddress(module, "send");
  winsock.recv = (int (CRT_WINAPI*)(SOCKET, char*, int, int))GetProcAddress(module, "recv");
  winsock.sendto = (int (CRT_WINAPI*)(
      SOCKET,
      const char*,
      int,
      int,
      const struct sockaddr*,
      int))GetProcAddress(module, "sendto");
  winsock.recvfrom = (int (CRT_WINAPI*)(
      SOCKET,
      char*,
      int,
      int,
      struct sockaddr*,
      int*))GetProcAddress(module, "recvfrom");
  winsock.getsockname =
      (int (CRT_WINAPI*)(SOCKET, struct sockaddr*, int*))GetProcAddress(module, "getsockname");
  winsock.getpeername =
      (int (CRT_WINAPI*)(SOCKET, struct sockaddr*, int*))GetProcAddress(module, "getpeername");
  winsock.setsockopt = (int (CRT_WINAPI*)(
      SOCKET,
      int,
      int,
      const char*,
      int))GetProcAddress(module, "setsockopt");
  winsock.getsockopt = (int (CRT_WINAPI*)(
      SOCKET,
      int,
      int,
      char*,
      int*))GetProcAddress(module, "getsockopt");
  winsock.shutdown = (int (CRT_WINAPI*)(SOCKET, int))GetProcAddress(module, "shutdown");
  winsock.closesocket = (int (CRT_WINAPI*)(SOCKET))GetProcAddress(module, "closesocket");
  winsock.ioctlsocket =
      (int (CRT_WINAPI*)(SOCKET, long, unsigned long*))GetProcAddress(module, "ioctlsocket");
  winsock.WSADuplicateSocketA =
      (int (CRT_WINAPI*)(SOCKET, DWORD, void*))GetProcAddress(module, "WSADuplicateSocketA");
  winsock.WSAIoctl = (int (CRT_WINAPI*)(SOCKET, DWORD, void*, DWORD, void*, DWORD, DWORD*, void*, void*))
      GetProcAddress(module, "WSAIoctl");
  winsock.WSASocketA =
      (SOCKET(CRT_WINAPI*)(int, int, int, void*, unsigned int, DWORD))GetProcAddress(
          module, "WSASocketA");
  winsock.select = (int (CRT_WINAPI*)(int, void*, void*, void*, const void*))GetProcAddress(
      module, "select");
  winsock.GetAddrInfoW = (int (CRT_WINAPI*)(const uint16_t*, const uint16_t*, const void*, void*))GetProcAddress(
      module, "GetAddrInfoW");
  winsock.FreeAddrInfoW = (void (CRT_WINAPI*)(void*))GetProcAddress(module, "FreeAddrInfoW");

  if (winsock.WSAStartup == 0 ||
      winsock.WSAGetLastError == 0 ||
      winsock.socket == 0 ||
      winsock.bind == 0 ||
      winsock.listen == 0 ||
      winsock.accept == 0 ||
      winsock.connect == 0 ||
      winsock.send == 0 ||
      winsock.recv == 0 ||
      winsock.sendto == 0 ||
      winsock.recvfrom == 0 ||
      winsock.getsockname == 0 ||
      winsock.setsockopt == 0 ||
      winsock.getsockopt == 0 ||
      winsock.shutdown == 0 ||
      winsock.closesocket == 0 ||
      winsock.ioctlsocket == 0 ||
      winsock.WSADuplicateSocketA == 0 ||
      winsock.WSASocketA == 0 ||
      winsock.select == 0 ||
      winsock.GetAddrInfoW == 0 ||
      winsock.FreeAddrInfoW == 0) {
    return -ENOSYS;
  }
  if (winsock.WSAStartup((WORD)0x0202, data) != 0) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  winsock_initialized = 1;
  return 0;
}

/* Loads RtlGenRandom (advapi32.dll's exported SystemFunction036) once,
 * the same GetProcAddress-based pattern as init_winsock() above -- see
 * path_is_dev_urandom()'s own comment for what this backs and why it's
 * needed at all. */
static long init_rng_source(void) {
  HANDLE module;
  DWORD process_id = GetCurrentProcessId();
  crt_rtl_gen_random_fn function;

  /* A memory-copy fork copies this cache, not the parent's loaded DLLs.
   * Key publication by PID so inherited descriptors and _Fork() also
   * rebind before calling a parent-only (possibly forwarded) address. */
  if (__atomic_load_n(&rng_process_id, __ATOMIC_ACQUIRE) == process_id) {
    return 0;
  }
  module = LoadLibraryA("advapi32.dll");
  if (module == 0) {
    return -ENOSYS;
  }
  function = (crt_rtl_gen_random_fn)GetProcAddress(
      module, "SystemFunction036");
  if (function == 0) {
    return -ENOSYS;
  }
  __atomic_store_n(&rtl_gen_random, function, __ATOMIC_RELAXED);
  __atomic_store_n(&rng_process_id, process_id, __ATOMIC_RELEASE);
  return 0;
}

#if !defined(__aarch64__) && !defined(_M_ARM64) && !defined(__x86_64__) && !defined(_M_X64)
/* Only __crt_sys_fork()'s RtlCloneUserProcess path calls this -- aarch64
 * and x86_64 use the memory-copy fork() instead (see __crt_sys_fork()
 * below), which never calls RtlCloneUserProcess at all. */
static long init_ntdll(void) {
  HANDLE module;

  if (ntdll_initialized) {
    return 0;
  }
  module = LoadLibraryA("ntdll.dll");
  if (module == 0) {
    return fail_last_error();
  }
  ntdll.RtlCloneUserProcess =
      (ULONG (CRT_WINAPI*)(ULONG, void*, void*, HANDLE, struct crt_rtl_user_process_information*))
          GetProcAddress(module, "RtlCloneUserProcess");
  if (ntdll.RtlCloneUserProcess == 0) {
    return -ENOTSUP;
  }
  ntdll_initialized = 1;
  return 0;
}
#endif

static HANDLE get_fd_handle(int fd) {
  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] != CRT_FD_KIND_FILE ||
      fd_table[fd] == 0 ||
      fd_table[fd] == INVALID_HANDLE_VALUE) {
    return INVALID_HANDLE_VALUE;
  }
  return fd_table[fd];
}

/* Public wrapper around get_fd_handle() above -- see its own declaration
 * in include/private/crt_fd_table.h for why this is exposed outside
 * libc at all (the imported libc++ recipe's own _get_osfhandle()-shaped
 * need). INVALID_HANDLE_VALUE maps to 0 here rather than being passed
 * through as-is: callers outside this file have no reason to know that
 * particular sentinel's bit pattern, and 0 already reads as "no real
 * handle" the same way a null HANDLE normally would. */
uintptr_t __crt_windows_fd_get_handle(int fd) {
  HANDLE h = get_fd_handle(fd);
  if (h == INVALID_HANDLE_VALUE) {
    return 0;
  }
  return (uintptr_t)h;
}

/* The reverse of __crt_windows_fd_get_handle(): makes an open kernel HANDLE a CRT descriptor, which then rides
 * everything a descriptor rides: SCM_RIGHTS (DuplicateHandle into the peer), the spawn snapshot, close(),
 * fcntl(FD_CLOEXEC). Ownership moves to the descriptor (close() is CloseHandle). The handle may be of any kind
 * a handle duplication works for: files, events, D3D12 shared resources and fences (Web Tranche 9B). Returns
 * the descriptor, or -1 with errno set (the handle is then still the caller's). */
static int alloc_fd(HANDLE handle);

int __crt_windows_fd_adopt_handle(uintptr_t handle) {
  int fd;

  if (handle == 0 || (HANDLE)handle == INVALID_HANDLE_VALUE) {
    errno = EINVAL;
    return -1;
  }
  fd = alloc_fd((HANDLE)handle);
  if (fd < 0) {
    errno = EMFILE;
    return -1;
  }
  return fd;
}

static SOCKET get_fd_socket(int fd) {
  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] != CRT_FD_KIND_SOCKET) {
    return INVALID_SOCKET;
  }
  return (SOCKET)(uintptr_t)fd_table[fd];
}

static int alloc_fd_slot(HANDLE handle, int kind, unsigned long long counter, int semaphore) {
  int fd;

  init_fd_table();
  crt_spin_lock(&fd_slots_lock);
  for (fd = 3; fd < CRT_FD_TABLE_SIZE; ++fd) {
    if (fd_table[fd] == 0) {
      fd_table[fd] = handle;
      fd_kind[fd] = kind;
      fd_flags[fd] = 0;
      fd_nonblock[fd] = 0;
      fd_socket_seqpacket[fd] = 0;
      fd_seq_peer_pid[fd] = 0;
      fd_pipe_write_only[fd] = 0;
      fd_termios_shadow_valid[fd] = 0;
      if (kind == CRT_FD_KIND_EVENTFD) {
        fd_eventfd_counter[fd] = counter;
        fd_eventfd_semaphore[fd] = (unsigned char)(semaphore != 0);
      }
      crt_spin_unlock(&fd_slots_lock);
      return fd;
    }
  }
  crt_spin_unlock(&fd_slots_lock);
  return -1;
}

static int alloc_fd(HANDLE handle) {
  return alloc_fd_slot(handle, CRT_FD_KIND_FILE, 0, 0);
}

static int alloc_socket_fd(SOCKET socket_handle) {
  /* Not inheritable: a descriptor reaches a child through the fd snapshot (a handle duplicated
   * into it) or not at all. CreateProcess(bInheritHandles=TRUE) would otherwise give every child
   * every socket of its parent, close-on-exec ones included, and a connection's peer end held by
   * a process that never uses it keeps the connection from ever reporting EOF. */
  (void)SetHandleInformation((HANDLE)(uintptr_t)socket_handle, 1 /* HANDLE_FLAG_INHERIT */, 0);
  return alloc_fd_slot((HANDLE)(uintptr_t)socket_handle, CRT_FD_KIND_SOCKET, 0, 0);
}

/* See CRT_FD_KIND_URANDOM's own comment: no real HANDLE/SOCKET backs
 * this fd at all, fd_table[] just needs any nonzero placeholder so the
 * existing "is this slot live" bookkeeping (fd_table[fd] != 0) keeps
 * working unchanged for it. */
static int alloc_urandom_fd(void) {
  return alloc_fd_slot((HANDLE)(uintptr_t)1, CRT_FD_KIND_URANDOM, 0, 0);
}

/* See CRT_FD_KIND_ZERO's own comment. */
static int alloc_zero_fd(void) {
  return alloc_fd_slot((HANDLE)(uintptr_t)1, CRT_FD_KIND_ZERO, 0, 0);
}

/* See CRT_FD_KIND_EVENTFD's own comment: unlike alloc_urandom_fd()/
 * alloc_zero_fd() above, this allocates a real Windows HANDLE (a
 * manual-reset Event, used only as a wait/wake primitive -- never
 * ReadFile()/WriteFile()'d). Returns -1 on either CreateEventA()
 * failure or a full fd table; the caller distinguishes those the same
 * way every other alloc_*_fd() caller in this file already does (a
 * full table is -EMFILE, a real Win32 failure gets its own error via
 * fail_last_error()). */
static int alloc_eventfd_fd(unsigned long long initval, int semaphore) {
  int fd;
  HANDLE event_handle;

  event_handle = CreateEventA(0, 1 /* manual reset */, initval != 0 ? 1 : 0, 0);
  if (event_handle == 0) {
    return -1;
  }
  fd = alloc_fd_slot(event_handle, CRT_FD_KIND_EVENTFD, initval, semaphore);
  if (fd < 0) {
    CloseHandle(event_handle);
  }
  return fd;
}

/* Real eventfd2(2) semantics, backing both libc/src/eventfd.c's portable
 * eventfd() wrapper (see that file's own comment -- this function has
 * the exact name Linux's own real syscall trampoline uses there,
 * __crt_sys_eventfd2(), so that dispatch stays a one-line "which real
 * implementation" choice) and the counter/wait logic __crt_sys_read()/
 * __crt_sys_write() below implement for a CRT_FD_KIND_EVENTFD fd:
 * a real Win32 HANDLE, a 64-bit counter starting at `initval`, EFD_
 * SEMAPHORE toggling read()'s own draining behavior (see there), and
 * EFD_NONBLOCK/EFD_CLOEXEC mapped onto this project's own existing
 * fd_nonblock[]/FD_CLOEXEC machinery -- the same one fcntl(F_SETFL,
 * O_NONBLOCK)/fcntl(F_SETFD, FD_CLOEXEC) already use, so a caller that
 * flips either later via fcntl() on an already-open eventfd (real,
 * legal usage) keeps working exactly like it does for any other fd. */
long __crt_sys_eventfd2(unsigned int initval, int flags) {
  int fd;

  if ((flags & ~(EFD_SEMAPHORE | EFD_CLOEXEC | EFD_NONBLOCK)) != 0) {
    return -EINVAL;
  }
  fd = alloc_eventfd_fd((unsigned long long)initval, (flags & EFD_SEMAPHORE) != 0);
  if (fd < 0) {
    return -EMFILE;
  }
  if ((flags & EFD_NONBLOCK) != 0) {
    fd_nonblock[fd] = 1;
  }
  if ((flags & EFD_CLOEXEC) != 0) {
    fd_flags[fd] |= FD_CLOEXEC;
  }
  return fd;
}

/* Real eventfd(2) read() semantics: requires count >= sizeof(uint64_t)
 * (EINVAL otherwise, matching real Linux); blocks (or EAGAINs, per
 * fd_nonblock[]) while the counter is 0; once nonzero, either drains it
 * to 0 and returns the full value (default mode) or decrements it by
 * exactly 1 and returns 1 (EFD_SEMAPHORE mode). The event's signaled
 * state is kept in lockstep with "counter != 0" -- ResetEvent() the
 * instant a drain/decrement brings it back to 0, SetEvent() whenever a
 * write (see eventfd_do_write() below) makes it nonzero again -- both
 * always done while still holding eventfd_lock, so a waiter that just
 * woke from WaitForSingleObject() and re-takes the lock always sees a
 * counter/event pair that agree with each other. */
static long eventfd_do_read(int fd, void* buf, unsigned long count) {
  unsigned long long value;

  if (count < sizeof(unsigned long long)) {
    return -EINVAL;
  }
  if (buf == 0) {
    return -EFAULT;
  }
  for (;;) {
    crt_spin_lock(&eventfd_lock);
    if (fd_eventfd_counter[fd] != 0) {
      if (fd_eventfd_semaphore[fd]) {
        value = 1;
        fd_eventfd_counter[fd] -= 1;
      } else {
        value = fd_eventfd_counter[fd];
        fd_eventfd_counter[fd] = 0;
      }
      if (fd_eventfd_counter[fd] == 0) {
        ResetEvent(fd_table[fd]);
      }
      crt_spin_unlock(&eventfd_lock);
      memcpy(buf, &value, sizeof(value));
      return (long)sizeof(value);
    }
    crt_spin_unlock(&eventfd_lock);
    if (fd_nonblock[fd]) {
      return -EAGAIN;
    }
    if (WaitForSingleObject(fd_table[fd], CRT_INFINITE) == CRT_WAIT_FAILED) {
      return fail_last_error();
    }
    /* Re-check under the lock rather than trusting the wakeup alone --
     * a manual-reset event wakes every waiter at once, and only one of
     * them (or a completely different thread's own blocking read())
     * actually gets to consume the counter; everyone else loops back
     * around to correctly find it already 0 again and goes back to
     * waiting. */
  }
}

/* Real eventfd(2) write() semantics: requires count >= sizeof(uint64_t)
 * (EINVAL otherwise); adding UINT64_MAX itself is always EINVAL; adding
 * any other value that would push the counter past UINT64_MAX-1 (the
 * real, documented eventfd maximum) blocks (or EAGAINs) until a reader
 * drains enough room. That last case is a deliberately simple, honest
 * simplification: unlike the read-side wait above, a blocked writer
 * here just polls on a short Sleep(1) loop rather than getting its own
 * dedicated wait/wake path, since it requires cumulative write() values
 * within reach of 2^64 to ever actually happen -- no real consumer of
 * this project's own eventfd() does anything close to that. */
static long eventfd_do_write(int fd, const void* buf, unsigned long count) {
  static const unsigned long long max_counter = 0xfffffffffffffffeULL; /* UINT64_MAX - 1 */
  unsigned long long add_value;

  if (count < sizeof(unsigned long long)) {
    return -EINVAL;
  }
  if (buf == 0) {
    return -EFAULT;
  }
  memcpy(&add_value, buf, sizeof(add_value));
  if (add_value == 0xffffffffffffffffULL /* UINT64_MAX */) {
    return -EINVAL;
  }
  for (;;) {
    crt_spin_lock(&eventfd_lock);
    if (fd_eventfd_counter[fd] <= max_counter - add_value) {
      fd_eventfd_counter[fd] += add_value;
      if (add_value != 0) {
        SetEvent(fd_table[fd]);
      }
      crt_spin_unlock(&eventfd_lock);
      return (long)sizeof(add_value);
    }
    crt_spin_unlock(&eventfd_lock);
    if (fd_nonblock[fd]) {
      return -EAGAIN;
    }
    Sleep(1);
  }
}

long __crt_sys_read(int fd, void* buf, unsigned long count) {
  HANDLE handle = get_fd_handle(fd);
  DWORD bytes_read = 0;

  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_EVENTFD) {
    return eventfd_do_read(fd, buf, count);
  }
  if (crt_seq_is_seqpacket(fd)) {
    return crt_seq_recv_buffer(fd, buf, count, 0);
  }
  __crt_windows_demand_commit(buf, count);
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    int result = winsock.recv((SOCKET)(uintptr_t)fd_table[fd], (char*)buf, (int)count, 0);
    return result == SOCKET_ERROR ? -map_wsa_send_recv_error(fd, winsock.WSAGetLastError()) : result;
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_URANDOM) {
    /* See path_is_dev_urandom()'s own comment. RtlGenRandom is an
     * all-or-nothing fill (no short-read concept the way a real device
     * file might have), so a real byte count in, the same count out on
     * success. */
    crt_rtl_gen_random_fn function;
    if (init_rng_source() != 0) {
      return -ENOSYS;
    }
    function = __atomic_load_n(&rtl_gen_random, __ATOMIC_ACQUIRE);
    if (!function(buf, count)) {
      return -EIO;
    }
    return (long)count;
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_ZERO) {
    if (count != 0 && buf == 0) {
      return -EFAULT;
    }
    memset(buf, 0, count);
    return (long)count;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (!ReadFile(handle, buf, (DWORD)count, &bytes_read, 0)) {
    DWORD error = GetLastError();
    if (error == CRT_ERROR_BROKEN_PIPE || error == CRT_ERROR_HANDLE_EOF) {
      return 0;
    }
    /* ERROR_NO_DATA here specifically means "this PIPE_NOWAIT pipe has
     * nothing to read right now" (see CRT_ERROR_NO_DATA's own comment
     * for why this is only reinterpreted this way, not in the general
     * map_windows_error() table) -- but only actually means that for a
     * pipe this project itself put into non-blocking mode; on any
     * other fd, error 232 keeps its ordinary EPIPE mapping via
     * fail_last_error() below. */
    if (error == CRT_ERROR_NO_DATA && fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_nonblock[fd]) {
      return -EAGAIN;
    }
    return fail_last_error();
  }
  return (long)bytes_read;
}

long __crt_sys_write(int fd, const void* buf, unsigned long count) {
  HANDLE handle = get_fd_handle(fd);
  DWORD written = 0;

  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_EVENTFD) {
    return eventfd_do_write(fd, buf, count);
  }
  if (crt_seq_is_seqpacket(fd)) {
    return crt_seq_send_buffer(fd, buf, count, 0);
  }
  __crt_windows_demand_commit(buf, count);
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    int result = winsock.send((SOCKET)(uintptr_t)fd_table[fd], (const char*)buf, (int)count, 0);
    return result == SOCKET_ERROR ? -map_wsa_send_recv_error(fd, winsock.WSAGetLastError()) : result;
  }
  /* Real /dev/zero discards writes, same as /dev/null -- there is nothing
   * to actually write to. */
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_ZERO) {
    return (long)count;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && (fd_flags[fd] & O_APPEND) != 0 &&
      !SetFilePointerEx(handle, 0, 0, FILE_END)) {
    return fail_last_error();
  }
  if (!WriteFile(handle, buf, (DWORD)count, &written, 0)) {
    return fail_last_error();
  }
  /* A PIPE_NOWAIT pipe with a full buffer doesn't fail WriteFile() at
   * all -- it "succeeds" with 0 bytes written (a documented Win32
   * quirk), which would otherwise be misread as a real empty write.
   * Only reinterpreted as EAGAIN when this project itself put the pipe
   * into non-blocking mode (fd_nonblock[]) and the caller actually
   * asked to write something (count > 0) -- a genuine zero-length
   * write request still correctly returns 0. */
  if (written == 0 && count > 0 && fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_nonblock[fd]) {
    return -EAGAIN;
  }
  return (long)written;
}

long __crt_sys_pread(int fd, void* buf, unsigned long count, long long offset) {
  HANDLE handle = get_fd_handle(fd);
  OVERLAPPED overlapped;
  DWORD bytes_read = 0;
  long long position = 0;
  BOOL have_position;

  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    return -ESPIPE;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (offset < 0) {
    return -EINVAL;
  }
  memset(&overlapped, 0, sizeof(overlapped));
  overlapped.Offset = (DWORD)((uint64_t)offset & 0xffffffffU);
  overlapped.OffsetHigh = (DWORD)(((uint64_t)offset >> 32) & 0xffffffffU);
  __crt_windows_demand_commit(buf, count);
  /* An OVERLAPPED transfer on a synchronous handle moves the file pointer; POSIX pread must not. */
  have_position = SetFilePointerEx(handle, 0, &position, FILE_CURRENT);
  if (!ReadFile(handle, buf, (DWORD)count, &bytes_read, &overlapped)) {
    DWORD error = GetLastError();
    if (have_position) SetFilePointerEx(handle, position, 0, FILE_BEGIN);
    if (error == CRT_ERROR_HANDLE_EOF) {
      return 0;
    }
    SetLastError(error);
    return fail_last_error();
  }
  if (have_position) SetFilePointerEx(handle, position, 0, FILE_BEGIN);
  return (long)bytes_read;
}

long __crt_sys_pwrite(int fd, const void* buf, unsigned long count, long long offset) {
  HANDLE handle = get_fd_handle(fd);
  OVERLAPPED overlapped;
  DWORD written = 0;
  long long position = 0;
  BOOL have_position;

  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    return -ESPIPE;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (offset < 0) {
    return -EINVAL;
  }
  memset(&overlapped, 0, sizeof(overlapped));
  overlapped.Offset = (DWORD)((uint64_t)offset & 0xffffffffU);
  overlapped.OffsetHigh = (DWORD)(((uint64_t)offset >> 32) & 0xffffffffU);
  __crt_windows_demand_commit(buf, count);
  have_position = SetFilePointerEx(handle, 0, &position, FILE_CURRENT);
  if (!WriteFile(handle, buf, (DWORD)count, &written, &overlapped)) {
    DWORD error = GetLastError();
    if (have_position) SetFilePointerEx(handle, position, 0, FILE_BEGIN);
    SetLastError(error);
    return fail_last_error();
  }
  if (have_position) SetFilePointerEx(handle, position, 0, FILE_BEGIN);
  return (long)written;
}

static long windows_lock_start(HANDLE handle, const struct flock* lock, long long* start) {
  long long current = 0;
  long long end = 0;

  if (lock->l_whence == SEEK_SET) {
    *start = lock->l_start;
  } else if (lock->l_whence == SEEK_CUR) {
    if (!SetFilePointerEx(handle, 0, &current, FILE_CURRENT)) {
      return fail_last_error();
    }
    *start = current + lock->l_start;
  } else if (lock->l_whence == SEEK_END) {
    if (!SetFilePointerEx(handle, 0, &end, FILE_END)) {
      return fail_last_error();
    }
    *start = end + lock->l_start;
  } else {
    return -EINVAL;
  }
  if (*start < 0 || lock->l_len < 0) {
    return -EINVAL;
  }
  return 0;
}

/* ---- POSIX record locks (fcntl F_GETLK/F_SETLK/F_SETLKW) over LockFileEx ----
 *
 * Windows byte-range locks differ from POSIX ones in ways that break the first real consumer, SQLite's
 * unix VFS (the cookie database, local storage, IndexedDB of the WebKit CRT port: "database is locked"):
 *  - a lock is owned by a handle, POSIX locks by the process (SQLite takes one with one descriptor and
 *    releases it with another);
 *  - a region can only be unlocked exactly as it was locked, POSIX allows unlocking part of a lock or a
 *    span that covers several (SQLite unlocks PENDING+RESERVED, which it locked as two bytes);
 *  - an existing lock cannot be converted (shared <-> exclusive) by locking again, POSIX converts.
 * The table below keeps the process's view: per file (volume serial + file index) the exact set of
 * ranges physically locked through one owner handle. Every operation is done on that view: overlapped
 * ranges are unlocked physically, split, and the pieces locked again, then the requested range is locked.
 * Not atomic against other processes (the conversion window), which SQLite's own protocol tolerates.
 * Closing the owner handle ends the file's entry and Windows releases its locks, as POSIX close() does. */
#define CRT_RLOCK_FILES 32
#define CRT_RLOCK_RANGES 64
#define CRT_RLOCK_INFINITE 0xffffffffffffffffULL

struct crt_rlock_range {
  unsigned long long start;
  unsigned long long end; /* exclusive; CRT_RLOCK_INFINITE: to the end of the file and beyond */
  int type;               /* F_RDLCK or F_WRLCK */
};

struct crt_rlock_file {
  int used;
  DWORD volume;
  DWORD index_high;
  DWORD index_low;
  HANDLE owner;
  int count;
  struct crt_rlock_range ranges[CRT_RLOCK_RANGES];
};

static struct crt_rlock_file rlock_files[CRT_RLOCK_FILES];
static volatile long rlock_guard;

static void rlock_acquire(void) {
  while (__atomic_exchange_n(&rlock_guard, 1, __ATOMIC_ACQUIRE) != 0) {
    Sleep(0);
  }
}

static void rlock_release(void) {
  __atomic_store_n(&rlock_guard, 0, __ATOMIC_RELEASE);
}

static unsigned long long rlock_length(unsigned long long start, unsigned long long end) {
  return end == CRT_RLOCK_INFINITE ? CRT_RLOCK_INFINITE - start : end - start;
}

static int rlock_phys_lock(HANDLE handle, unsigned long long start, unsigned long long end, int type, int wait) {
  OVERLAPPED overlapped;
  unsigned long long length = rlock_length(start, end);
  DWORD flags = 0;

  memset(&overlapped, 0, sizeof(overlapped));
  overlapped.Offset = (DWORD)(start & 0xffffffffU);
  overlapped.OffsetHigh = (DWORD)(start >> 32);
  if (type == F_WRLCK) {
    flags |= LOCKFILE_EXCLUSIVE_LOCK;
  }
  if (!wait) {
    flags |= LOCKFILE_FAIL_IMMEDIATELY;
  }
  return LockFileEx(handle, flags, 0, (DWORD)(length & 0xffffffffU), (DWORD)(length >> 32), &overlapped) != 0;
}

static void rlock_phys_unlock(HANDLE handle, unsigned long long start, unsigned long long end) {
  OVERLAPPED overlapped;
  unsigned long long length = rlock_length(start, end);

  memset(&overlapped, 0, sizeof(overlapped));
  overlapped.Offset = (DWORD)(start & 0xffffffffU);
  overlapped.OffsetHigh = (DWORD)(start >> 32);
  (void)UnlockFileEx(handle, 0, (DWORD)(length & 0xffffffffU), (DWORD)(length >> 32), &overlapped);
}

static struct crt_rlock_file* rlock_find(HANDLE handle, int create) {
  struct crt_by_handle_file_information info;
  int i;
  int free_slot = -1;

  if (!GetFileInformationByHandle(handle, &info)) {
    return 0;
  }
  for (i = 0; i < CRT_RLOCK_FILES; ++i) {
    if (rlock_files[i].used) {
      if (rlock_files[i].volume == info.volume_serial_number && rlock_files[i].index_high == info.file_index_high &&
          rlock_files[i].index_low == info.file_index_low) {
        return &rlock_files[i];
      }
    } else if (free_slot < 0) {
      free_slot = i;
    }
  }
  if (!create || free_slot < 0) {
    return 0;
  }
  memset(&rlock_files[free_slot], 0, sizeof(rlock_files[free_slot]));
  rlock_files[free_slot].used = 1;
  rlock_files[free_slot].volume = info.volume_serial_number;
  rlock_files[free_slot].index_high = info.file_index_high;
  rlock_files[free_slot].index_low = info.file_index_low;
  rlock_files[free_slot].owner = handle;
  return &rlock_files[free_slot];
}

static void rlock_remove_at(struct crt_rlock_file* file, int index) {
  memmove(&file->ranges[index], &file->ranges[index + 1],
          (size_t)(file->count - index - 1) * sizeof(file->ranges[0]));
  --file->count;
}

/* Unlocks [start, end) in the file's view: every overlapped range is unlocked physically and the parts
 * outside [start, end) are locked again as separate ranges. Returns 0, or -ENOLCK when the table is full. */
static long rlock_clear(struct crt_rlock_file* file, unsigned long long start, unsigned long long end) {
  int i = 0;

  while (i < file->count) {
    struct crt_rlock_range range = file->ranges[i];

    if (range.end <= start || range.start >= end) {
      ++i;
      continue;
    }
    rlock_phys_unlock(file->owner, range.start, range.end);
    rlock_remove_at(file, i);
    if (range.start < start) {
      if (file->count >= CRT_RLOCK_RANGES) {
        return -ENOLCK;
      }
      if (rlock_phys_lock(file->owner, range.start, start, range.type, 0)) {
        file->ranges[file->count].start = range.start;
        file->ranges[file->count].end = start;
        file->ranges[file->count].type = range.type;
        ++file->count;
      }
    }
    if (range.end > end) {
      if (file->count >= CRT_RLOCK_RANGES) {
        return -ENOLCK;
      }
      if (rlock_phys_lock(file->owner, end, range.end, range.type, 0)) {
        file->ranges[file->count].start = end;
        file->ranges[file->count].end = range.end;
        file->ranges[file->count].type = range.type;
        ++file->count;
      }
    }
    i = 0; /* the array was edited: look again from the start */
  }
  return 0;
}

/* The file's descriptor closed (or the process is leaving): Windows released its locks with the handle. */
static void rlock_forget_handle(HANDLE handle) {
  int i;

  rlock_acquire();
  for (i = 0; i < CRT_RLOCK_FILES; ++i) {
    if (rlock_files[i].used && rlock_files[i].owner == handle) {
      rlock_files[i].used = 0;
      rlock_files[i].count = 0;
    }
  }
  rlock_release();
}

static long rlock_set(HANDLE handle, int type, unsigned long long start, unsigned long long end, int wait) {
  struct crt_rlock_file* file;
  struct crt_rlock_range saved[CRT_RLOCK_RANGES];
  int saved_count;
  long result;
  int i;

  for (;;) {
    rlock_acquire();
    file = rlock_find(handle, type != F_UNLCK);
    if (file == 0) {
      rlock_release();
      return type == F_UNLCK ? 0 : -ENOLCK;
    }
    if (type == F_UNLCK) {
      result = rlock_clear(file, start, end);
      rlock_release();
      return result;
    }
    saved_count = file->count;
    memcpy(saved, file->ranges, (size_t)saved_count * sizeof(saved[0]));
    result = rlock_clear(file, start, end);
    if (result == 0 && file->count >= CRT_RLOCK_RANGES) {
      result = -ENOLCK;
    }
    if (result == 0) {
      if (rlock_phys_lock(file->owner, start, end, type, 0)) {
        file->ranges[file->count].start = start;
        file->ranges[file->count].end = end;
        file->ranges[file->count].type = type;
        ++file->count;
        rlock_release();
        return 0;
      }
      result = -EAGAIN;
    }
    /* Put back what the conversion took away: the parts of the old ranges inside [start, end). */
    for (i = 0; i < saved_count; ++i) {
      unsigned long long lo = saved[i].start > start ? saved[i].start : start;
      unsigned long long hi = saved[i].end < end ? saved[i].end : end;

      if (lo < hi && file->count < CRT_RLOCK_RANGES && rlock_phys_lock(file->owner, lo, hi, saved[i].type, 0)) {
        file->ranges[file->count].start = lo;
        file->ranges[file->count].end = hi;
        file->ranges[file->count].type = saved[i].type;
        ++file->count;
      }
    }
    rlock_release();
    if (result == -EAGAIN && wait) {
      Sleep(5); /* F_SETLKW: poll, the way a blocked LockFileEx would not let a signal in either */
      continue;
    }
    return result;
  }
}

/* F_GETLK: is [start, end) locked by someone else? Our own ranges never conflict with us. */
static int rlock_conflicts(HANDLE handle, int type, unsigned long long start, unsigned long long end) {
  struct crt_rlock_file* file;
  unsigned long long cursor = start;
  int conflict = 0;
  int i;

  rlock_acquire();
  file = rlock_find(handle, 0);
  while (cursor < end && !conflict) {
    unsigned long long gap_end = end;
    int covered = 0;

    if (file != 0) {
      for (i = 0; i < file->count; ++i) {
        if (file->ranges[i].start <= cursor && file->ranges[i].end > cursor) {
          cursor = file->ranges[i].end;
          covered = 1;
          break;
        }
        if (file->ranges[i].start > cursor && file->ranges[i].start < gap_end) {
          gap_end = file->ranges[i].start;
        }
      }
    }
    if (covered) {
      continue;
    }
    if (rlock_phys_lock(handle, cursor, gap_end, type, 0)) {
      rlock_phys_unlock(handle, cursor, gap_end);
    } else {
      conflict = 1;
    }
    cursor = gap_end;
  }
  rlock_release();
  return conflict;
}

long __crt_sys_fcntl(int fd, int cmd, void* arg) {
  HANDLE handle = get_fd_handle(fd);
  struct flock* lock = (struct flock*)arg;
  unsigned long long end;
  long long start;
  long result;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (lock == 0) {
    return -EINVAL;
  }
  result = windows_lock_start(handle, lock, &start);
  if (result < 0) {
    return result;
  }
  end = lock->l_len == 0 ? CRT_RLOCK_INFINITE : (unsigned long long)start + (unsigned long long)lock->l_len;

  if (cmd == F_GETLK) {
    if (lock->l_type != F_RDLCK && lock->l_type != F_WRLCK) {
      return -EINVAL;
    }
    if (rlock_conflicts(handle, lock->l_type, (unsigned long long)start, end)) {
      lock->l_type = F_WRLCK;
    } else {
      lock->l_type = F_UNLCK;
    }
    lock->l_pid = 0;
    return 0;
  }
  if (cmd == F_SETLK || cmd == F_SETLKW) {
    if (lock->l_type != F_UNLCK && lock->l_type != F_RDLCK && lock->l_type != F_WRLCK) {
      return -EINVAL;
    }
    return rlock_set(handle, lock->l_type, (unsigned long long)start, end, cmd == F_SETLKW);
  }
  return -EINVAL;
}

long __crt_sys_open(const char* path, int flags, unsigned int mode) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD access = 0;
  DWORD disposition = OPEN_EXISTING;
  DWORD file_flags = FILE_ATTRIBUTE_NORMAL;
  DWORD attrs;
  HANDLE handle;
  int fd;

  (void)mode;
  if ((flags & O_RDWR) == O_RDWR) {
    access = GENERIC_READ | GENERIC_WRITE;
  } else if (flags & O_WRONLY) {
    access = GENERIC_WRITE;
  } else {
    access = GENERIC_READ;
  }

  if ((flags & O_CREAT) && (flags & O_EXCL)) {
    disposition = CREATE_NEW;
  } else if ((flags & O_CREAT) && (flags & O_TRUNC)) {
    disposition = CREATE_ALWAYS;
  } else if (flags & O_CREAT) {
    disposition = OPEN_ALWAYS;
  } else {
    disposition = OPEN_EXISTING;
  }

  attrs = GetFileAttributesA(host_path);
  if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    file_flags = FILE_FLAG_BACKUP_SEMANTICS;
  }

  if ((flags & O_CREAT) != 0) {
    /* Delete-pending/handle-timing retry (see windows_is_delete_race_error()'s
     * own comment above fail_last_error()): a create/overwrite at this exact
     * path can race a just-issued DeleteFileA/CreateFileA(CREATE_ALWAYS) on
     * the same file from another still-open handle. Only worth retrying for
     * O_CREAT opens (CREATE_ALWAYS/CREATE_NEW/OPEN_ALWAYS above) -- a plain
     * OPEN_EXISTING read has no create step to race in the first place. */
    int attempt;

    handle = INVALID_HANDLE_VALUE;
    for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
      handle = CreateFileA(host_path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           0, disposition, file_flags, 0);
      if (handle != INVALID_HANDLE_VALUE || !windows_is_delete_race_error(GetLastError())) {
        break;
      }
      Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
    }
  } else {
    handle = CreateFileA(host_path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         0, disposition, file_flags, 0);
  }
  if (handle == INVALID_HANDLE_VALUE && path_is_dev_tty(path)) {
    if ((access & GENERIC_WRITE) != 0 && (access & GENERIC_READ) == 0) {
      handle = CreateFileA("CONOUT$", access, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    } else {
      handle = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, 0);
      if (handle == INVALID_HANDLE_VALUE) {
        handle = CreateFileA("CONIN$", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
      }
    }
  }
  if (handle == INVALID_HANDLE_VALUE && path_is_dev_urandom(path)) {
    if (init_rng_source() != 0) {
      return -ENOSYS;
    }
    fd = alloc_urandom_fd();
    return fd < 0 ? -EMFILE : fd;
  }
  if (handle == INVALID_HANDLE_VALUE && path_is_dev_zero(path)) {
    fd = alloc_zero_fd();
    return fd < 0 ? -EMFILE : fd;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return fail_last_error();
  }

  fd = alloc_fd(handle);
  if (fd < 0) {
    CloseHandle(handle);
    return -EMFILE;
  }
  if ((flags & O_APPEND) != 0) {
    fd_flags[fd] |= O_APPEND;
  }
  return fd;
}

/* Whether `handle` is the only handle to its object in the whole system (NtQueryObject's
 * HandleCount). A Windows AF_UNIX stream socket discards what its peer has not read yet when its
 * last handle is closed without a prior shutdown(): a program that sends a reply and exits (every
 * child of a spawner) lost it ("connection reset" at the peer). Linux delivers it, so the last
 * close of a socket is made graceful; a handle some other process or descriptor still holds is
 * closed plainly, since a shutdown would end the connection for its holder. */
static int crt_socket_is_sole_handle(HANDLE handle) {
  typedef long(CRT_WINAPI * query_object_t)(HANDLE, int, void*, unsigned long, unsigned long*);
  static query_object_t query;
  static int resolved;
  unsigned long info[16];
  unsigned long returned = 0;

  if (!resolved) {
    HANDLE ntdll = LoadLibraryA("ntdll.dll");

    query = ntdll != 0 ? (query_object_t)GetProcAddress(ntdll, "NtQueryObject") : 0;
    resolved = 1;
  }
  if (query == 0) {
    return 0;
  }
  memset(info, 0, sizeof(info));
  if (query(handle, 0 /* ObjectBasicInformation */, info, 56 /* its exact size */, &returned) < 0) {
    return 0;
  }
  return info[2] == 1; /* Attributes, GrantedAccess, HandleCount */
}

static void crt_socket_graceful_if_last(SOCKET s) {
  if (winsock.shutdown != 0 && crt_socket_is_sole_handle((HANDLE)(uintptr_t)s)) {
    (void)winsock.shutdown(s, 1 /* SD_SEND */);
  }
}

static void rlock_forget_handle(HANDLE handle);
static long close_fd_slot_locked(int fd) {
  HANDLE handle;

  crt_debug_spawn_trace("close_fd", (unsigned long long)(unsigned int)fd);
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    SOCKET socket_handle = (SOCKET)(uintptr_t)fd_table[fd];
    crt_seq_forget(fd);
    fd_table[fd] = 0;
    fd_kind[fd] = CRT_FD_KIND_NONE;
    fd_flags[fd] = 0;
    crt_socket_graceful_if_last(socket_handle);
    return winsock.closesocket(socket_handle) == SOCKET_ERROR
               ? -map_wsa_error(winsock.WSAGetLastError())
               : 0;
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE &&
      (fd_kind[fd] == CRT_FD_KIND_URANDOM || fd_kind[fd] == CRT_FD_KIND_ZERO)) {
    fd_table[fd] = 0;
    fd_kind[fd] = CRT_FD_KIND_NONE;
    fd_flags[fd] = 0;
    return 0;
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_EVENTFD) {
    /* Unlike URANDOM/ZERO above, this fd kind DOES have a real HANDLE
     * (the Event object, see CRT_FD_KIND_EVENTFD's own comment) that
     * needs a real CloseHandle() -- get_fd_handle() below won't return
     * it (it only ever returns CRT_FD_KIND_FILE handles), so this stays
     * its own branch rather than falling through to the generic path. */
    HANDLE event_handle = fd_table[fd];

    crt_spin_lock(&eventfd_lock);
    fd_table[fd] = 0;
    fd_kind[fd] = CRT_FD_KIND_NONE;
    fd_flags[fd] = 0;
    fd_eventfd_counter[fd] = 0;
    fd_eventfd_semaphore[fd] = 0;
    crt_spin_unlock(&eventfd_lock);
    if (event_handle != 0 && event_handle != INVALID_HANDLE_VALUE) {
      CloseHandle(event_handle);
    }
    return 0;
  }
  handle = get_fd_handle(fd);
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  /* fd 0/1/2 used to skip CloseHandle() entirely here (return before
   * reaching it) whenever fd was 0-2, presumably out of caution about
   * releasing the process's real original console std handle. That
   * protected the wrong thing: fd_table[fd] holds whatever handle
   * *currently* occupies the slot, which after any redirect/dup2/pipe is
   * no longer the original std handle at all -- it's exactly as closeable
   * as any other fd's handle, and by the time close() targets fd 0-2
   * explicitly (e.g. mksh's own `XPCLOSE`, used after forking/spawning the
   * last stage of a pipeline to drop the parent's now-unneeded copy of the
   * pipe's read end from fd 0) that is always the case, not the original
   * handle. Unconditionally no-opping the real release left that handle
   * open with no fd pointing at it -- a real, measurable Windows handle
   * leak: exactly +1 real handle (via GetProcessHandleCount()) per
   * `cmd1 | cmd2` pipeline executed, confirmed with a minimal repro
   * (`while ...; do echo hi | sed ... >/dev/null; done`) and root-caused
   * to this exact skip, not to `make -jN` concurrency as first suspected
   * (see HISTORY.md's 2026-09-10 entries). Eventually exhausts this
   * project's own small CRT_FD_TABLE_SIZE and surfaces as a misleading
   * "can't fork - try again"/EMFILE-style failure deep into a
   * pipeline-heavy autoconf `configure` run.
   *
   * Still protect the one case that *is* real: fd 0-2 genuinely still
   * holding the original, never-redirected std handle (nothing in this
   * PAL ever calls SetStdHandle(), so GetStdHandle() keeps returning that
   * original value regardless of what fd_table[]/dup2()/pipe() have done
   * to the fd *number* -- an exact, live equality check, not a fd-number
   * proxy for it). Closing that one for real broke a real, reproduced
   * case (a `crt-c++.cmd`-driven libcxxabi compile started failing
   * outright once the blanket skip above was simply removed). */
  if ((fd == 0 && handle == GetStdHandle(STD_INPUT_HANDLE)) ||
      (fd == 1 && handle == GetStdHandle(STD_OUTPUT_HANDLE)) ||
      (fd == 2 && handle == GetStdHandle(STD_ERROR_HANDLE))) {
    fd_table[fd] = 0;
    fd_kind[fd] = CRT_FD_KIND_NONE;
    fd_flags[fd] = 0;
    return 0;
  }
  fd_table[fd] = 0;
  fd_kind[fd] = CRT_FD_KIND_NONE;
  fd_flags[fd] = 0;
  rlock_forget_handle(handle);
  if (!CloseHandle(handle)) {
    return fail_last_error();
  }
  return 0;
}

static long close_fd_slot(int fd) {
  long result;

  init_fd_table();
  crt_spin_lock(&fd_slots_lock);
  result = close_fd_slot_locked(fd);
  crt_spin_unlock(&fd_slots_lock);
  return result;
}

long __crt_sys_close(int fd) {
  return close_fd_slot(fd);
}

long long __crt_sys_lseek(int fd, long long offset, int whence) {
  HANDLE handle = get_fd_handle(fd);
  DWORD method;
  long long new_position = 0;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  // Anonymous pipes and sockets aren't seekable, but this project's fd
  // table classifies pipes as plain CRT_FD_KIND_FILE (see crt_fd_table.h)
  // -- there is no fd-table-level way to tell a pipe from a real file
  // apart from asking Windows directly. Without this check,
  // SetFilePointerEx() below does not reliably fail the way POSIX
  // lseek(2) is required to for a non-seekable fd (ESPIPE): observed
  // concretely via toybox grep's "only run binary-file sniffing on
  // lseekable fds" check (`!lseek(fd, 0, SEEK_CUR)`, grep.c) -- reading
  // piped stdin, that peek-and-rewind silently succeeded on Windows
  // instead of being skipped, consuming the pipe's data during the
  // peek with no way to give it back, so every line of real input was
  // gone by the time the actual read loop started (grep matched
  // nothing, on any pattern, only when piped -- reading the same
  // content from a real file worked correctly).
  if (GetFileType(handle) == FILE_TYPE_PIPE) {
    return -ESPIPE;
  }

  if (whence == SEEK_SET) {
    method = FILE_BEGIN;
  } else if (whence == SEEK_CUR) {
    method = FILE_CURRENT;
  } else if (whence == SEEK_END) {
    method = FILE_END;
  } else {
    return -EINVAL;
  }

  if (!SetFilePointerEx(handle, offset, &new_position, method)) {
    return fail_last_error();
  }
  return new_position;
}

long __crt_sys_ftruncate(int fd, long long length) {
  HANDLE handle = get_fd_handle(fd);
  long long saved_position = 0;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (length < 0) {
    return -EINVAL;
  }
  if (!SetFilePointerEx(handle, 0, &saved_position, FILE_CURRENT)) {
    return fail_last_error();
  }
  if (!SetFilePointerEx(handle, length, 0, FILE_BEGIN)) {
    return fail_last_error();
  }
  if (!SetEndOfFile(handle)) {
    (void)SetFilePointerEx(handle, saved_position, 0, FILE_BEGIN);
    return fail_last_error();
  }
  if (!SetFilePointerEx(handle, saved_position, 0, FILE_BEGIN)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_fsync(int fd) {
  HANDLE handle = get_fd_handle(fd);

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (!FlushFileBuffers(handle)) {
    return fail_last_error();
  }
  return 0;
}

static void windows_statfs_fill_generic(struct statfs* buf) {
  memset(buf, 0, sizeof(*buf));
  buf->f_bsize = 4096;
  buf->f_frsize = 4096;
  buf->f_namelen = 255;
}

static const char* windows_root_for_path(const char* path, char root[8]) {
  if (path != 0 && ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
      path[1] == ':' && (path[2] == '\\' || path[2] == '/')) {
    root[0] = path[0];
    root[1] = ':';
    root[2] = '\\';
    root[3] = 0;
    return root;
  }
  return 0;
}

long __crt_sys_statfs(const char* path, struct statfs* buf) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD attrs;
  char absolute[4096];
  char root[8];
  const char* query_root;
  unsigned long long available = 0;
  unsigned long long total = 0;
  unsigned long long free_bytes = 0;

  if (path == 0 || buf == 0) {
    return -EINVAL;
  }
  attrs = GetFileAttributesA(host_path);
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    return fail_last_error();
  }
  windows_statfs_fill_generic(buf);
  if (GetFullPathNameA(host_path, (DWORD)sizeof(absolute), absolute, 0) == 0) {
    return 0;
  }
  query_root = windows_root_for_path(absolute, root);
  if (query_root != 0 && GetDiskFreeSpaceExA(query_root, &available, &total, &free_bytes)) {
    buf->f_blocks = total / buf->f_frsize;
    buf->f_bfree = free_bytes / buf->f_frsize;
    buf->f_bavail = available / buf->f_frsize;
  }
  return 0;
}

long __crt_sys_fstatfs(int fd, struct statfs* buf) {
  if (buf == 0) {
    return -EINVAL;
  }
  if (get_fd_handle(fd) == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  windows_statfs_fill_generic(buf);
  return 0;
}

static void timeval_pair_to_filetime_pair(
    const struct timeval times[2],
    struct crt_filetime out[2]) {
  if (times == 0) {
    GetSystemTimeAsFileTime(&out[0]);
    out[1] = out[0];
    return;
  }
  time_to_filetime(times[0].tv_sec, times[0].tv_usec, &out[0]);
  time_to_filetime(times[1].tv_sec, times[1].tv_usec, &out[1]);
}

long __crt_sys_utimes(const char* path, const struct timeval times[2]) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  HANDLE handle;
  struct crt_filetime ft[2];

  if (path == 0) {
    return -EINVAL;
  }
  if (times != 0 &&
      (times[0].tv_usec < 0 || times[0].tv_usec >= 1000000L ||
       times[1].tv_usec < 0 || times[1].tv_usec >= 1000000L)) {
    return -EINVAL;
  }
  handle = CreateFileA(host_path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE |
                       FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0);
  if (handle == INVALID_HANDLE_VALUE) {
    return fail_last_error();
  }
  timeval_pair_to_filetime_pair(times, ft);
  if (!SetFileTime(handle, 0, &ft[0], &ft[1])) {
    long result = fail_last_error();
    CloseHandle(handle);
    return result;
  }
  CloseHandle(handle);
  return 0;
}

long __crt_sys_futimes(int fd, const struct timeval times[2]) {
  HANDLE handle = get_fd_handle(fd);
  struct crt_filetime ft[2];

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (times != 0 &&
      (times[0].tv_usec < 0 || times[0].tv_usec >= 1000000L ||
       times[1].tv_usec < 0 || times[1].tv_usec >= 1000000L)) {
    return -EINVAL;
  }
  timeval_pair_to_filetime_pair(times, ft);
  return SetFileTime(handle, 0, &ft[0], &ft[1]) ? 0 : fail_last_error();
}

long __crt_sys_access(const char* path, int mode) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD attrs;

  if (path_is_dev_null(path) || path_is_dev_zero(path)) {
    return 0;
  }
  attrs = GetFileAttributesA(host_path);
  /* Bionic/POSIX X_OK means search for an existing directory. Match it
   * before the executable-only .exe fallback: a missing path must not
   * become a directory alias merely because name.exe is a directory. */
  if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    return 0;
  }
  if (attrs == INVALID_FILE_ATTRIBUTES && (mode & X_OK) != 0) {
    char with_exe[4096];
    const char* fallback = windows_exe_suffix_fallback(host_path, with_exe, sizeof(with_exe));

    if (fallback != 0) {
      host_path = fallback;
      attrs = GetFileAttributesA(host_path);
    }
  }
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    return fail_last_error();
  }
  if ((mode & W_OK) != 0 &&
      (attrs & FILE_ATTRIBUTE_READONLY) != 0 &&
      (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
    return -EACCES;
  }
  if ((mode & X_OK) != 0 && !windows_path_is_executable_file(host_path, attrs)) {
    return -EACCES;
  }
  return 0;
}

long __crt_sys_mkdir(const char* path, unsigned int mode) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  (void)mode;
  if (!CreateDirectoryA(host_path, 0)) {
    DWORD error = GetLastError();

    /* CreateDirectoryA("C:\\") reports ERROR_ACCESS_DENIED rather than
     * ERROR_ALREADY_EXISTS for an existing drive root. The same result can
     * occur for another existing directory whose parent ACL does not grant
     * create-child access, even though GetFileAttributesA() can still prove
     * that the requested directory itself already exists. POSIX mkdir()
     * must report EEXIST in that case. This matters in particular for
     * `mkdir -p /c/...`: the POSIX-drive spelling is translated above to
     * "C:\\...", and Toybox deliberately calls mkdir() for each component,
     * starting with the drive root. Preserve genuine access failures by
     * applying this correction only when the exact path is an existing
     * directory. */
    if (error == CRT_WIN_ERROR_ACCESS_DENIED) {
      DWORD attrs = GetFileAttributesA(host_path);

      if (attrs != INVALID_FILE_ATTRIBUTES &&
          (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return -EEXIST;
      }
    }
    SetLastError(error);
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_rmdir(const char* path) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);

  if (!RemoveDirectoryA(host_path)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_chdir(const char* path) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);

  if (!SetCurrentDirectoryA(host_path)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_fchdir(int fd) {
  (void)fd;
  return -ENOTSUP;
}

long __crt_sys_chmod(const char* path, unsigned int mode) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD attrs = GetFileAttributesA(host_path);

  if (attrs == INVALID_FILE_ATTRIBUTES) {
    return fail_last_error();
  }
  if ((mode & (S_IWUSR | S_IWGRP | S_IWOTH)) != 0) {
    attrs &= ~FILE_ATTRIBUTE_READONLY;
  } else {
    attrs |= FILE_ATTRIBUTE_READONLY;
  }
  if (!SetFileAttributesA(host_path, attrs)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_fchmod(int fd, unsigned int mode) {
  HANDLE handle = get_fd_handle(fd);
  (void)mode;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  return 0;
}

long __crt_sys_getcwd(char* buf, unsigned long size) {
  char host_cwd[4096];
  const char* root = windows_rootfs();
  DWORD result = GetCurrentDirectoryA((DWORD)sizeof(host_cwd), host_cwd);
  size_t root_len;
  size_t out = 0;
  size_t in;

  if (result == 0) {
    return fail_last_error();
  }
  if (result >= (DWORD)sizeof(host_cwd)) {
    return -ERANGE;
  }
  if (root != 0 && windows_path_prefix_equal(host_cwd, root)) {
    root_len = strlen(root);
    while (root_len > 0 && (root[root_len - 1] == '/' || root[root_len - 1] == '\\')) {
      --root_len;
    }
    in = root_len;
    while (host_cwd[in] == '/' || host_cwd[in] == '\\') {
      ++in;
    }
    if (size < 2) {
      return -ERANGE;
    }
    buf[out++] = '/';
    while (host_cwd[in] != 0) {
      if (out + 1 >= size) {
        return -ERANGE;
      }
      buf[out++] = host_cwd[in] == '\\' ? '/' : host_cwd[in];
      ++in;
    }
    if (out > 1 && buf[out - 1] == '/') {
      --out;
    }
    buf[out] = 0;
    return (long)out;
  }
  if (result >= (DWORD)size) {
    return -ERANGE;
  }
  memcpy(buf, host_cwd, (size_t)result + 1);
  return (long)result;
}

/* Random/zero devices own no native HANDLE. Copy the descriptor state, never
 * DuplicateHandle/CloseHandle the nonzero slot placeholder. These devices have
 * no offset or per-open backing resource whose lifetime needs a new owner. */
static int fd_is_virtual_device(int fd) {
  return fd >= 0 && fd < CRT_FD_TABLE_SIZE &&
         (fd_kind[fd] == CRT_FD_KIND_URANDOM || fd_kind[fd] == CRT_FD_KIND_ZERO);
}

static void copy_virtual_device_fd(int oldfd, int newfd) {
  fd_table[newfd] = (HANDLE)(uintptr_t)1;
  fd_kind[newfd] = fd_kind[oldfd];
  fd_flags[newfd] = fd_flags[oldfd] & ~FD_CLOEXEC;
  fd_nonblock[newfd] = fd_nonblock[oldfd];
  fd_socket_seqpacket[newfd] = 0;
  fd_seq_peer_pid[newfd] = 0;
  fd_pipe_write_only[newfd] = 0;
  fd_termios_shadow_valid[newfd] = 0;
}

long __crt_sys_dup(int oldfd) {
  HANDLE handle = get_fd_handle(oldfd);
  HANDLE duplicate = 0;
  int fd;

  if (fd_is_virtual_device(oldfd)) {
    fd = alloc_fd((HANDLE)(uintptr_t)1);
    if (fd < 0) {
      return -EMFILE;
    }
    copy_virtual_device_fd(oldfd, fd);
    return fd;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (!DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &duplicate, 0, 0, DUPLICATE_SAME_ACCESS)) {
    return fail_last_error();
  }
  fd = alloc_fd(duplicate);
  if (fd < 0) {
    CloseHandle(duplicate);
    return -EMFILE;
  }
  if (oldfd >= 0 && oldfd < CRT_FD_TABLE_SIZE) {
    fd_flags[fd] = fd_flags[oldfd] & ~FD_CLOEXEC;
  }
  crt_debug_spawn_trace("dup_old_new", ((unsigned long long)(unsigned int)oldfd << 32) |
                                            (unsigned long long)(unsigned int)fd);
  return fd;
}

static long dup2_locked(int oldfd, int newfd) {
  HANDLE handle = get_fd_handle(oldfd);
  HANDLE duplicate = 0;

  if (handle == INVALID_HANDLE_VALUE && !fd_is_virtual_device(oldfd)) {
    return -EBADF;
  }
  if (newfd < 0 || newfd >= CRT_FD_TABLE_SIZE) {
    return -EBADF;
  }
  if (oldfd == newfd) {
    return newfd;
  }
  if (fd_is_virtual_device(oldfd)) {
    if (fd_kind[newfd] != CRT_FD_KIND_NONE) {
      (void)close_fd_slot_locked(newfd);
    }
    copy_virtual_device_fd(oldfd, newfd);
    return newfd;
  }
  if (!DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &duplicate, 0, 0, DUPLICATE_SAME_ACCESS)) {
    return fail_last_error();
  }
  if (fd_kind[newfd] != CRT_FD_KIND_NONE) {
    (void)close_fd_slot_locked(newfd);
  }
  fd_table[newfd] = duplicate;
  fd_kind[newfd] = CRT_FD_KIND_FILE;
  fd_flags[newfd] = oldfd >= 0 && oldfd < CRT_FD_TABLE_SIZE ? fd_flags[oldfd] & ~FD_CLOEXEC : 0;
  return newfd;
}

long __crt_sys_dup2(int oldfd, int newfd) {
  long result;

  init_fd_table();
  crt_spin_lock(&fd_slots_lock);
  result = dup2_locked(oldfd, newfd);
  crt_spin_unlock(&fd_slots_lock);
  return result;
}

long __crt_sys_pipe(int pipefd[2]) {
  HANDLE read_handle = 0;
  HANDLE write_handle = 0;
  struct {
    DWORD nLength;
    void* lpSecurityDescriptor;
    BOOL bInheritHandle;
  } security_attributes;
  int read_fd;
  int write_fd;

  security_attributes.nLength = sizeof(security_attributes);
  security_attributes.lpSecurityDescriptor = 0;
  security_attributes.bInheritHandle = 1;
  if (!CreatePipe(&read_handle, &write_handle, &security_attributes, CRT_PIPE_BUFFER_SIZE)) {
    return fail_last_error();
  }
  read_fd = alloc_fd(read_handle);
  if (read_fd < 0) {
    CloseHandle(read_handle);
    CloseHandle(write_handle);
    return -EMFILE;
  }
  write_fd = alloc_fd(write_handle);
  if (write_fd < 0) {
    (void)close_fd_slot(read_fd);
    CloseHandle(write_handle);
    return -EMFILE;
  }
  fd_pipe_write_only[write_fd] = 1;
  pipefd[0] = read_fd;
  pipefd[1] = write_fd;
  crt_debug_spawn_trace("pipe_read_write", ((unsigned long long)(unsigned int)read_fd << 32) |
                                                (unsigned long long)(unsigned int)write_fd);
  return 0;
}

static short poll_handle(int fd, HANDLE handle, short events) {
  DWORD file_type;
  DWORD bytes_available = 0;
  short revents = 0;

  if ((events & POLLOUT) != 0) {
    revents |= POLLOUT;
  }
  if ((events & (POLLIN | POLLPRI)) == 0) {
    return revents;
  }

  file_type = GetFileType(handle);
  if (file_type == FILE_TYPE_DISK || file_type == FILE_TYPE_CHAR) {
    revents |= (short)(events & (POLLIN | POLLPRI));
    return revents;
  }
  if (file_type == FILE_TYPE_PIPE) {
    /* See fd_pipe_write_only[]'s own comment: never ask PeekNamedPipe()
     * about a pipe write end -- a write-only handle can never actually
     * satisfy POLLIN, and PeekNamedPipe() does not reliably report "no
     * data" for one the way it does for a real read end. */
    if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_pipe_write_only[fd]) {
      return revents;
    }
    if (PeekNamedPipe(handle, 0, 0, 0, &bytes_available, 0)) {
      if (bytes_available != 0) {
        revents |= (short)(events & POLLIN);
      }
      return revents;
    }
    return POLLERR;
  }
  return (short)(revents | POLLERR);
}

/* Byte-layout twins of real Winsock's own fd_set (a count + array of
 * SOCKET, nothing like this project's own bitmask <sys/select.h>
 * fd_set of the same name) and struct timeval (always {long, long} on
 * Windows, even in a 64-bit process). Only ever used to talk to
 * winsock.select() below -- see that field's own comment in struct
 * winsock_api. */
struct crt_ws_fd_set1 {
  unsigned int fd_count;
  SOCKET fd_array[1];
};

struct crt_ws_timeval {
  long tv_sec;
  long tv_usec;
};

static short poll_socket(SOCKET socket_handle, short events) {
  short revents = 0;

  if ((events & POLLOUT) != 0) {
    /* A non-blocking connect() in progress must NOT be reported
     * POLLOUT until the connection actually finishes -- confirmed for
     * real chasing a curl "Failed sending data to the peer" failure on
     * this exact PAL: this function used to set POLLOUT unconditionally
     * for every socket, with no real readiness check at all. curl's own
     * non-blocking-connect state machine (like any correct POSIX
     * caller) treats POLLOUT as "the three-way handshake is done, it is
     * safe to send now" and immediately calls send() the moment poll()
     * says so; since this always fired instantly regardless of the real
     * TCP handshake's progress, send() kept genuinely, correctly
     * failing WSAEWOULDBLOCK (the connection was often still mid-
     * handshake), and curl gave up rather than loop forever on a signal
     * that was never going to change. A zero-timeout, single-socket
     * winsock.select() answers the real question: writefds gets the
     * socket back once it is actually writable (idle-and-connected, or
     * a normal buffer-had-room case), exceptfds gets it back if the
     * connect attempt itself failed (POSIX poll()'s own POLLERR/POLLHUP
     * contract for a failed connect) -- exactly the real, non-blocking-
     * connect completion check every other POSIX poll()/select()
     * implementation performs, that this one had simply never done. */
    struct crt_ws_fd_set1 write_set;
    struct crt_ws_fd_set1 except_set;
    struct crt_ws_timeval zero_timeout;

    write_set.fd_count = 1;
    write_set.fd_array[0] = socket_handle;
    except_set.fd_count = 1;
    except_set.fd_array[0] = socket_handle;
    zero_timeout.tv_sec = 0;
    zero_timeout.tv_usec = 0;

    if (winsock.select(0, 0, &write_set, &except_set, &zero_timeout) == SOCKET_ERROR) {
      return POLLERR;
    }
    if (except_set.fd_count != 0) {
      revents |= POLLERR;
    } else if (write_set.fd_count != 0) {
      revents |= POLLOUT;
    }
  }
  if ((events & POLLIN) != 0) {
    /* FIONREAD alone is wrong for a *listening* socket: found for real
     * chasing a loopback HTTP test server (Networking & Streaming Tranche
     * 2, docs/acceptance/crtmedia_networking_acceptance.md) whose own accept() loop
     * never woke up even though a real client had already connected and
     * sent a full request -- confirmed with a minimal standalone repro
     * (connect() returns 0 immediately, as expected for loopback, but
     * poll(POLLIN) on the listening socket never returns readable, tens
     * of iterations straight). FIONREAD answers "how many bytes are
     * queued to read", which is simply not the question a listening
     * socket's own readiness represents (it has no byte stream at all,
     * only pending connections) -- Winsock's ioctlsocket(FIONREAD) on a
     * listening socket just always reports 0, so this always failed
     * silently rather than erroring. Winsock's own select() readfds,
     * exactly like the POLLOUT case immediately above, correctly reports
     * a listening socket as readable once a connection is pending
     * (real, documented Winsock behavior, not an extension) as well as a
     * connected socket once real data (or a graceful peer close) is
     * available -- one check that is actually correct for both cases,
     * unlike FIONREAD which only ever covered the second. */
    struct crt_ws_fd_set1 read_set;
    struct crt_ws_timeval zero_timeout;

    read_set.fd_count = 1;
    read_set.fd_array[0] = socket_handle;
    zero_timeout.tv_sec = 0;
    zero_timeout.tv_usec = 0;

    if (winsock.select(0, &read_set, 0, 0, &zero_timeout) == SOCKET_ERROR) {
      return POLLERR;
    }
    if (read_set.fd_count != 0) {
      revents |= POLLIN;
    }
  }
  return revents;
}

/* CRT_FD_KIND_EVENTFD's own poll()/select() readiness: POLLIN exactly
 * when the counter is nonzero (real Linux eventfd semantics), POLLOUT
 * whenever there is still room for a write() to add at least 1 without
 * blocking -- matches real eventfd's own poll() contract. Reads the
 * counter under eventfd_lock, same as every other access to it. */
static short poll_eventfd(int fd, short events) {
  static const unsigned long long max_counter = 0xfffffffffffffffeULL; /* UINT64_MAX - 1 */
  short revents = 0;
  unsigned long long counter;

  crt_spin_lock(&eventfd_lock);
  counter = fd_eventfd_counter[fd];
  crt_spin_unlock(&eventfd_lock);

  if ((events & POLLIN) != 0 && counter != 0) {
    revents |= POLLIN;
  }
  if ((events & POLLOUT) != 0 && counter < max_counter) {
    revents |= POLLOUT;
  }
  return revents;
}

/* One step of a polling wait, during which a signal sent to this thread is run as the step ends. */
static void signal_poll_pause(void) {
  if (!__crt_windows_signal_wait_begin(0)) {
    Sleep(1);
  }
  (void)__crt_windows_signal_wait_end();
}

long __crt_sys_poll(struct pollfd* fds, unsigned long nfds, int timeout) {
  unsigned long i;
  long ready;
  DWORD slept = 0;
  long long qpc_frequency = 0;
  long long qpc_start = 0;
  unsigned long runs;

  if (fds == 0 && nfds != 0) {
    return -EFAULT;
  }
  runs = __crt_windows_signal_wait_baseline();
  runs = runs != 0 ? runs - 1 : __crt_windows_signal_handler_runs();
  if (timeout > 0 &&
      (!QueryPerformanceFrequency(&qpc_frequency) || qpc_frequency <= 0 || !QueryPerformanceCounter(&qpc_start))) {
    qpc_frequency = 0;
  }
  do {
    ready = 0;
    for (i = 0; i < nfds; ++i) {
      HANDLE handle;

      fds[i].revents = 0;
      if (fds[i].fd < 0) {
        continue;
      }
      if (fds[i].fd < CRT_FD_TABLE_SIZE && fd_kind[fds[i].fd] == CRT_FD_KIND_SOCKET) {
        fds[i].revents = poll_socket((SOCKET)(uintptr_t)fd_table[fds[i].fd], fds[i].events);
      } else if (fds[i].fd < CRT_FD_TABLE_SIZE && fd_kind[fds[i].fd] == CRT_FD_KIND_EVENTFD) {
        fds[i].revents = poll_eventfd(fds[i].fd, fds[i].events);
      } else {
        handle = get_fd_handle(fds[i].fd);
        if (handle == INVALID_HANDLE_VALUE) {
          fds[i].revents = POLLNVAL;
        } else {
          fds[i].revents = poll_handle(fds[i].fd, handle, fds[i].events);
        }
      }
      if (fds[i].revents != 0) {
        ++ready;
      }
    }
    if (ready != 0) {
      return ready;
    }
    /* A caught handler ran since the call began (or since ppoll() changed the mask): EINTR
     * whatever its SA_RESTART, as in the kernel. */
    if (__crt_windows_signal_handler_runs() != runs) {
      return -EINTR;
    }
    if (timeout == 0) {
      return 0;
    }
    /* About to actually block (Sleep(1) below, possibly repeatedly): this is
     * the Windows equivalent of the point a real blocking select()/poll()
     * syscall would be interrupted by an async signal on Linux/macOS. Check
     * for a real, already-unblocked, previously-unobserved SIGCHLD each
     * time around this loop -- covers a child exiting while this call is
     * genuinely blocked, not just one that already exited before it was
     * ever called (that earlier case is covered by
     * __crt_signal_backend_set_mask()'s own check, see
     * libc/src/arch/windows/common/signal_backend.c). */
    {
      siginfo_t child_info;

      while (__crt_windows_take_sigchld(&child_info)) {
        unsigned long generation = __crt_signal_delivery_generation();

        __crt_signal_dispatch_info(SIGCHLD, &child_info, 0);
        /* Only a caught signal interrupts the call, as in the kernel: with the default action or
         * SIG_IGN the exit is observed (and counted as reported) and poll() goes on waiting. */
        if (__crt_signal_delivery_generation() != generation) {
          return -EINTR;
        }
      }
    }
    if (timeout < 0) {
      signal_poll_pause();
      continue;
    }
    /* Measure the timeout against real elapsed time, not iterations:
     * Sleep(1) sleeps a whole timer tick (~15.6 ms by default on Windows),
     * so counting one iteration as one millisecond stretched a 200 ms poll
     * timeout to ~3 s. The iteration count remains only as a fallback if
     * the performance counter is unavailable. */
    if (qpc_frequency > 0) {
      long long now_count;
      if (!QueryPerformanceCounter(&now_count)) {
        qpc_frequency = 0;
      } else if (((now_count - qpc_start) * 1000LL) / qpc_frequency >= (long long)timeout) {
        return 0;
      }
    }
    if (qpc_frequency <= 0 && slept >= (DWORD)timeout) {
      return 0;
    }
    signal_poll_pause();
    ++slept;
  } while (1);
}

static int translate_socket_level(int level) {
  return level == CRT_PUBLIC_SOL_SOCKET ? CRT_WS_SOL_SOCKET : level;
}

/* Address families and socket options are numbered the Bionic/Linux way at this boundary and the Winsock
 * way below it. The families agree for AF_UNSPEC, AF_UNIX and AF_INET; AF_INET6 is 10 here and 23 in
 * Winsock. struct sockaddr_in6 has the same layout in both, so only the family field is rewritten, in a
 * copy for input and in place for output. */
static int translate_address_family(int domain) {
  return domain == CRT_PUBLIC_AF_INET6 ? CRT_WS_AF_INET6 : domain;
}

#define CRT_SOCKADDR_STORAGE_SIZE 128

static void sockaddr_from_winsock(void* addr, int addrlen) {
  uint16_t family;

  if (addr == 0 || addrlen < 2) {
    return;
  }
  memcpy(&family, addr, sizeof(family));
  if (family == CRT_WS_AF_INET6) {
    family = CRT_PUBLIC_AF_INET6;
    memcpy(addr, &family, sizeof(family));
  }
}

/* Socket option numbers. Returns the Winsock number, or -1 when this layer has no equivalent (the caller
 * answers ENOPROTOOPT rather than hand Winsock a Linux number that means another option there). Levels
 * other than SOL_SOCKET and IPPROTO_IPV6 pass through unchanged. */
static int translate_socket_option(int level, int optname) {
  if (level == CRT_PUBLIC_SOL_SOCKET) {
    switch (optname) {
      case 2: return CRT_WS_SO_REUSEADDR;  /* SO_REUSEADDR */
      case 3: return CRT_WS_SO_TYPE;       /* SO_TYPE */
      case 4: return CRT_WS_SO_ERROR;      /* SO_ERROR */
      case 6: return 0x0020;               /* SO_BROADCAST */
      case 7: return 0x1001;               /* SO_SNDBUF */
      case 8: return 0x1002;               /* SO_RCVBUF */
      case 9: return 0x0008;               /* SO_KEEPALIVE */
      case 13: return 0x0080;              /* SO_LINGER */
      default: return -1;
    }
  }
  if (level == CRT_PUBLIC_IPPROTO_IPV6) {
    switch (optname) {
      case 16: return 4;   /* IPV6_UNICAST_HOPS */
      case 17: return 9;   /* IPV6_MULTICAST_IF */
      case 18: return 10;  /* IPV6_MULTICAST_HOPS */
      case 19: return 11;  /* IPV6_MULTICAST_LOOP */
      case 26: return 27;  /* IPV6_V6ONLY */
      default: return -1;
    }
  }
  return optname;
}

/* struct linger is {int, int} here and {u_short, u_short} in Winsock. */
static int is_linger_option(int level, int optname) {
  return level == CRT_PUBLIC_SOL_SOCKET && optname == 13;
}

/* Winsock has no socketpair(): ENOSYS, as for the other POSIX facilities with no Windows
 * equivalent. An emulation over a loopback listener is possible and deferred until a consumer
 * needs it (the web surface protocol's Windows transport is its own decision). */
/* ---- AF_UNIX on Windows ----------------------------------------------------------------------------
 *
 * What Windows has natively: AF_UNIX SOCK_STREAM sockets bound to a file system path (Windows 10 1803 and
 * later). What it does not have, and this layer provides for CRT programs: socketpair(), SOCK_SEQPACKET, and
 * descriptor passing with SCM_RIGHTS.
 *
 * SOCK_SEQPACKET is a Winsock SOCK_STREAM socket that this layer frames: every message is a 16-byte header
 * (magic, payload length, descriptor count), then the descriptor records, then the payload. The fd table marks
 * the fd (fd_socket_seqpacket[]), so both ends must be CRT programs; a native AF_UNIX program talking to a
 * SOCK_SEQPACKET endpoint would see the framing. SOCK_STREAM sockets are never framed and carry no ancillary
 * data (SCM_RIGHTS on a stream socket is still ENOTSUP): a native peer sees exactly the bytes written.
 *
 * Descriptors are passed the way a kernel would pass them to a process it knows: the sender asks the stream
 * for the peer's process id (SIO_AF_UNIX_GETPEERPID; for a socketpair() made here it is this process) and
 * duplicates the object into that process -- DuplicateHandle for files, pipes and memfds, WSADuplicateSocket
 * for sockets -- then writes the receiver-side handle value (or the protocol info) into the descriptor
 * record. The receiver turns each record into a new CRT fd. A message is received whole or not at all.
 *
 * Limits, all explicit failures rather than silent gaps: no abstract-namespace names, no SOCK_DGRAM,
 * MSG_PEEK on a SOCK_SEQPACKET socket is EOPNOTSUPP, a bound path must fit sockaddr_un's 108 bytes after the
 * rootfs mapping, and addresses reported back (getsockname/getpeername/accept) carry the host path. */
#define CRT_PUBLIC_AF_UNIX 1
#define CRT_PUBLIC_SOCK_STREAM 1
#define CRT_PUBLIC_SOCK_SEQPACKET 5
#define CRT_SEQ_MAGIC 0x51455343U
#define CRT_SEQ_MAX_FDS 16U
#define CRT_SEQ_MAX_PAYLOAD (16U * 1024U * 1024U)
#define CRT_SEQ_FD_FILE 1U
#define CRT_SEQ_FD_SOCKET 2U
#define CRT_SEQ_FLAG_APPEND 1U
#define CRT_SEQ_FLAG_SEQPACKET 2U
/* The handle lives in the process named by record->reserved (the sender), not in the receiver: see
 * crt_seq_export_fd(). */
#define CRT_SEQ_FLAG_SOURCE_PROCESS 4U
#define CRT_SIO_AF_UNIX_GETPEERPID 0x58000100UL
#define CRT_PROCESS_DUP_HANDLE 0x0040UL
#define CRT_DUPLICATE_CLOSE_SOURCE 0x00000001UL
#define CRT_WSA_FROM_PROTOCOL_INFO ((int)-1)

struct crt_sockaddr_un_ws {
  uint16_t family;
  char path[108];
};

struct crt_seq_header {
  uint32_t magic;
  uint32_t payload_length;
  uint32_t fd_count;
  uint32_t reserved;
};

struct crt_seq_fd_record {
  uint32_t kind;
  uint32_t flags;
  uint64_t handle;
  uint32_t info_size;
  unsigned char info[CRT_FD_SOCKET_PROTOCOL_INFO_SIZE];
  uint32_t reserved;
};

struct crt_seq_rx {
  struct crt_seq_header header;
  size_t header_have;
  unsigned char* body;
  size_t body_size;
  size_t body_have;
};

/* One address a CRT program may hand to Winsock: IPv6 families are rewritten, a sockaddr_un is rebuilt with
 * its path mapped onto the host. Returns 0, or -errno. */
static long sockaddr_prepare(const void* addr, unsigned int addrlen, unsigned char* storage,
                             const void** native, int* native_len) {
  uint16_t family;

  *native = addr;
  *native_len = (int)addrlen;
  if (addr == 0 || addrlen < 2) {
    return 0;
  }
  memcpy(&family, addr, sizeof(family));
  if (family == CRT_PUBLIC_AF_UNIX) {
    struct crt_sockaddr_un_ws* un = (struct crt_sockaddr_un_ws*)storage;
    char local[109];
    char translated[4096];
    const char* host;
    const char* given = (const char*)addr + 2;
    size_t max = addrlen - 2;
    size_t length = 0;
    size_t host_length;

    if (max > 108) {
      max = 108;
    }
    if (max == 0) {
      return -EINVAL;
    }
    if (given[0] == 0) {
      return -ENOTSUP; /* the Linux abstract namespace has no Windows counterpart */
    }
    while (length < max && given[length] != 0) {
      ++length;
    }
    memcpy(local, given, length);
    local[length] = 0;
    host = translate_path_for_host(local, translated);
    host_length = host != 0 ? strlen(host) : 0;
    if (host_length == 0) {
      return -EINVAL;
    }
    if (host_length >= sizeof(un->path)) {
      return -ENAMETOOLONG;
    }
    memset(un, 0, sizeof(*un));
    un->family = CRT_PUBLIC_AF_UNIX;
    memcpy(un->path, host, host_length + 1);
    *native = un;
    *native_len = (int)(2 + host_length + 1);
    return 0;
  }
  if (family == CRT_PUBLIC_AF_INET6 && addrlen <= CRT_SOCKADDR_STORAGE_SIZE) {
    memcpy(storage, addr, addrlen);
    family = CRT_WS_AF_INET6;
    memcpy(storage, &family, sizeof(family));
    *native = storage;
  }
  return 0;
}

static int crt_seq_is_seqpacket(int fd) {
  return fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_SOCKET && fd_socket_seqpacket[fd] != 0;
}

static void crt_seq_forget(int fd) {
  struct crt_seq_rx* rx = fd_seq_rx[fd];

  fd_seq_rx[fd] = 0;
  fd_socket_seqpacket[fd] = 0;
  fd_seq_peer_pid[fd] = 0;
  if (rx != 0) {
    free(rx->body);
    free(rx);
  }
}

static long crt_seq_peer_pid(int fd, DWORD* pid) {
  SOCKET s = (SOCKET)(uintptr_t)fd_table[fd];
  DWORD out = 0;
  DWORD returned = 0;

  if (fd_seq_peer_pid[fd] != 0) {
    *pid = fd_seq_peer_pid[fd];
    return 0;
  }
  if (winsock.WSAIoctl != 0 &&
      winsock.WSAIoctl(s, CRT_SIO_AF_UNIX_GETPEERPID, 0, 0, &out, sizeof(out), &returned, 0, 0) == 0 && out != 0) {
    fd_seq_peer_pid[fd] = out;
    *pid = out;
    return 0;
  }
  return -ENOTSUP;
}

/* A descriptor sent to "the peer" is duplicated into the peer's process, whose pid the socket reports. The
 * socket's peer is this very process when it made both ends of a socketpair() and handed one of them to a
 * child: Windows then names the creator, not the child that holds the end. The handle is then duplicated
 * into this process and the record names it, so the receiver (any process) can take it from here. */
static void crt_seq_mark_source(HANDLE target_process, struct crt_seq_fd_record* record) {
  if (target_process == GetCurrentProcess()) {
    record->flags |= CRT_SEQ_FLAG_SOURCE_PROCESS;
    record->reserved = GetCurrentProcessId();
  }
}

/* The handle of a received record as a handle of this process; with `release_only` it is closed instead.
 * Returns 0 when there is none (the source process is gone). */
static HANDLE crt_seq_claim_handle(const struct crt_seq_fd_record* record, int release_only) {
  HANDLE handle = (HANDLE)(uintptr_t)record->handle;
  HANDLE source;
  HANDLE mine = 0;

  if ((record->flags & CRT_SEQ_FLAG_SOURCE_PROCESS) == 0 || record->reserved == GetCurrentProcessId()) {
    if (release_only) {
      CloseHandle(handle);
      return 0;
    }
    return handle;
  }
  source = OpenProcess(CRT_PROCESS_DUP_HANDLE, 0, record->reserved);
  if (source == 0) {
    return 0;
  }
  if (release_only) {
    DuplicateHandle(source, handle, 0, 0, 0, 0, CRT_DUPLICATE_CLOSE_SOURCE);
  } else if (!DuplicateHandle(source, handle, GetCurrentProcess(), &mine, 0, 0,
                              DUPLICATE_SAME_ACCESS | CRT_DUPLICATE_CLOSE_SOURCE)) {
    mine = 0;
  }
  CloseHandle(source);
  return mine;
}

/* The object behind `fd`, made available to process `target` (the peer). Returns 0 and fills `record`. */
static long crt_seq_export_fd(int fd, DWORD target_pid, HANDLE target_process, struct crt_seq_fd_record* record) {
  memset(record, 0, sizeof(*record));
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_table[fd] == 0 || fd_table[fd] == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (fd_kind[fd] == CRT_FD_KIND_FILE) {
    HANDLE remote = 0;

    if (!DuplicateHandle(GetCurrentProcess(), fd_table[fd], target_process, &remote, 0, 0, DUPLICATE_SAME_ACCESS)) {
      return -map_windows_error(GetLastError());
    }
    record->kind = CRT_SEQ_FD_FILE;
    record->handle = (uint64_t)(uintptr_t)remote;
    record->flags = (fd_flags[fd] & O_APPEND) != 0 ? CRT_SEQ_FLAG_APPEND : 0;
    crt_seq_mark_source(target_process, record);
    return 0;
  }
  if (fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    HANDLE remote = 0;

    /* A duplicated handle, not WSADuplicateSocket(): the latter yields protocol information that
     * names the *sender's* socket, which stops working when the sender closes it before the
     * receiver has made its own (Linux keeps an in-flight descriptor alive; WebKit's Network
     * process closes the end it hands to the UI process at once). A Winsock socket from the
     * Microsoft providers (TCP, UDP, AF_UNIX) is an IFS handle and can be duplicated like a file. */
    if (target_process != 0 &&
        DuplicateHandle(GetCurrentProcess(), fd_table[fd], target_process, &remote, 0, 0, DUPLICATE_SAME_ACCESS)) {
      record->kind = CRT_SEQ_FD_SOCKET;
      record->handle = (uint64_t)(uintptr_t)remote;
      record->info_size = 0;
      record->flags = fd_socket_seqpacket[fd] != 0 ? CRT_SEQ_FLAG_SEQPACKET : 0;
      crt_seq_mark_source(target_process, record);
      return 0;
    }
    if (winsock.WSADuplicateSocketA((SOCKET)(uintptr_t)fd_table[fd], target_pid, record->info) != 0) {
      return -map_wsa_error(winsock.WSAGetLastError());
    }
    record->kind = CRT_SEQ_FD_SOCKET;
    record->info_size = CRT_FD_SOCKET_PROTOCOL_INFO_SIZE;
    record->flags = fd_socket_seqpacket[fd] != 0 ? CRT_SEQ_FLAG_SEQPACKET : 0;
    return 0;
  }
  return -ENOTSUP;
}

static void crt_seq_unexport(HANDLE target_process, const struct crt_seq_fd_record* record) {
  if ((record->kind == CRT_SEQ_FD_FILE || (record->kind == CRT_SEQ_FD_SOCKET && record->info_size == 0)) &&
      record->handle != 0 && target_process != 0) {
    DuplicateHandle(target_process, (HANDLE)(uintptr_t)record->handle, 0, 0, 0, 0, CRT_DUPLICATE_CLOSE_SOURCE);
  }
}

/* Makes a CRT fd of a received record. Returns the new fd or -errno. */
static long crt_seq_import_fd(const struct crt_seq_fd_record* received, int cloexec) {
  struct crt_seq_fd_record local;
  const struct crt_seq_fd_record* record = received;
  int fd;

  if ((received->flags & CRT_SEQ_FLAG_SOURCE_PROCESS) != 0 && received->handle != 0) {
    HANDLE claimed = crt_seq_claim_handle(received, 0);

    if (claimed == 0) {
      return -EBADF; /* the sender is gone and took the descriptor with it */
    }
    local = *received;
    local.handle = (uint64_t)(uintptr_t)claimed;
    local.flags &= ~CRT_SEQ_FLAG_SOURCE_PROCESS;
    record = &local;
  }
  if (record->kind == CRT_SEQ_FD_FILE) {
    fd = alloc_fd((HANDLE)(uintptr_t)record->handle);
    if (fd < 0) {
      CloseHandle((HANDLE)(uintptr_t)record->handle);
      return -EMFILE;
    }
    if ((record->flags & CRT_SEQ_FLAG_APPEND) != 0) {
      fd_flags[fd] |= O_APPEND;
    }
  } else if (record->kind == CRT_SEQ_FD_SOCKET) {
    SOCKET s;

    if (record->info_size == 0 && record->handle != 0) {
      if (init_winsock() < 0) {
        CloseHandle((HANDLE)(uintptr_t)record->handle);
        return -ENOSYS;
      }
      s = (SOCKET)(uintptr_t)record->handle; /* a handle duplicated into this process */
    } else {
      if (record->info_size == 0 || record->info_size > CRT_FD_SOCKET_PROTOCOL_INFO_SIZE) {
        return -EINVAL;
      }
      s = winsock.WSASocketA(CRT_WSA_FROM_PROTOCOL_INFO, CRT_WSA_FROM_PROTOCOL_INFO, CRT_WSA_FROM_PROTOCOL_INFO,
                             (void*)record->info, 0, 0);
      if (s == INVALID_SOCKET) {
        return -map_wsa_error(winsock.WSAGetLastError());
      }
    }
    fd = alloc_socket_fd(s);
    if (fd < 0) {
      winsock.closesocket(s);
      return -EMFILE;
    }
    fd_socket_seqpacket[fd] = (record->flags & CRT_SEQ_FLAG_SEQPACKET) != 0;
  } else {
    return -EINVAL;
  }
  if (cloexec) {
    fd_flags[fd] |= FD_CLOEXEC;
  }
  return fd;
}

static long crt_seq_wait_writable(SOCKET s) {
  int spins;

  for (spins = 0; spins < 30000; ++spins) {
    if ((poll_socket(s, POLLOUT) & (POLLOUT | POLLERR)) != 0) {
      return 0;
    }
    Sleep(1);
  }
  return -ETIMEDOUT;
}

/* Sends one record (header, descriptor records, payload) on a SOCK_SEQPACKET fd. */
static long crt_seq_send_message(int fd, const struct iovec* iov, size_t iovlen, const int* fds, size_t fd_count,
                                 int flags) {
  /* The buffers go to Winsock: commit any demand-committed ones first. */
  for (size_t part = 0; part < iovlen; ++part) {
    __crt_windows_demand_commit(iov[part].iov_base, iov[part].iov_len);
  }
  SOCKET s = (SOCKET)(uintptr_t)fd_table[fd];
  struct crt_seq_header header;
  struct crt_seq_fd_record* records = 0;
  unsigned char* buffer;
  size_t payload = 0;
  size_t records_size = fd_count * sizeof(struct crt_seq_fd_record);
  size_t total;
  size_t offset;
  size_t sent = 0;
  size_t exported = 0;
  HANDLE target_process = 0;
  DWORD target_pid = 0;
  long result = 0;
  size_t i;

  for (i = 0; i < iovlen; ++i) {
    payload += iov[i].iov_len;
  }
  if (payload > CRT_SEQ_MAX_PAYLOAD || fd_count > CRT_SEQ_MAX_FDS) {
    return -EMSGSIZE;
  }
  total = sizeof(header) + records_size + payload;
  buffer = (unsigned char*)malloc(total);
  if (buffer == 0) {
    return -ENOMEM;
  }
  records = (struct crt_seq_fd_record*)(buffer + sizeof(header));

  if (fd_count != 0) {
    result = crt_seq_peer_pid(fd, &target_pid);
    if (result == 0) {
      target_process = target_pid == GetCurrentProcessId()
                           ? GetCurrentProcess()
                           : OpenProcess(CRT_PROCESS_DUP_HANDLE, 0, target_pid);
      if (target_process == 0) {
        result = -EPERM;
      }
    }
    for (i = 0; result == 0 && i < fd_count; ++i) {
      result = crt_seq_export_fd(fds[i], target_pid, target_process, &records[i]);
      if (result == 0) {
        ++exported;
      }
    }
    if (result != 0) {
      goto fail;
    }
  }

  header.magic = CRT_SEQ_MAGIC;
  header.payload_length = (uint32_t)payload;
  header.fd_count = (uint32_t)fd_count;
  header.reserved = 0;
  memcpy(buffer, &header, sizeof(header));
  offset = sizeof(header) + records_size;
  for (i = 0; i < iovlen; ++i) {
    if (iov[i].iov_len != 0) {
      memcpy(buffer + offset, iov[i].iov_base, iov[i].iov_len);
      offset += iov[i].iov_len;
    }
  }

  while (sent < total) {
    size_t chunk = total - sent;
    int r;

    if (chunk > (1U << 20)) {
      chunk = 1U << 20;
    }
    r = winsock.send(s, (const char*)buffer + sent, (int)chunk, 0);
    if (r == SOCKET_ERROR) {
      int error = winsock.WSAGetLastError();

      if (error == CRT_WSAEWOULDBLOCK) {
        if (sent == 0 && ((flags & MSG_DONTWAIT) != 0 || fd_nonblock[fd])) {
          result = -EAGAIN;
          goto fail;
        }
        result = crt_seq_wait_writable(s);
        if (result != 0) {
          goto fail;
        }
        continue;
      }
      result = -map_wsa_send_recv_error(fd, error);
      goto fail;
    }
    sent += (size_t)r;
  }
  if (target_process != 0 && target_process != GetCurrentProcess()) {
    CloseHandle(target_process);
  }
  free(buffer);
  return (long)payload;

fail:
  if (sent == 0) {
    for (i = 0; i < exported; ++i) {
      crt_seq_unexport(target_process, &records[i]);
    }
  }
  if (target_process != 0 && target_process != GetCurrentProcess()) {
    CloseHandle(target_process);
  }
  free(buffer);
  return result;
}

/* Reads until the whole record is in `rx`. 1: complete, 0: end of stream before a record, <0: -errno (state
 * is kept: a non-blocking caller resumes where it was). */
static long crt_seq_fill(int fd, struct crt_seq_rx* rx, int flags) {
  SOCKET s = (SOCKET)(uintptr_t)fd_table[fd];

  if (rx->header_have == 0 && (flags & MSG_DONTWAIT) != 0 && !fd_nonblock[fd] &&
      (poll_socket(s, POLLIN) & (POLLIN | POLLERR | POLLHUP)) == 0) {
    return -EAGAIN;
  }
  while (rx->header_have < sizeof(rx->header)) {
    int r = winsock.recv(s, (char*)&rx->header + rx->header_have, (int)(sizeof(rx->header) - rx->header_have), 0);

    if (r == SOCKET_ERROR) {
      return -map_wsa_send_recv_error(fd, winsock.WSAGetLastError());
    }
    if (r == 0) {
      return rx->header_have == 0 ? 0 : -ECONNRESET;
    }
    rx->header_have += (size_t)r;
    if (rx->header_have == sizeof(rx->header)) {
      if (rx->header.magic != CRT_SEQ_MAGIC || rx->header.payload_length > CRT_SEQ_MAX_PAYLOAD ||
          rx->header.fd_count > CRT_SEQ_MAX_FDS) {
        return -EPROTO;
      }
      rx->body_size = (size_t)rx->header.fd_count * sizeof(struct crt_seq_fd_record) + rx->header.payload_length;
      rx->body_have = 0;
      if (rx->body_size != 0) {
        rx->body = (unsigned char*)malloc(rx->body_size);
        if (rx->body == 0) {
          return -ENOMEM;
        }
      }
    }
  }
  while (rx->body_have < rx->body_size) {
    size_t want = rx->body_size - rx->body_have;
    int r;

    if (want > (1U << 20)) {
      want = 1U << 20;
    }
    r = winsock.recv(s, (char*)rx->body + rx->body_have, (int)want, 0);
    if (r == SOCKET_ERROR) {
      return -map_wsa_send_recv_error(fd, winsock.WSAGetLastError());
    }
    if (r == 0) {
      return -ECONNRESET;
    }
    rx->body_have += (size_t)r;
  }
  return 1;
}

/* Receives one record into the caller's iovec. `out_fds`/`out_count` get the new descriptors (count 0 when
 * none). Returns the length (the record's real length with MSG_TRUNC in flags), 0 at end of stream, or -errno;
 * *out_flags carries MSG_TRUNC when the record was longer than the buffers. */
static long crt_seq_receive_message(int fd, const struct iovec* iov, size_t iovlen, int flags, int* out_fds,
                                    size_t fd_capacity, size_t* out_count, int* out_flags, int* out_dropped) {
  /* The buffers go to Winsock: commit any demand-committed ones first. */
  for (size_t part = 0; part < iovlen; ++part) {
    __crt_windows_demand_commit(iov[part].iov_base, iov[part].iov_len);
  }
  struct crt_seq_rx* rx;
  long filled;
  size_t capacity = 0;
  size_t copied = 0;
  size_t payload;
  const unsigned char* data;
  size_t i;
  size_t imported = 0;

  *out_count = 0;
  *out_flags = 0;
  *out_dropped = 0;
  if ((flags & MSG_PEEK) != 0) {
    return -EOPNOTSUPP;
  }
  rx = fd_seq_rx[fd];
  if (rx == 0) {
    rx = (struct crt_seq_rx*)calloc(1, sizeof(*rx));
    if (rx == 0) {
      return -ENOMEM;
    }
    fd_seq_rx[fd] = rx;
  }
  filled = crt_seq_fill(fd, rx, flags);
  if (filled <= 0) {
    if (filled < 0 && filled != -EAGAIN) {
      /* A broken or malformed stream stays broken: drop the partial record, keep nothing. */
      free(rx->body);
      free(rx);
      fd_seq_rx[fd] = 0;
    }
    return filled;
  }
  payload = rx->header.payload_length;
  data = rx->body + (size_t)rx->header.fd_count * sizeof(struct crt_seq_fd_record);
  for (i = 0; i < iovlen; ++i) {
    capacity += iov[i].iov_len;
  }
  for (i = 0; i < iovlen && copied < payload; ++i) {
    size_t chunk = iov[i].iov_len < payload - copied ? iov[i].iov_len : payload - copied;

    if (chunk != 0) {
      memcpy(iov[i].iov_base, data + copied, chunk);
      copied += chunk;
    }
  }
  if (payload > capacity) {
    *out_flags |= MSG_TRUNC;
  }
  for (i = 0; i < rx->header.fd_count; ++i) {
    const struct crt_seq_fd_record* record =
        (const struct crt_seq_fd_record*)(rx->body + i * sizeof(struct crt_seq_fd_record));

    if (out_fds != 0 && imported < fd_capacity) {
      long made = crt_seq_import_fd(record, (flags & MSG_CMSG_CLOEXEC) != 0);

      if (made >= 0) {
        out_fds[imported++] = (int)made;
      } else {
        ++*out_dropped;
      }
    } else {
      /* No room for it in the caller's control buffer (MSG_CTRUNC): the object is not leaked. */
      struct crt_seq_fd_record copy = *record;

      if ((copy.kind == CRT_SEQ_FD_FILE || (copy.kind == CRT_SEQ_FD_SOCKET && copy.info_size == 0)) &&
          copy.handle != 0) {
        (void)crt_seq_claim_handle(&copy, 1);
      }
      ++*out_dropped;
    }
  }
  *out_count = imported;
  free(rx->body);
  free(rx);
  fd_seq_rx[fd] = 0;
  return (flags & MSG_TRUNC) != 0 ? (long)payload : (long)copied;
}

static long crt_seq_sendmsg(int fd, const struct msghdr* msg, int flags) {
  int fds[CRT_SEQ_MAX_FDS];
  size_t fd_count = 0;
  struct msghdr scan;
  struct cmsghdr* cmsg;

  if (msg->msg_control != 0 && msg->msg_controllen >= sizeof(struct cmsghdr)) {
    scan = *msg;
    for (cmsg = CMSG_FIRSTHDR(&scan); cmsg != 0; cmsg = CMSG_NXTHDR(&scan, cmsg)) {
      if (cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS) {
        size_t bytes = cmsg->cmsg_len - CMSG_LEN(0);
        size_t n = bytes / sizeof(int);
        size_t k;

        if (fd_count + n > CRT_SEQ_MAX_FDS) {
          return -EINVAL;
        }
        for (k = 0; k < n; ++k) {
          memcpy(&fds[fd_count++], CMSG_DATA(cmsg) + k * sizeof(int), sizeof(int));
        }
      } else {
        return -EINVAL;
      }
    }
  }
  return crt_seq_send_message(fd, msg->msg_iov, (size_t)msg->msg_iovlen, fds, fd_count, flags);
}

static long crt_seq_recvmsg(int fd, struct msghdr* msg, int flags) {
  int fds[CRT_SEQ_MAX_FDS];
  size_t capacity_fds = 0;
  size_t count = 0;
  int out_flags = 0;
  int dropped = 0;
  long result;

  if (msg->msg_control != 0) {
    while (capacity_fds < CRT_SEQ_MAX_FDS && CMSG_SPACE((capacity_fds + 1) * sizeof(int)) <= msg->msg_controllen) {
      ++capacity_fds;
    }
  }
  result = crt_seq_receive_message(fd, msg->msg_iov, (size_t)msg->msg_iovlen, flags, fds, capacity_fds, &count,
                                   &out_flags, &dropped);
  if (result < 0) {
    return result;
  }
  msg->msg_flags = out_flags;
  msg->msg_namelen = 0;
  if (count != 0) {
    struct cmsghdr* cmsg = CMSG_FIRSTHDR(msg);

    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(count * sizeof(int));
    memcpy(CMSG_DATA(cmsg), fds, count * sizeof(int));
    msg->msg_controllen = CMSG_SPACE(count * sizeof(int));
  } else {
    msg->msg_controllen = 0;
  }
  if (dropped != 0) {
    msg->msg_flags |= MSG_CTRUNC;
  }
  return result;
}

/* A plain buffer in, as send()/write()/sendto(). */
static long crt_seq_send_buffer(int fd, const void* buf, unsigned long len, int flags) {
  struct iovec iov;

  iov.iov_base = (void*)buf;
  iov.iov_len = len;
  return crt_seq_send_message(fd, &iov, 1, 0, 0, flags);
}

static long crt_seq_recv_buffer(int fd, void* buf, unsigned long len, int flags) {
  struct iovec iov;
  size_t count = 0;
  int out_flags = 0;
  int dropped = 0;

  iov.iov_base = buf;
  iov.iov_len = len;
  return crt_seq_receive_message(fd, &iov, 1, flags, 0, 0, &count, &out_flags, &dropped);
}

long __crt_sys_socketpair(int domain, int type, int protocol, int* sv) {
  static volatile long counter;
  int cloexec_requested = (type & SOCK_CLOEXEC) != 0;
  int native_type = type & ~SOCK_CLOEXEC;
  int seqpacket = native_type == CRT_PUBLIC_SOCK_SEQPACKET;
  char path[300];
  char root[260];
  DWORD length;
  struct crt_sockaddr_un_ws address;
  SOCKET listener;
  SOCKET client;
  SOCKET server;
  int fd_a;
  int fd_b;
  int error_code;
  int shared_directory = 0;
  long init_result;

  if (sv == 0) {
    return -EFAULT;
  }
  if (domain != CRT_PUBLIC_AF_UNIX) {
    return -EOPNOTSUPP;
  }
  if (native_type != CRT_PUBLIC_SOCK_STREAM && !seqpacket) {
    return -EPROTOTYPE;
  }
  if (protocol != 0) {
    return -EPROTONOSUPPORT;
  }
  init_result = init_winsock();
  if (init_result != 0) {
    return init_result;
  }
  /* Winsock has no unnamed AF_UNIX pair: a listener on a throw-away path in a temp directory, one
   * connect, one accept, and the path is gone before this returns. An AF_UNIX path holds only 108 bytes,
   * so a temp directory too long for it gives way to the system one, which every user may create files
   * in but not list. */
  {
    long long ticks = 0;
    unsigned long long parts[3];
    char name[96];
    char* out = name;
    size_t name_length;
    int k;

    QueryPerformanceCounter(&ticks);
    parts[0] = GetCurrentProcessId();
    parts[1] = (unsigned long long)ticks;
    parts[2] = (unsigned long long)__atomic_add_fetch(&counter, 1, __ATOMIC_SEQ_CST);
    memcpy(out, "crt-sp-", 7);
    out += 7;
    for (k = 0; k < 3; ++k) {
      char digits[24];
      int n = 0;
      unsigned long long value = parts[k];

      do {
        digits[n++] = (char)('0' + (int)(value % 10ULL));
        value /= 10ULL;
      } while (value != 0 && n < 24);
      while (n > 0) {
        *out++ = digits[--n];
      }
      *out++ = k < 2 ? '-' : '.';
    }
    memcpy(out, "sock", 5);
    name_length = strlen(name);

    length = GetTempPathA((DWORD)sizeof(root), root);
    if (length == 0 || length >= sizeof(root) || length + name_length >= sizeof(address.path)) {
      static const char system_temp[] = "\\Temp\\";

      length = GetWindowsDirectoryA(root, (unsigned int)sizeof(root));
      if (length == 0 || length + sizeof(system_temp) - 1 + name_length >= sizeof(address.path)) {
        return -ENAMETOOLONG;
      }
      memcpy(root + length, system_temp, sizeof(system_temp) - 1);
      length += (DWORD)(sizeof(system_temp) - 1);
      shared_directory = 1;
    }
    memcpy(path, root, length);
    memcpy(path + length, name, name_length + 1);
  }
  memset(&address, 0, sizeof(address));
  address.family = CRT_PUBLIC_AF_UNIX;
  memcpy(address.path, path, strlen(path) + 1);

  listener = winsock.socket(CRT_PUBLIC_AF_UNIX, CRT_PUBLIC_SOCK_STREAM, 0);
  if (listener == INVALID_SOCKET) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  if (winsock.bind(listener, (const struct sockaddr*)&address, (int)(2 + strlen(path) + 1)) == SOCKET_ERROR ||
      winsock.listen(listener, 1) == SOCKET_ERROR) {
    error_code = map_wsa_error(winsock.WSAGetLastError());
    winsock.closesocket(listener);
    DeleteFileA(path);
    return -error_code;
  }
  client = winsock.socket(CRT_PUBLIC_AF_UNIX, CRT_PUBLIC_SOCK_STREAM, 0);
  if (client == INVALID_SOCKET) {
    error_code = map_wsa_error(winsock.WSAGetLastError());
    winsock.closesocket(listener);
    DeleteFileA(path);
    return -error_code;
  }
  if (winsock.connect(client, (const struct sockaddr*)&address, (int)(2 + strlen(path) + 1)) == SOCKET_ERROR) {
    error_code = map_wsa_error(winsock.WSAGetLastError());
    winsock.closesocket(client);
    winsock.closesocket(listener);
    DeleteFileA(path);
    return -error_code;
  }
  server = winsock.accept(listener, 0, 0);
  error_code = server == INVALID_SOCKET ? map_wsa_error(winsock.WSAGetLastError()) : 0;
  winsock.closesocket(listener);
  DeleteFileA(path);
  if (server == INVALID_SOCKET) {
    winsock.closesocket(client);
    return -error_code;
  }
  if (shared_directory) {
    /* Outside the user's own temp directory: the accepted connection must be the one made above. */
    DWORD peer = 0;
    DWORD returned = 0;

    if (winsock.WSAIoctl == 0 ||
        winsock.WSAIoctl(server, CRT_SIO_AF_UNIX_GETPEERPID, 0, 0, &peer, sizeof(peer), &returned, 0, 0) != 0 ||
        peer != GetCurrentProcessId()) {
      winsock.closesocket(client);
      winsock.closesocket(server);
      return -ECONNABORTED;
    }
  }
  fd_a = alloc_socket_fd(client);
  if (fd_a < 0) {
    winsock.closesocket(client);
    winsock.closesocket(server);
    return -EMFILE;
  }
  fd_b = alloc_socket_fd(server);
  if (fd_b < 0) {
    close_fd_slot(fd_a);
    winsock.closesocket(server);
    return -EMFILE;
  }
  fd_socket_seqpacket[fd_a] = (unsigned char)seqpacket;
  fd_socket_seqpacket[fd_b] = (unsigned char)seqpacket;
  fd_seq_peer_pid[fd_a] = GetCurrentProcessId();
  fd_seq_peer_pid[fd_b] = GetCurrentProcessId();
  if (cloexec_requested) {
    fd_flags[fd_a] |= FD_CLOEXEC;
    fd_flags[fd_b] |= FD_CLOEXEC;
  }
  sv[0] = fd_a;
  sv[1] = fd_b;
  return 0;
}

/* Winsock's ADDRINFOW. */
struct crt_ws_addrinfow {
  int ai_flags;
  int ai_family;
  int ai_socktype;
  int ai_protocol;
  size_t ai_addrlen;
  uint16_t* ai_canonname;
  const unsigned char* ai_addr;
  struct crt_ws_addrinfow* ai_next;
};

#define CRT_WS_AF_INET6 23

/* A host name through Windows' own resolver, so its DNS servers, VPN rules, hosts file, search suffixes and cache
 * apply. Only the addresses are taken from the host. */
int __crt_sys_resolve(const char* name, int family, int flags, struct crt_dns_address* out, size_t capacity,
                      size_t* count) {
  uint16_t wide[256];
  struct crt_ws_addrinfow hints;
  struct crt_ws_addrinfow* results = 0;
  struct crt_ws_addrinfow* it;
  int error;

  *count = 0;
  if (init_winsock() != 0) {
    return EAI_FAIL;
  }
  if (MultiByteToWideChar(65001 /* CP_UTF8 */, 8 /* MB_ERR_INVALID_CHARS */, name, -1, wide,
                          (int)(sizeof(wide) / sizeof(wide[0]))) <= 0) {
    return EAI_FAIL;
  }
  memset(&hints, 0, sizeof(hints));
  /* These flag values are the same on both sides. A socket type keeps it to one entry per address. */
  hints.ai_flags = flags & (AI_ADDRCONFIG | AI_ALL | AI_V4MAPPED);
  hints.ai_family = family == AF_INET6 ? CRT_WS_AF_INET6 : family;
  hints.ai_socktype = SOCK_STREAM;
  error = winsock.GetAddrInfoW(wide, 0, &hints, &results);
  if (error != 0) {
    switch (error) {
      case 11001: /* WSAHOST_NOT_FOUND */
      case 11004: /* WSANO_DATA */
        return EAI_NODATA;
      case 11002: /* WSATRY_AGAIN */
      case 10050: /* WSAENETDOWN */
        return EAI_AGAIN;
      case 8: /* WSA_NOT_ENOUGH_MEMORY */
        return EAI_MEMORY;
      default:
        return EAI_FAIL;
    }
  }
  for (it = results; it != 0 && *count < capacity; it = it->ai_next) {
    struct crt_dns_address* found = &out[*count];

    memset(found, 0, sizeof(*found));
    if (it->ai_addr != 0 && it->ai_family == AF_INET && it->ai_addrlen >= 16) {
      found->family = AF_INET;
      memcpy(found->bytes, it->ai_addr + 4, 4); /* after family and port */
    } else if (it->ai_addr != 0 && it->ai_family == CRT_WS_AF_INET6 && it->ai_addrlen >= 28) {
      found->family = AF_INET6;
      memcpy(found->bytes, it->ai_addr + 8, 16); /* after family, port and flow info */
      memcpy(&found->scope_id, it->ai_addr + 24, 4);
    } else {
      continue;
    }
    ++*count;
  }
  winsock.FreeAddrInfoW(results);
  return *count != 0 ? 0 : EAI_NODATA;
}

long __crt_sys_socket(int domain, int type, int protocol) {
  SOCKET socket_handle;
  int fd;
  /* Linux (and this project's own <sys/socket.h>, which declares
   * SOCK_CLOEXEC unconditionally on every host so portable callers keep
   * compiling everywhere -- same policy as eventfd()/epoll()/timerfd())
   * lets a caller OR SOCK_CLOEXEC directly into `type` since kernel
   * 2.6.27, atomically requesting a close-on-exec fd from socket(2)
   * itself. Native Winsock has no such extension: passing the raw bit
   * straight through in `type` (524288 == O_CLOEXEC/SOCK_CLOEXEC) makes
   * winsock.socket() itself fail outright (confirmed for real: curl,
   * which ORs in SOCK_CLOEXEC for every TCP socket it opens whenever the
   * macro is defined, got a hard INVALID_SOCKET on this exact call and
   * surfaced as a generic, misleading CURLE_COULDNT_CONNECT -- DNS and
   * the wakeup-pipe path both already worked fine by this point). Strip
   * the bit before calling Winsock and apply the same close-on-exec
   * bookkeeping F_SETFD/FD_CLOEXEC already uses instead of silently
   * dropping the caller's request. */
  int cloexec_requested = (type & SOCK_CLOEXEC) != 0;
  int native_type = type & ~SOCK_CLOEXEC;
  int want_seqpacket = domain == CRT_PUBLIC_AF_UNIX && native_type == CRT_PUBLIC_SOCK_SEQPACKET;
  long init_result = init_winsock();

  if (init_result != 0) {
    return init_result;
  }
  if (want_seqpacket) {
    native_type = CRT_PUBLIC_SOCK_STREAM; /* framed by this layer, see the AF_UNIX block */
  }
  socket_handle = winsock.socket(translate_address_family(domain), native_type, protocol);
  if (socket_handle == INVALID_SOCKET) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  fd = alloc_socket_fd(socket_handle);
  if (fd < 0) {
    winsock.closesocket(socket_handle);
    return -EMFILE;
  }
  fd_socket_seqpacket[fd] = (unsigned char)want_seqpacket;
  if (cloexec_requested) {
    fd_flags[fd] |= FD_CLOEXEC;
  }
  return fd;
}

long __crt_sys_bind(int sockfd, const void* addr, unsigned int addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  {
    unsigned char storage[CRT_SOCKADDR_STORAGE_SIZE];
    const void* native;
    int native_len;
    long prepared = sockaddr_prepare(addr, addrlen, storage, &native, &native_len);

    if (prepared < 0) {
      return prepared;
    }
    return winsock.bind(socket_handle, (const struct sockaddr*)native, native_len) == SOCKET_ERROR
               ? -map_wsa_error(winsock.WSAGetLastError())
               : 0;
  }
}

long __crt_sys_listen(int sockfd, int backlog) {
  SOCKET socket_handle = get_fd_socket(sockfd);

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  return winsock.listen(socket_handle, backlog) == SOCKET_ERROR
             ? -map_wsa_error(winsock.WSAGetLastError())
             : 0;
}

long __crt_sys_accept(int sockfd, void* addr, unsigned int* addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  SOCKET accepted;
  int len = addrlen != 0 ? (int)*addrlen : 0;
  int fd;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  accepted = winsock.accept(socket_handle, (struct sockaddr*)addr, addrlen != 0 ? &len : 0);
  if (accepted == INVALID_SOCKET) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  fd = alloc_socket_fd(accepted);
  if (fd < 0) {
    winsock.closesocket(accepted);
    return -EMFILE;
  }
  fd_socket_seqpacket[fd] = fd_socket_seqpacket[sockfd];
  if (addrlen != 0) {
    *addrlen = (unsigned int)len;
    sockaddr_from_winsock(addr, len);
  }
  return fd;
}

long __crt_sys_connect(int sockfd, const void* addr, unsigned int addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int error;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  {
    unsigned char storage[CRT_SOCKADDR_STORAGE_SIZE];
    const void* native;
    int native_len;
    long prepared = sockaddr_prepare(addr, addrlen, storage, &native, &native_len);

    if (prepared < 0) {
      return prepared;
    }
    if (winsock.connect(socket_handle, (const struct sockaddr*)native, native_len) != SOCKET_ERROR) {
      return 0;
    }
  }
  /* connect() specifically needs its own errno mapping, not the general
   * map_wsa_error() every other socket call here uses: real Winsock
   * signals "non-blocking connect started, not finished yet" with
   * WSAEWOULDBLOCK (10035) -- the exact same code map_wsa_error() maps
   * to EAGAIN for read()/write()/recv()/send(), which is the WRONG
   * POSIX errno for connect() specifically. Real POSIX connect(2) on a
   * non-blocking socket signals that exact situation with EINPROGRESS,
   * a distinct errno curl's own connection-establishment code (and any
   * other real POSIX networking code) specifically checks for -- EAGAIN
   * on a connect() call means something else entirely there (there is
   * no established POSIX meaning for "connect() returned EAGAIN").
   * Found for real porting curl: once F_SETFL/O_NONBLOCK actually took
   * effect (see __crt_fd_set_status_flags's own comment) and curl
   * started actually exercising a real non-blocking connect for the
   * first time on this PAL, it misread our EAGAIN as something other
   * than "still connecting" and moved on to send() before the TCP
   * handshake had actually finished, which the OS then correctly
   * refused with ENOTCONN ("Transport endpoint is not connected"). */
  error = winsock.WSAGetLastError();
  if (error == CRT_WSAEWOULDBLOCK) {
    return -EINPROGRESS;
  }
  return -map_wsa_error(error);
}

long __crt_sys_sendto(
    int sockfd,
    const void* buf,
    unsigned long len,
    int flags,
    const void* dest_addr,
    unsigned int addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int result;
  /* MSG_NOSIGNAL (this project's own <sys/socket.h> declares it
   * unconditionally on every host, same policy as SOCK_CLOEXEC/eventfd()
   * above, so portable send()-then-suppress-SIGPIPE code keeps compiling
   * everywhere) tells a real POSIX send() "never raise SIGPIPE for this
   * call even if the peer already reset the connection" -- curl's own
   * cf-socket.c ORs it into every send() once its configure detects the
   * macro exists, unconditionally, on every OS. Real Winsock has no
   * such flag and no SIGPIPE-on-broken-socket behavior to suppress in
   * the first place (a broken connection already just surfaces as a
   * normal WSAECONNRESET/WSAECONNABORTED return, never a signal) --
   * passing the raw bit straight through makes winsock.send()/sendto()
   * itself fail outright with WSAEOPNOTSUPP (10045), confirmed for real:
   * curl's first real TCP data send on this exact PAL got a hard
   * WSAEOPNOTSUPP here (DNS and the non-blocking-connect completion
   * path, see poll_socket()'s own comment, both already worked fine by
   * this point), surfaced through curl as a generic, misleading
   * CURLE_SEND_ERROR ("Failed sending data to the peer"). Strip the bit
   * before calling Winsock, matching the SOCK_CLOEXEC handling in
   * __crt_sys_socket() above -- dropping it changes nothing about actual
   * behavior here since Windows sockets never raise SIGPIPE regardless. */
  flags &= ~MSG_NOSIGNAL;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (crt_seq_is_seqpacket(sockfd)) {
    return crt_seq_send_buffer(sockfd, buf, len, flags);
  }
  __crt_windows_demand_commit(buf, len);
  if (dest_addr == 0) {
    /* libc/src/socket.c's send() calls this with dest_addr=0/addrlen=0
     * (POSIX send(fd, buf, len, flags) == sendto(fd, buf, len, flags,
     * NULL, 0) on a connected socket). winsock.send() is the real,
     * canonical, always-supported Winsock API for a connection-oriented
     * socket, unlike sendto(), which is really shaped for connectionless
     * (UDP) use and only loosely documented for a NULL target on TCP --
     * calling it directly here instead of going through sendto() with a
     * NULL target avoids relying on that looser guarantee at all. Found
     * while chasing a real WSAENOTCONN curl hit here (see
     * map_wsa_send_recv_error()'s own comment for the actual root
     * cause and fix -- this NULL-target hygiene fix on its own was NOT
     * sufficient to resolve that bug, confirmed directly: the failure
     * reproduced identically either way). Kept anyway as the more
     * correct, better-defined call for this case. An explicit
     * destination (real sendto()/sendmsg() on a datagram socket) still
     * goes through winsock.sendto() below, unaffected either way. */
    result = winsock.send(socket_handle, (const char*)buf, (int)len, flags);
  } else {
    unsigned char storage[CRT_SOCKADDR_STORAGE_SIZE];
    const void* native;
    int native_len;
    long prepared = sockaddr_prepare(dest_addr, addrlen, storage, &native, &native_len);

    if (prepared < 0) {
      return prepared;
    }
    result = winsock.sendto(
        socket_handle,
        (const char*)buf,
        (int)len,
        flags,
        (const struct sockaddr*)native,
        native_len);
  }
  return result == SOCKET_ERROR ? -map_wsa_send_recv_error(sockfd, winsock.WSAGetLastError()) : result;
}

long __crt_sys_recvfrom(
    int sockfd,
    void* buf,
    unsigned long len,
    int flags,
    void* src_addr,
    unsigned int* addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int inout_len = addrlen != 0 ? (int)*addrlen : 0;
  int result;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (crt_seq_is_seqpacket(sockfd)) {
    long received = crt_seq_recv_buffer(sockfd, buf, len, flags);

    if (received >= 0 && addrlen != 0) {
      *addrlen = 0;
    }
    return received;
  }
  __crt_windows_demand_commit(buf, len);
  if (src_addr == 0) {
    /* Same NULL-target hygiene fix as __crt_sys_sendto() above,
     * mirrored here for recv(): libc/src/socket.c's recv() calls this
     * with src_addr=0/addrlen=0 -- call the real, connection-oriented-
     * native winsock.recv() instead of winsock.recvfrom() with a NULL
     * source, for the same reasons (see that function's own comment). */
    result = winsock.recv(socket_handle, (char*)buf, (int)len, flags);
  } else {
    result = winsock.recvfrom(
        socket_handle,
        (char*)buf,
        (int)len,
        flags,
        (struct sockaddr*)src_addr,
        addrlen != 0 ? &inout_len : 0);
  }
  if (result == SOCKET_ERROR) {
    return -map_wsa_send_recv_error(sockfd, winsock.WSAGetLastError());
  }
  if (addrlen != 0) {
    *addrlen = (unsigned int)inout_len;
    sockaddr_from_winsock(src_addr, inout_len);
  }
  return result;
}

/* See sys/socket.h's own comment on sendmsg()/recvmsg(): Windows has no
 * SCM_RIGHTS-equivalent fd-passing mechanism for AF_UNIX sockets at all
 * (cross-process handle sharing on Windows is DuplicateHandle()-based, a
 * completely different, PID-targeted model, not a socket-ancillary-data
 * one). Detect an SCM_RIGHTS control message up front and fail loudly and
 * immediately with -ENOTSUP rather than silently sending/receiving only
 * the data half of the message and dropping the fds the caller actually
 * needed transferred. */
static int windows_msg_control_has_scm_rights(const struct msghdr* msg) {
  struct msghdr scan;
  struct cmsghdr* cmsg;

  if (msg->msg_control == 0 || msg->msg_controllen < sizeof(struct cmsghdr)) {
    return 0;
  }
  scan = *msg;
  for (cmsg = CMSG_FIRSTHDR(&scan); cmsg != 0; cmsg = CMSG_NXTHDR(&scan, cmsg)) {
    if (cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS) {
      return 1;
    }
  }
  return 0;
}

long __crt_sys_sendmsg(int sockfd, const struct msghdr* msg, int flags) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  unsigned char name_storage[CRT_SOCKADDR_STORAGE_SIZE];
  const void* name_native = 0;
  int name_native_len = 0;
  size_t total = 0;
  size_t i;
  char* buffer;
  char* cursor;
  int result;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (msg == 0) {
    return -EFAULT;
  }
  if (crt_seq_is_seqpacket(sockfd)) {
    return crt_seq_sendmsg(sockfd, msg, flags);
  }
  if (windows_msg_control_has_scm_rights(msg)) {
    return -ENOTSUP;
  }
  if (msg->msg_name != 0) {
    long prepared = sockaddr_prepare(msg->msg_name, msg->msg_namelen, name_storage, &name_native, &name_native_len);

    if (prepared < 0) {
      return prepared;
    }
  }

  /* Winsock has no plain sendmsg(); gather every iovec segment into one
   * contiguous buffer and issue a single send()/sendto() call instead of
   * one call per segment -- a datagram socket's message boundary would
   * otherwise silently split into multiple separate datagrams, which a
   * real single sendmsg() call never does. */
  for (i = 0; i < msg->msg_iovlen; ++i) {
    total += msg->msg_iov[i].iov_len;
  }
  if (total == 0) {
    result = msg->msg_name != 0
                 ? winsock.sendto(
                       socket_handle, "", 0, flags, (const struct sockaddr*)name_native, name_native_len)
                 : winsock.send(socket_handle, "", 0, flags);
    return result == SOCKET_ERROR ? -map_wsa_send_recv_error(sockfd, winsock.WSAGetLastError())
                                   : result;
  }

  buffer = (char*)malloc(total);
  if (buffer == 0) {
    return -ENOMEM;
  }
  cursor = buffer;
  for (i = 0; i < msg->msg_iovlen; ++i) {
    memcpy(cursor, msg->msg_iov[i].iov_base, msg->msg_iov[i].iov_len);
    cursor += msg->msg_iov[i].iov_len;
  }

  result = msg->msg_name != 0
               ? winsock.sendto(
                     socket_handle, buffer, (int)total, flags, (const struct sockaddr*)name_native,
                     name_native_len)
               : winsock.send(socket_handle, buffer, (int)total, flags);
  free(buffer);

  return result == SOCKET_ERROR ? -map_wsa_send_recv_error(sockfd, winsock.WSAGetLastError()) : result;
}

long __crt_sys_recvmsg(int sockfd, struct msghdr* msg, int flags) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  size_t total = 0;
  size_t i;
  char* buffer;
  char* cursor;
  int inout_len;
  int result;
  size_t remaining;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (msg == 0) {
    return -EFAULT;
  }
  if (crt_seq_is_seqpacket(sockfd)) {
    return crt_seq_recvmsg(sockfd, msg, flags);
  }
  if (windows_msg_control_has_scm_rights(msg)) {
    return -ENOTSUP;
  }

  for (i = 0; i < msg->msg_iovlen; ++i) {
    total += msg->msg_iov[i].iov_len;
  }
  msg->msg_controllen = 0;
  msg->msg_flags = 0;
  if (total == 0) {
    return 0;
  }

  buffer = (char*)malloc(total);
  if (buffer == 0) {
    return -ENOMEM;
  }
  inout_len = msg->msg_name != 0 ? (int)msg->msg_namelen : 0;
  result = msg->msg_name != 0
               ? winsock.recvfrom(
                     socket_handle, buffer, (int)total, flags,
                     (struct sockaddr*)msg->msg_name, &inout_len)
               : winsock.recv(socket_handle, buffer, (int)total, flags);
  if (result == SOCKET_ERROR) {
    free(buffer);
    return -map_wsa_send_recv_error(sockfd, winsock.WSAGetLastError());
  }
  if (msg->msg_name != 0) {
    msg->msg_namelen = (unsigned int)inout_len;
    sockaddr_from_winsock(msg->msg_name, inout_len);
  }

  /* Scatter the received bytes back out across the caller's iovec
   * segments, mirroring how the gather side of __crt_sys_sendmsg()
   * combines them. */
  cursor = buffer;
  remaining = (size_t)result;
  for (i = 0; i < msg->msg_iovlen && remaining > 0; ++i) {
    size_t chunk = msg->msg_iov[i].iov_len < remaining ? msg->msg_iov[i].iov_len : remaining;

    memcpy(msg->msg_iov[i].iov_base, cursor, chunk);
    cursor += chunk;
    remaining -= chunk;
  }
  free(buffer);
  return result;
}

long __crt_sys_getsockname(int sockfd, void* addr, unsigned int* addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int len = addrlen != 0 ? (int)*addrlen : 0;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (winsock.getsockname(socket_handle, (struct sockaddr*)addr, &len) == SOCKET_ERROR) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  if (addrlen != 0) {
    *addrlen = (unsigned int)len;
    sockaddr_from_winsock(addr, len);
  }
  return 0;
}

long __crt_sys_getpeername(int sockfd, void* addr, unsigned int* addrlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int len = addrlen != 0 ? (int)*addrlen : 0;

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (winsock.getpeername == 0) {
    return -ENOSYS;
  }
  if (winsock.getpeername(socket_handle, (struct sockaddr*)addr, &len) == SOCKET_ERROR) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  if (addrlen != 0) {
    *addrlen = (unsigned int)len;
    sockaddr_from_winsock(addr, len);
  }
  return 0;
}

long __crt_sys_setsockopt(int sockfd, int level, int optname, const void* optval, unsigned int optlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int native_option;
  unsigned short linger[2];

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  native_option = translate_socket_option(level, optname);
  if (native_option < 0) {
    return -ENOPROTOOPT;
  }
  if (is_linger_option(level, optname)) {
    const int* given = (const int*)optval;

    if (optval == 0 || optlen < 2 * sizeof(int)) {
      return -EINVAL;
    }
    linger[0] = (unsigned short)(given[0] != 0);
    linger[1] = (unsigned short)given[1];
    optval = linger;
    optlen = sizeof(linger);
  }
  return winsock.setsockopt(
             socket_handle,
             translate_socket_level(level),
             native_option,
             (const char*)optval,
             (int)optlen) == SOCKET_ERROR
             ? -map_wsa_error(winsock.WSAGetLastError())
             : 0;
}

long __crt_sys_getsockopt(int sockfd, int level, int optname, void* optval, unsigned int* optlen) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int ws_optlen;
  int native_option;
  unsigned short linger[2];

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  if (optlen == 0) {
    return -EFAULT;
  }
  native_option = translate_socket_option(level, optname);
  if (native_option < 0) {
    return -ENOPROTOOPT;
  }
  if (level == CRT_PUBLIC_SOL_SOCKET && optname == CRT_PUBLIC_SO_TYPE && crt_seq_is_seqpacket(sockfd)) {
    if (optval == 0 || *optlen < sizeof(int)) {
      return -EINVAL;
    }
    *(int*)optval = CRT_PUBLIC_SOCK_SEQPACKET;
    *optlen = sizeof(int);
    return 0;
  }
  if (is_linger_option(level, optname)) {
    int* out = (int*)optval;

    ws_optlen = sizeof(linger);
    if (winsock.getsockopt(socket_handle, translate_socket_level(level), native_option, (char*)linger,
                           &ws_optlen) == SOCKET_ERROR) {
      return -map_wsa_error(winsock.WSAGetLastError());
    }
    if (optval == 0 || *optlen < 2 * sizeof(int)) {
      return -EINVAL;
    }
    out[0] = linger[0];
    out[1] = linger[1];
    *optlen = 2 * sizeof(int);
    return 0;
  }
  ws_optlen = (int)*optlen;
  if (winsock.getsockopt(
          socket_handle,
          translate_socket_level(level),
          native_option,
          (char*)optval,
          &ws_optlen) == SOCKET_ERROR) {
    return -map_wsa_error(winsock.WSAGetLastError());
  }
  *optlen = (unsigned int)ws_optlen;
  return 0;
}

long __crt_sys_shutdown(int sockfd, int how) {
  SOCKET socket_handle = get_fd_socket(sockfd);
  int mapped_how =
      how == CRT_PUBLIC_SHUT_RD ? SD_RECEIVE : (how == CRT_PUBLIC_SHUT_WR ? SD_SEND : SD_BOTH);

  if (socket_handle == INVALID_SOCKET) {
    return -EBADF;
  }
  return winsock.shutdown(socket_handle, mapped_how) == SOCKET_ERROR
             ? -map_wsa_error(winsock.WSAGetLastError())
             : 0;
}

long __crt_sys_realpath_path(const char* path, char* resolved_path, unsigned long size) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD result = GetFullPathNameA(host_path, (DWORD)size, resolved_path, 0);

  if (result == 0) {
    return fail_last_error();
  }
  if (result >= (DWORD)size) {
    return -ERANGE;
  }
  return 0;
}

static long normalize_final_handle_path(char* path, unsigned long size) {
  static const char dos_prefix[] = "\\\\?\\";
  static const char unc_prefix[] = "\\\\?\\UNC\\";
  size_t prefix_len;
  size_t path_len;

  if (strncmp(path, unc_prefix, sizeof(unc_prefix) - 1) == 0) {
    prefix_len = sizeof(unc_prefix) - 1;
    path_len = strlen(path + prefix_len);
    if (path_len + 3 > size) {
      return -ERANGE;
    }
    memmove(path + 2, path + prefix_len, path_len + 1);
    path[0] = '\\';
    path[1] = '\\';
    return 0;
  }
  if (strncmp(path, dos_prefix, sizeof(dos_prefix) - 1) == 0) {
    prefix_len = sizeof(dos_prefix) - 1;
    memmove(path, path + prefix_len, strlen(path + prefix_len) + 1);
  }
  return 0;
}

long __crt_sys_realpath_fd(int fd, char* resolved_path, unsigned long size) {
  HANDLE handle = get_fd_handle(fd);
  DWORD result;

  if (resolved_path == 0 || size == 0) {
    return -EINVAL;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  result = GetFinalPathNameByHandleA(handle, resolved_path, (DWORD)size, 0);
  if (result == 0) {
    return fail_last_error();
  }
  if (result >= (DWORD)size) {
    return -ERANGE;
  }
  return normalize_final_handle_path(resolved_path, size);
}

/* Symbolic-link-flavored REPARSE_DATA_BUFFER, field-for-field per real
 * winnt.h (only the SymbolicLinkReparseBuffer arm of the real union --
 * MountPointReparseBuffer/GenericReparseBuffer are never reached here
 * since a mismatched ReparseTag is rejected below before this layout is
 * interpreted). Offsets/lengths are in BYTES from the start of
 * PathBuffer, since the on-disk buffer stores raw UTF-16 code units. */
struct crt_reparse_data_buffer_symlink {
  DWORD ReparseTag;
  WORD ReparseDataLength;
  WORD Reserved;
  WORD SubstituteNameOffset;
  WORD SubstituteNameLength;
  WORD PrintNameOffset;
  WORD PrintNameLength;
  DWORD Flags;
  uint16_t PathBuffer[1];
};

/* readlink(): this project's own __crt_sys_symlink() only ever needed to
 * *create* a link (unblocking a Makefile's `ln -s libfoo.so.1.2.3
 * libfoo.so` SONAME step); reading one back out went unimplemented until
 * a real, reproducible need showed up -- toybox's dirtree.c (shared by
 * `rm`/`ls`/every applet that walks a directory) calls readlinkat() on
 * every symlink entry it visits to populate `try->symlink`, so leaving
 * this as -ENOSYS broke something as basic as `rm -f` on a directory
 * containing a symlink (observed for real: rebuilding zlib's shared
 * library, whose install step re-creates the libz.so/libz.so.1 SONAME
 * symlinks on every rebuild, so `rm -f` has to remove the *existing*
 * ones first -- toybox reported "Function not implemented", tracing
 * straight back to this stub via readlinkat() -> readlink() ->
 * __crt_sys_readlink()).
 *
 * Opens the link itself (FILE_FLAG_OPEN_REPARSE_POINT -- without it,
 * CreateFileA transparently follows the link to its target instead, the
 * opposite of what readlink() means), reads the reparse point out via
 * DeviceIoControl(FSCTL_GET_REPARSE_POINT), and extracts PrintName (the
 * human-facing target string CreateSymbolicLinkA was actually given --
 * as opposed to SubstituteName, which may carry an NT-namespace \??\
 * prefix for absolute targets) rather than reconstructing it. */
long __crt_sys_readlink(const char* path, char* buf, unsigned long size) {
  char translated_path[4096];
  const char* host_path;
  HANDLE handle;
  unsigned char* reparse_buffer;
  struct crt_reparse_data_buffer_symlink* symlink_buffer;
  DWORD bytes_returned = 0;
  long result;
  int converted;

  if (path == 0 || buf == 0) {
    return -EINVAL;
  }
  if (strcmp(path, "/proc/self/exe") == 0) {
    /* What Linux answers for the link: the running executable's absolute path, truncated to the
     * buffer and not NUL-terminated. Spelled with forward slashes, as every path a CRT program
     * handles (and as ProcessLauncher's sibling lookup in WebKit expects). */
    char exe[4096];
    DWORD exe_length = GetModuleFileNameA(0, exe, sizeof(exe));
    DWORD index;

    if (exe_length == 0 || exe_length >= sizeof(exe)) {
      return -ENOENT;
    }
    for (index = 0; index < exe_length; ++index) {
      if (exe[index] == '\\') {
        exe[index] = '/';
      }
    }
    if (exe_length > size) {
      exe_length = (DWORD)size;
    }
    memcpy(buf, exe, exe_length);
    return (long)exe_length;
  }
  host_path = translate_path_for_host(path, translated_path);
  if (host_path == 0) {
    return -EINVAL;
  }
  handle = CreateFileA(host_path, GENERIC_READ,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0,
                       OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS |
                           FILE_FLAG_OPEN_REPARSE_POINT,
                       0);
  if (handle == INVALID_HANDLE_VALUE) {
    return fail_last_error();
  }

  reparse_buffer = (unsigned char*)malloc(MAXIMUM_REPARSE_DATA_BUFFER_SIZE);
  if (reparse_buffer == 0) {
    CloseHandle(handle);
    return -ENOMEM;
  }
  if (!DeviceIoControl(handle, FSCTL_GET_REPARSE_POINT, 0, 0, reparse_buffer,
                       MAXIMUM_REPARSE_DATA_BUFFER_SIZE, &bytes_returned, 0)) {
    result = fail_last_error();
    free(reparse_buffer);
    CloseHandle(handle);
    return result;
  }
  CloseHandle(handle);

  symlink_buffer = (struct crt_reparse_data_buffer_symlink*)reparse_buffer;
  if (symlink_buffer->ReparseTag != IO_REPARSE_TAG_SYMLINK) {
    /* Not a symlink (e.g. a mount-point/junction reparse point) --
     * EINVAL matches POSIX readlink() on a non-symlink path. */
    free(reparse_buffer);
    return -EINVAL;
  }

  {
    const unsigned char* path_buffer_bytes = (const unsigned char*)symlink_buffer->PathBuffer;
    const uint16_t* print_name =
        (const uint16_t*)(path_buffer_bytes + symlink_buffer->PrintNameOffset);
    int print_name_wchars = symlink_buffer->PrintNameLength / 2;
    /* Converting straight into the caller's buf (sized `size`) made
     * WideCharToMultiByte() fail outright (0, ERROR_INSUFFICIENT_BUFFER)
     * whenever the real target didn't fit -- but POSIX readlink() never
     * fails for that reason, it silently truncates to `size` bytes and
     * returns however much it actually wrote (which can equal `size`,
     * the caller's own signal to retry with a bigger buffer -- exactly
     * the growth-loop toybox's own xreadlinkat()/xreadlink() use, and
     * the same contract this project's raw Linux readlink(2) passthrough
     * already provides). Convert into an unbounded temporary buffer
     * first (worst case: MAXIMUM_REPARSE_DATA_BUFFER_SIZE/2 UTF-16 code
     * units, converted 1:1 or wider into UTF-8 -- MAXIMUM_REPARSE_DATA_
     * BUFFER_SIZE bytes is always enough headroom), then copy/truncate
     * into the real caller-sized buf ourselves. */
    char full_narrow[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];

    converted = WideCharToMultiByte(0, 0, print_name, print_name_wchars, full_narrow,
                                    (int)sizeof(full_narrow), 0, 0);
    if (converted <= 0) {
      long result = fail_last_error();
      free(reparse_buffer);
      return result;
    }
    if ((unsigned long)converted > size) {
      converted = (int)size;
    }
    memcpy(buf, full_narrow, (size_t)converted);
  }
  free(reparse_buffer);
  return converted;
}

long __crt_sys_symlink(const char* target, const char* linkpath) {
  char translated_link[4096];
  char translated_target[4096];
  const char* host_link;
  const char* host_target;
  DWORD flags = SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
  DWORD target_attrs;

  if (target == 0 || linkpath == 0) {
    return -EINVAL;
  }
  host_link = translate_path_for_host(linkpath, translated_link);
  host_target = translate_path_for_host(target, translated_target);
  if (host_link == 0 || host_target == 0) {
    return -EINVAL;
  }

  /* CreateSymbolicLinkA needs to know up front whether the link points at a
   * directory or a file -- the reparse point it creates is tagged one way
   * or the other. POSIX symlink() carries no such distinction, and the
   * target need not even exist yet (e.g. SONAME-style "ln -s libfoo.so.1.2.3
   * libfoo.so" links some Makefiles create), so this is only a best-effort
   * probe: if the target currently resolves (relative to the process's
   * current directory, same as a relative target would resolve for the
   * link itself) to a directory, tag the link as a directory link;
   * otherwise -- including "doesn't exist yet" -- default to a file link,
   * which is also CreateSymbolicLinkA's own default. */
  target_attrs = GetFileAttributesA(host_target);
  if (target_attrs != INVALID_FILE_ATTRIBUTES && (target_attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    flags |= SYMBOLIC_LINK_FLAG_DIRECTORY;
  }

  {
    int attempt;

    for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
      if (CreateSymbolicLinkA(host_link, host_target, flags)) {
        return 0;
      }
      if (!windows_is_delete_race_error(GetLastError())) {
        break;
      }
      Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
    }
    return fail_last_error();
  }
}

/* link(): real POSIX hard link, backed by the real Windows equivalent
 * (CreateHardLinkA -- an NTFS feature, not a reparse point/emulation the
 * way symlink() above needs). Unlike CreateSymbolicLinkA, argument order
 * is (newpath, oldpath) -- the new link name comes first. Was a plain
 * ENOTSUP stub in libc/src/fd.c's linkat() (every host, not just Windows)
 * until toybox's `link` applet needed it for real; see that fix and the
 * new __crt_sys_link trampolines in libc/src/arch/linux and
 * libc/src/arch/macos's own per-arch syscall.S files for the other two
 * hosts. */
long __crt_sys_link(const char* oldpath, const char* newpath) {
  char translated_new[4096];
  char translated_old[4096];
  const char* host_new;
  const char* host_old;
  int attempt;

  if (oldpath == 0 || newpath == 0) {
    return -EINVAL;
  }
  host_new = translate_path_for_host(newpath, translated_new);
  host_old = translate_path_for_host(oldpath, translated_old);
  if (host_new == 0 || host_old == 0) {
    return -EINVAL;
  }
  /* Same delete-pending/handle-timing race window as CreateSymbolicLinkA/
   * CreateFileA(O_CREAT) above -- reuse the same retry policy. */
  for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
    if (CreateHardLinkA(host_new, host_old, 0)) {
      return 0;
    }
    if (!windows_is_delete_race_error(GetLastError())) {
      break;
    }
    Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
  }
  return fail_last_error();
}

static long stat_from_handle(HANDLE handle, struct stat* st) {
  struct crt_by_handle_file_information info;
  uint64_t size;

  if (!GetFileInformationByHandle(handle, &info)) {
    return fail_last_error();
  }
  memset(st, 0, sizeof(*st));
  st->st_dev = info.volume_serial_number;
  st->st_ino = ((uint64_t)info.file_index_high << 32) | info.file_index_low;
  st->st_nlink = info.number_of_links;
  st->st_uid = (unsigned int)__crt_sys_geteuid();
  st->st_gid = 0;
  if ((info.file_attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
    st->st_mode = S_IFDIR | S_IRWXU | S_IRWXG | S_IRWXO;
  } else {
    st->st_mode = S_IFREG | S_IRUSR | S_IRGRP | S_IROTH;
    if ((info.file_attributes & FILE_ATTRIBUTE_READONLY) == 0) {
      st->st_mode |= S_IWUSR | S_IWGRP | S_IWOTH;
    }
    if (windows_handle_looks_executable(handle)) {
      st->st_mode |= S_IXUSR | S_IXGRP | S_IXOTH;
    }
  }
  size = ((uint64_t)info.file_size_high << 32) | info.file_size_low;
  st->st_size = (off_t)size;
  st->st_blksize = 4096;
  st->st_blocks = (blkcnt_t)((size + 511) / 512);
  st->st_atime = filetime_to_time(&info.last_access_time);
  st->st_mtime = filetime_to_time(&info.last_write_time);
  st->st_ctime = filetime_to_time(&info.creation_time);
  st->st_atim.tv_sec = st->st_atime;
  st->st_atim.tv_nsec = 0;
  st->st_mtim.tv_sec = st->st_mtime;
  st->st_mtim.tv_nsec = 0;
  st->st_ctim.tv_sec = st->st_ctime;
  st->st_ctim.tv_nsec = 0;
  return 0;
}

static long stat_virtual_dev_null(struct stat* st) {
  if (st == 0) {
    return -EFAULT;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFCHR | S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  return 0;
}

static long stat_virtual_dev_tty(struct stat* st) {
  if (st == 0) {
    return -EFAULT;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFCHR | S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  st->st_nlink = 1;
  st->st_rdev = 1;
  st->st_blksize = 4096;
  return 0;
}

static long stat_virtual_dev_zero(struct stat* st) {
  if (st == 0) {
    return -EFAULT;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFCHR | S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  return 0;
}

/* fstat() on a pipe (anonymous or named) must never fall through to
 * stat_from_handle(), which calls windows_handle_looks_executable() to
 * guess S_IXUSR by seeking to offset 0 and ReadFile()-ing the first two
 * bytes looking for an "MZ"/"#!" signature. For a real seekable file
 * that's a harmless peek-and-rewind; for a pipe it is actively wrong on
 * two counts: SetFilePointerEx() on a pipe handle doesn't establish a
 * real position to "rewind" to (pipes aren't seekable), so the ReadFile()
 * call PERMANENTLY, DESTRUCTIVELY consumes up to 2 bytes from the pipe's
 * data stream with no way to put them back -- silently corrupting
 * whatever protocol is using the pipe (found via GNU Make's own
 * jobserver: fd_noinherit()'s fcntl(F_GETFD) is harmless, but
 * set_blocking()'s fcntl(F_GETFL)/fcntl(F_SETFL) both route through
 * fstat() in this project's generic fcntl() implementation
 * (libc/src/fd.c), reaching this exact path on the jobserver pipe's read
 * end right after jobserver_setup() has written its initial tokens into
 * it -- observed hanging outright under `-jN` with N as low as 2: with
 * only one token (one byte) in the pipe, ReadFile() blocks waiting for
 * the second byte the 2-byte read request asked for, since nothing else
 * will ever write to that pipe until jobserver_setup() itself returns).
 * Matches windows_ioctl_fionread_handle()'s existing FILE_TYPE_PIPE
 * handling (PeekNamedPipe(), never ReadFile()) -- this is the same class
 * of bug, just in fstat() instead of the FIONREAD ioctl. */
static long stat_virtual_pipe(struct stat* st) {
  if (st == 0) {
    return -EFAULT;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFIFO | S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  return 0;
}

/* Real Linux reports an eventfd fd as an anonymous inode (a regular-
 * file-shaped st_mode, not a char device or a FIFO) -- this is a
 * reasonable, honest approximation of that (exact anon_inode device/
 * inode numbers are not something any real caller of this project's
 * eventfd() should be relying on). */
static long stat_virtual_eventfd(struct stat* st) {
  if (st == 0) {
    return -EFAULT;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFREG | S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  return 0;
}

long __crt_sys_fstat(int fd, struct stat* st) {
  HANDLE handle;
  DWORD fstat_file_type;

  /* CRT_FD_KIND_URANDOM/CRT_FD_KIND_ZERO fds have no real HANDLE behind
   * them at all (fd_table[] just holds an arbitrary nonzero placeholder,
   * see CRT_FD_KIND_URANDOM's own comment) -- GetFileType() on that
   * placeholder would be operating on a value that was never a real
   * handle in the first place. Report each as the char device it is
   * instead of falling through to the handle-based path below. */
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_URANDOM) {
    return stat_virtual_dev_null(st);
  }
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_ZERO) {
    return stat_virtual_dev_zero(st);
  }
  /* CRT_FD_KIND_EVENTFD DOES have a real HANDLE (the Event object), but
   * it is not a CRT_FD_KIND_FILE one -- get_fd_handle() below only ever
   * returns those, so this needs its own branch too, same reasoning as
   * URANDOM/ZERO above (just for a different underlying reason). */
  if (fd >= 0 && fd < CRT_FD_TABLE_SIZE && fd_kind[fd] == CRT_FD_KIND_EVENTFD) {
    return stat_virtual_eventfd(st);
  }
  handle = get_fd_handle(fd);
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  fstat_file_type = GetFileType(handle);
  if (fstat_file_type == FILE_TYPE_CHAR) {
    return stat_virtual_dev_tty(st);
  }
  if (fstat_file_type == FILE_TYPE_PIPE) {
    return stat_virtual_pipe(st);
  }
  return stat_from_handle(handle, st);
}

long __crt_sys_isatty(int fd) {
  HANDLE handle = get_fd_handle(fd);
  DWORD file_type;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  file_type = GetFileType(handle);
  return file_type == FILE_TYPE_CHAR ? 1 : 0;
}

static long windows_ioctl_fionread_handle(HANDLE handle, int* value) {
  DWORD file_type;
  DWORD available = 0;

  if (value == 0) {
    return -EFAULT;
  }
  file_type = GetFileType(handle);
  if (file_type == FILE_TYPE_PIPE) {
    if (!PeekNamedPipe(handle, 0, 0, 0, &available, 0)) {
      return fail_last_error();
    }
    *value = (int)available;
    return 0;
  }
  if (file_type == FILE_TYPE_CHAR) {
    if (GetNumberOfConsoleInputEvents(handle, &available)) {
      *value = (int)available;
      return 0;
    }
    return -ENOTTY;
  }
  return -ENOTTY;
}

static long windows_ioctl_get_winsize(HANDLE handle, struct winsize* value) {
  struct crt_console_screen_buffer_info info;

  if (value == 0) {
    return -EFAULT;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR) {
    return -ENOTTY;
  }
  if (!GetConsoleScreenBufferInfo(handle, &info)) {
    return -ENOTTY;
  }
  value->ws_col = (unsigned short)(info.srWindow.Right - info.srWindow.Left + 1);
  value->ws_row = (unsigned short)(info.srWindow.Bottom - info.srWindow.Top + 1);
  value->ws_xpixel = 0;
  value->ws_ypixel = 0;
  return 0;
}

long __crt_sys_ioctl(int fd, unsigned long request, void* arg) {
  HANDLE handle;

  init_fd_table();
  if (fd < 0 || fd >= CRT_FD_TABLE_SIZE || fd_kind[fd] == CRT_FD_KIND_NONE ||
      fd_table[fd] == 0 ||
      fd_table[fd] == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (fd_kind[fd] == CRT_FD_KIND_SOCKET) {
    unsigned long available = 0;

    if (request != FIONREAD) {
      return -ENOTTY;
    }
    if (arg == 0) {
      return -EFAULT;
    }
    if (winsock.ioctlsocket((SOCKET)(uintptr_t)fd_table[fd], CRT_WS_FIONREAD, &available) ==
        SOCKET_ERROR) {
      return -map_wsa_error(winsock.WSAGetLastError());
    }
    *(int*)arg = (int)available;
    return 0;
  }
  if (fd_kind[fd] == CRT_FD_KIND_EVENTFD) {
    /* Real Linux FIONREAD on an eventfd reports sizeof(uint64_t) (8)
     * when the counter is nonzero, 0 otherwise -- the exact byte count
     * a read() would actually return right now, not the counter's own
     * value. */
    if (request != FIONREAD) {
      return -ENOTTY;
    }
    if (arg == 0) {
      return -EFAULT;
    }
    crt_spin_lock(&eventfd_lock);
    *(int*)arg = fd_eventfd_counter[fd] != 0 ? (int)sizeof(unsigned long long) : 0;
    crt_spin_unlock(&eventfd_lock);
    return 0;
  }

  handle = fd_table[fd];
  switch (request) {
    case FIONREAD:
      return windows_ioctl_fionread_handle(handle, (int*)arg);
    case TIOCGWINSZ:
      return windows_ioctl_get_winsize(handle, (struct winsize*)arg);
    case TIOCSWINSZ:
      return GetFileType(handle) == FILE_TYPE_CHAR ? -ENOTSUP : -ENOTTY;
    default:
      return -ENOTTY;
  }
}

long __crt_sys_tcgetattr(int fd, struct termios* termios_p) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  if (termios_p == 0) {
    return -EFAULT;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  /* See fd_termios_shadow's own comment: once tcsetattr() has stored a
   * value for this fd, echo it back verbatim for full round-trip fidelity
   * instead of re-deriving a fresh default every call. */
  if (fd_termios_shadow_valid[fd]) {
    *termios_p = fd_termios_shadow[fd];
    return 0;
  }
  memset(termios_p, 0, sizeof(*termios_p));
  termios_p->c_iflag = ICRNL | IXON;
  termios_p->c_oflag = OPOST | ONLCR;
  termios_p->c_cflag = CREAD | CS8;
  if ((mode & CRT_ENABLE_PROCESSED_INPUT) != 0) {
    termios_p->c_lflag |= ISIG | IEXTEN;
  }
  if ((mode & CRT_ENABLE_LINE_INPUT) != 0) {
    termios_p->c_lflag |= ICANON;
  }
  if ((mode & CRT_ENABLE_ECHO_INPUT) != 0) {
    termios_p->c_lflag |= ECHO | ECHOE | ECHOK;
  }
  termios_p->c_ispeed = B38400;
  termios_p->c_ospeed = B38400;
  return 0;
}

long __crt_sys_tcsetattr(int fd, const struct termios* termios_p) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  if (termios_p == 0) {
    return -EFAULT;
  }
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  if ((termios_p->c_lflag & ISIG) != 0) {
    mode |= CRT_ENABLE_PROCESSED_INPUT;
  } else {
    mode &= ~CRT_ENABLE_PROCESSED_INPUT;
  }
  if ((termios_p->c_lflag & ICANON) != 0) {
    mode |= CRT_ENABLE_LINE_INPUT;
  } else {
    mode &= ~CRT_ENABLE_LINE_INPUT;
  }
  if ((termios_p->c_lflag & ECHO) != 0) {
    mode |= CRT_ENABLE_ECHO_INPUT;
  } else {
    mode &= ~CRT_ENABLE_ECHO_INPUT;
  }
  if (!SetConsoleMode(handle, mode)) {
    return fail_last_error();
  }
  /* Persist the exact request so a later tcgetattr() on this fd can
   * return it verbatim -- see fd_termios_shadow's own comment. */
  fd_termios_shadow[fd] = *termios_p;
  fd_termios_shadow_valid[fd] = 1;
  return 0;
}

/* tcdrain()/tcflow()/tcflush()/tcsendbreak() on Windows: until this point
 * these were pure isatty()-check-then-no-op stubs in libc/src/termios.c
 * (Windows was never one of that dispatcher's real-implementation
 * branches, only Linux/macOS were) -- the exact same class of round-trip/
 * no-real-backing bug already found and fixed for tcgetattr()/tcsetattr()
 * above, and for Linux's/macOS's own tcdrain/tcflow/tcflush/tcsendbreak
 * (libc/src/arch/{linux,macos}/common/termios.c, real ioctl-backed).
 *
 * A Windows console isn't a real BSD/Linux tty line discipline, though --
 * it has no serial-line-shaped concepts of a transmit queue to drain,
 * software/hardware flow control to pause/resume, or a break condition to
 * assert. So this isn't a 1:1 ioctl port the way the Linux/macOS versions
 * are: tcdrain() and tcflush()'s input side map onto real, meaningful
 * Win32 calls (FlushFileBuffers()/FlushConsoleInputBuffer()); tcflow()
 * and tcsendbreak() have no Windows console equivalent at all and stay
 * honest no-ops (once a real tty fd is confirmed) -- matching this
 * project's existing TIOCSWINSZ precedent: declare the real POSIX
 * surface, document what a console genuinely can't back, don't fake it.
 * See docs/porting/bionic_libc_gaps.md and HISTORY.md's 2026-08-17 entry. */
long __crt_sys_tcdrain(int fd) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  /* The real Win32 call for "block until all written data has reached the
   * device" -- WriteConsole()/WriteFile() to a console are already
   * synchronous with no internal buffering layer to drain, so this is
   * expected to return almost immediately, but it's the actually-correct
   * API to call for the real semantics, not a no-op stand-in for one. */
  if (!FlushFileBuffers(handle)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_tcflow(int fd, int action) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  (void)action;
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  /* No Windows console API pauses/resumes input or output transmission
   * the way TIOCSTART/TIOCSTOP/TIOCIXON/TIOCIXOFF do for a real tty --
   * see this function's own file-level comment above. */
  return 0;
}

long __crt_sys_tcflush(int fd, int queue_selector) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  if (queue_selector == TCIFLUSH || queue_selector == TCIOFLUSH) {
    /* The real Win32 call for "discard data received but not read" --
     * discards every unread console input record, exactly POSIX
     * tcflush(TCIFLUSH) semantics, not a no-op stand-in. */
    if (!FlushConsoleInputBuffer(handle)) {
      return fail_last_error();
    }
  }
  /* TCOFLUSH ("discard data written but not transmitted") has no
   * meaningful Windows console counterpart -- console output isn't queued
   * the way a real serial line's output buffer is, so there's genuinely
   * nothing to discard; succeeding with no observable effect is the
   * honest behavior for that case, not a stub. */
  return 0;
}

long __crt_sys_tcsendbreak(int fd, int duration) {
  HANDLE handle = get_fd_handle(fd);
  DWORD mode = 0;

  (void)duration;
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  if (GetFileType(handle) != FILE_TYPE_CHAR || !GetConsoleMode(handle, &mode)) {
    return -ENOTTY;
  }
  /* No Windows console equivalent of a serial break condition either --
   * see this function's own file-level comment above. */
  return 0;
}

long __crt_sys_stat_path(const char* path, struct stat* st) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  HANDLE handle;
  DWORD attrs;
  long result;

  if (path_is_dev_null(path)) {
    return stat_virtual_dev_null(st);
  }
  if (path_is_dev_tty(path)) {
    return stat_virtual_dev_tty(st);
  }
  if (path_is_dev_zero(path)) {
    return stat_virtual_dev_zero(st);
  }
  {
    char with_exe[4096];
    const char* fallback = windows_exe_suffix_fallback(host_path, with_exe, sizeof(with_exe));

    if (fallback != 0) {
      host_path = fallback;
    }
  }
  handle = CreateFileA(host_path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS, 0);
  if (handle == INVALID_HANDLE_VALUE) {
    return fail_last_error();
  }
  result = stat_from_handle(handle, st);
  CloseHandle(handle);
  attrs = GetFileAttributesA(host_path);
  if (result == 0 && S_ISREG(st->st_mode) && attrs != INVALID_FILE_ATTRIBUTES &&
      windows_path_is_executable_file(host_path, attrs)) {
    st->st_mode |= S_IXUSR | S_IXGRP | S_IXOTH;
  }
  return result;
}

long __crt_sys_lstat_path(const char* path, struct stat* st) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD attrs;
  HANDLE handle;
  long result;

  attrs = GetFileAttributesA(host_path);
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    return fail_last_error();
  }
  /* GetFileAttributesA() itself never follows a reparse point -- it
   * always reports the link's own attributes (including
   * FILE_ATTRIBUTE_REPARSE_POINT), never the target's. If this isn't a
   * symlink at all, the existing stat() path (which legitimately does
   * want to follow real files/dirs) is unchanged. */
  if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
    return __crt_sys_stat_path(path, st);
  }
  /* It IS a symlink: this used to unconditionally call
   * __crt_sys_stat_path() first, which opens via a plain CreateFileA()
   * (no FILE_FLAG_OPEN_REPARSE_POINT) -- Windows transparently follows
   * the link to its target for that call, exactly the opposite of what
   * lstat() means. For a DANGLING symlink (a perfectly normal, valid
   * case -- e.g. autoconf's own `ln -s conf$$.file conf$$.dir` "does ln
   * -s work" probe deliberately creates one) that follow-through open
   * fails outright, so lstat() itself failed even though the symlink
   * unquestionably exists and lstat() is specifically the call that's
   * supposed to work on it regardless of whether the target does --
   * confirmed for real: `ls -la`/`rm -f` on such a link both failed
   * with a bare "Input/output error", the generic fallback
   * map_windows_error() gives an unrecognized Windows error code,
   * because the underlying open-and-follow attempt was failing on
   * every single caller that ever needed to lstat() a dangling link at
   * all, not just this one autoconf probe. Fixed by opening the link
   * itself via FILE_FLAG_OPEN_REPARSE_POINT (the same flag
   * __crt_sys_readlink() already uses for the same reason) instead of
   * following it, so a dangling target no longer matters. */
  handle = CreateFileA(host_path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       0, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS |
                           FILE_FLAG_OPEN_REPARSE_POINT,
                       0);
  if (handle == INVALID_HANDLE_VALUE) {
    return fail_last_error();
  }
  result = stat_from_handle(handle, st);
  CloseHandle(handle);
  if (result != 0) {
    return result;
  }
  st->st_mode = (st->st_mode & ~S_IFMT) | S_IFLNK;
  return 0;
}

long __crt_sys_unlink(const char* path) {
  char translated_path[4096];
  const char* host_path = translate_path_for_host(path, translated_path);
  DWORD attrs;
  int attempt;

  /* DeleteFileA rejects a directory symbolic link with ACCESS_DENIED even
   * though POSIX unlink() removes the link itself, not the directory it
   * targets. Windows marks that object as both DIRECTORY and REPARSE_POINT;
   * RemoveDirectoryA removes the directory-link entry without following it.
   * This is not ordinary rmdir semantics: require REPARSE_POINT explicitly
   * so unlink("real-directory") continues through DeleteFileA and fails. */
  attrs = GetFileAttributesA(host_path);
  if (attrs != INVALID_FILE_ATTRIBUTES &&
      (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ==
          (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) {
    for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
      if (RemoveDirectoryA(host_path)) {
        return 0;
      }
      if (!windows_is_delete_race_error(GetLastError())) {
        break;
      }
      Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
    }
    return fail_last_error();
  }

  /* Same delete-pending/handle-timing race as __crt_sys_symlink()'s own
   * retry above (see that function's comment) -- a lingering scanner/
   * handle on this exact path can make DeleteFileA() itself report
   * ERROR_SHARING_VIOLATION/ERROR_ACCESS_DENIED for the same short
   * window, independent of whatever create call follows it. */
  for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
    if (DeleteFileA(host_path)) {
      return 0;
    }
    if (!windows_is_delete_race_error(GetLastError())) {
      break;
    }
    Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
  }
  return fail_last_error();
}

/* SetFileInformationByHandle()'s own FILE_RENAME_INFO/FILE_RENAME_INFO_EX
 * struct, declared locally the same way this file's other Win32
 * structures are (e.g. struct crt_startupinfo mirroring STARTUPINFOA) --
 * field order/types match the real struct exactly, so the compiler's own
 * normal alignment rules land on the same offsets the real API expects.
 * FileName is a flexible array member on the real struct; sized to this
 * file's own PATH_MAX-shaped buffers (4096) here instead, since this is
 * always a plain stack local, never cast from/to the real variable-length
 * struct. */
struct crt_file_rename_info {
  DWORD Flags;
  HANDLE RootDirectory;
  DWORD FileNameLength;
  uint16_t FileName[4096];
};

/* Real POSIX-semantics rename, tried before the MoveFileExA()-based
 * fallback below: SetFileInformationByHandle(FileRenameInfoEx,
 * FILE_RENAME_FLAG_POSIX_SEMANTICS) is the one Win32 mechanism that can
 * replace a destination file that still has another open handle on it --
 * found for real via toybox's dos2unix/unix2dos, whose own
 * copy_tempfile()/replace_tempfile() temp-then-rename pattern keeps the
 * *original* file open (via loopfiles()'s own read handle) across the
 * whole conversion, then renames the tempfile over that same still-open
 * path. MoveFileExA() cannot do this no matter how long a retry loop
 * waits -- confirmed with a minimal standalone repro, the failure is not
 * transient at all. Needs Windows 10 version 1607+ (FileRenameInfoEx
 * itself) and a filesystem that implements POSIX unlink semantics (NTFS
 * does); on anything older, or if the filesystem doesn't support it, this
 * call fails and the caller falls through to the existing MoveFileExA()
 * retry loop unchanged -- purely additive, never a regression from the
 * previous behavior. */
static int windows_rename_posix_semantics(const char* host_old_path, const char* host_new_path) {
  HANDLE source_handle;
  struct crt_file_rename_info info;
  int wide_len;
  BOOL result;

  /* FILE_FLAG_OPEN_REPARSE_POINT: real POSIX rename() never follows a
   * symlink -- renaming a symlink renames the link itself, not whatever
   * it points to. Without this flag CreateFileA() follows the reparse
   * point instead, opening (and then, below, renaming) the *target*, not
   * the link -- found for real via toybox's own `ln -sf` (its force-
   * overwrite path creates a temp symlink, then renames it over the
   * final destination, exactly the shape __crt_sys_symlink()'s own
   * readlink()-facing comment already documents elsewhere in this file). */
  source_handle = CreateFileA(host_old_path, DELETE,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0,
      OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, 0);
  if (source_handle == INVALID_HANDLE_VALUE) {
    return 0;
  }
  /* cchWideChar=-1 has MultiByteToWideChar() include the NUL terminator
   * in both the conversion and its returned count. */
  wide_len = MultiByteToWideChar(0, 0, host_new_path, -1, info.FileName,
      (int)(sizeof(info.FileName) / sizeof(info.FileName[0])));
  if (wide_len <= 0) {
    CloseHandle(source_handle);
    return 0;
  }
  info.Flags = CRT_FILE_RENAME_FLAG_REPLACE_IF_EXISTS | CRT_FILE_RENAME_FLAG_POSIX_SEMANTICS;
  info.RootDirectory = 0;
  /* FileNameLength is a byte count that excludes the NUL terminator, per
   * MSDN -- wide_len above includes it (cchWideChar=-1), so subtract one
   * wchar's worth here. */
  info.FileNameLength = (DWORD)((wide_len - 1) * (int)sizeof(uint16_t));
  result = SetFileInformationByHandle(source_handle, CRT_FILE_RENAME_INFO_EX, &info,
      (DWORD)(sizeof(info) - sizeof(info.FileName) + (size_t)wide_len * sizeof(uint16_t)));
  CloseHandle(source_handle);
  return result ? 1 : 0;
}

long __crt_sys_rename(const char* old_path, const char* new_path) {
  char translated_old_path[4096];
  char translated_new_path[4096];
  const char* host_old_path = translate_path_for_host(old_path, translated_old_path);
  const char* host_new_path = translate_path_for_host(new_path, translated_new_path);
  int attempt;

  if (windows_rename_posix_semantics(host_old_path, host_new_path)) {
    return 0;
  }

  /* Fallback: same delete-pending/handle-timing race __crt_sys_unlink()
   * above already guards against -- MOVEFILE_REPLACE_EXISTING deletes the
   * destination internally before the move, so a lingering handle on
   * that exact path can make MoveFileExA() itself report
   * ERROR_SHARING_VIOLATION/ERROR_ACCESS_DENIED for the same short window
   * __crt_sys_unlink()/__crt_sys_symlink() already retry through. This
   * was the one rename()/MoveFileExA() call site in this file that never
   * gained that retry when the others did. Note this fallback path alone
   * does NOT fix the dos2unix/unix2dos case above (that failure isn't
   * transient) -- windows_rename_posix_semantics() is what actually
   * handles it; this loop still matters for genuinely transient races
   * (e.g. an AV/indexer scan) on hosts/filesystems where that call isn't
   * available. */
  for (attempt = 0; attempt < WINDOWS_DELETE_RACE_RETRY_ATTEMPTS; ++attempt) {
    if (MoveFileExA(host_old_path, host_new_path, MOVEFILE_REPLACE_EXISTING)) {
      return 0;
    }
    if (!windows_is_delete_race_error(GetLastError())) {
      break;
    }
    Sleep(WINDOWS_DELETE_RACE_RETRY_SLEEP_MS);
  }
  return fail_last_error();
}

static DWORD windows_page_protect(int prot) {
  if ((prot & PROT_WRITE) != 0 && (prot & PROT_EXEC) != 0) {
    return PAGE_EXECUTE_READWRITE;
  } else if ((prot & PROT_WRITE) != 0) {
    return PAGE_READWRITE;
  } else if ((prot & PROT_EXEC) != 0 && (prot & PROT_READ) != 0) {
    return PAGE_EXECUTE_READ;
  } else if ((prot & PROT_EXEC) != 0) {
    return PAGE_EXECUTE;
  } else if ((prot & PROT_READ) != 0) {
    return PAGE_READONLY;
  }
  return PAGE_NOACCESS;
}

static DWORD windows_mapping_protect(int prot, int flags) {
  if ((flags & MAP_PRIVATE) != 0 && (prot & PROT_WRITE) != 0) {
    return (prot & PROT_EXEC) != 0 ? PAGE_EXECUTE_WRITECOPY : PAGE_WRITECOPY;
  }
  return windows_page_protect(prot);
}

static DWORD windows_mapping_access(int prot, int flags) {
  DWORD access = 0;

  if ((flags & MAP_PRIVATE) != 0 && (prot & PROT_WRITE) != 0) {
    access |= FILE_MAP_COPY;
  } else {
    if ((prot & PROT_READ) != 0) {
      access |= FILE_MAP_READ;
    }
    if ((prot & PROT_WRITE) != 0) {
      access |= FILE_MAP_WRITE;
    }
  }
  if ((prot & PROT_EXEC) != 0) {
    access |= FILE_MAP_EXECUTE;
  }
  return access == 0 ? FILE_MAP_READ : access;
}

/* What munmap() has taken out of a reservation that is still held: a VirtualAlloc reservation can
 * only be released whole, so the address range is kept until every part of it has been unmapped.
 * Releasing it early and reserving the kept parts again would let another thread take them in
 * between. A full table only means such a reservation is never released (address space, not
 * memory). The fork() child does not get the parent's mappings and starts with an empty table. */
#define CRT_UNMAPPED_SLOTS 4096

struct crt_unmapped_range {
  unsigned char* base; /* the reservation's AllocationBase */
  unsigned char* start;
  unsigned char* stop;
};

static struct crt_unmapped_range unmapped_ranges[CRT_UNMAPPED_SLOTS];
static int unmapped_count;
static crt_spinlock unmapped_lock = CRT_SPINLOCK_INIT;

static void unmapped_after_fork_child(void) {
  unmapped_count = 0;
  crt_atomic_store_release(&unmapped_lock.state, 0);
}

/* Under unmapped_lock. A released or newly made reservation starts with nothing unmapped. */
static void unmapped_forget(const unsigned char* base) {
  int i = 0;

  while (i < unmapped_count) {
    if (unmapped_ranges[i].base == base) {
      unmapped_ranges[i] = unmapped_ranges[--unmapped_count];
    } else {
      ++i;
    }
  }
}

/* Under unmapped_lock. Records [start, stop) of the reservation at base, merged with what touches
 * it, and returns non-zero once nothing of [base, end) is left mapped. */
static int unmapped_add(unsigned char* base, unsigned char* start, unsigned char* stop, const unsigned char* end) {
  int i = 0;

  while (i < unmapped_count) {
    struct crt_unmapped_range* range = &unmapped_ranges[i];

    if (range->base == base && range->start <= stop && start <= range->stop) {
      if (range->start < start) start = range->start;
      if (range->stop > stop) stop = range->stop;
      *range = unmapped_ranges[--unmapped_count];
      i = 0; /* the wider range may reach one already passed */
    } else {
      ++i;
    }
  }
  if (start == base && stop >= end) {
    return 1;
  }
  if (unmapped_count < CRT_UNMAPPED_SLOTS) {
    unmapped_ranges[unmapped_count].base = base;
    unmapped_ranges[unmapped_count].start = start;
    unmapped_ranges[unmapped_count].stop = stop;
    ++unmapped_count;
  }
  return 0;
}

void* __crt_sys_mmap(void* addr, size_t length, int prot, int flags, int fd, long long offset) {
  DWORD protect;
  void* result;

  if ((flags & MAP_TYPE) != MAP_PRIVATE && (flags & MAP_TYPE) != MAP_SHARED) {
    return (void*)(intptr_t)-EINVAL;
  }

  if ((flags & MAP_ANONYMOUS) != 0) {
    if (fd != -1) {
      return (void*)(intptr_t)-EINVAL;
    }
    protect = windows_page_protect(prot);
    /* A large MAP_NORESERVE mapping is committed as it is touched, see <private/crt_windows_demand.h>. */
    if ((flags & MAP_NORESERVE) != 0 && prot != PROT_NONE && length >= CRT_DEMAND_MINIMUM) {
      __crt_windows_demand_install();
      result = VirtualAlloc(addr, (size_t)length, MEM_RESERVE, protect);
      if (result == 0) {
        return (void*)(intptr_t)-map_windows_error(GetLastError());
      }
      crt_spin_lock(&unmapped_lock);
      unmapped_forget((unsigned char*)result);
      crt_spin_unlock(&unmapped_lock);
      if (!__crt_windows_demand_add(result, result, length, protect) &&
          VirtualAlloc(result, (size_t)length, MEM_COMMIT, protect) == 0) {
        long error = map_windows_error(GetLastError());

        VirtualFree(result, 0, MEM_RELEASE);
        return (void*)(intptr_t)-error;
      }
      return result;
    }
    /* PROT_NONE is a reservation: it must not be charged against the commit limit (JavaScriptCore
     * reserves multi-GiB regions this way). mprotect() commits the pages when they become
     * accessible. */
    result = VirtualAlloc(addr, (size_t)length,
                          prot == PROT_NONE ? MEM_RESERVE : (MEM_RESERVE | MEM_COMMIT), protect);
    if (result == 0) {
      return (void*)(intptr_t)-map_windows_error(GetLastError());
    }
    /* Whatever was recorded for this address belonged to a reservation that is gone. */
    crt_spin_lock(&unmapped_lock);
    unmapped_forget((unsigned char*)result);
    crt_spin_unlock(&unmapped_lock);
    return result;
  }

  {
    HANDLE file = get_fd_handle(fd);
    HANDLE mapping;
    DWORD access;
    unsigned long long end = (unsigned long long)offset + (unsigned long long)length;

    if (file == INVALID_HANDLE_VALUE) {
      return (void*)(intptr_t)-EBADF;
    }
    if (offset < 0) {
      return (void*)(intptr_t)-EINVAL;
    }
    protect = windows_mapping_protect(prot, flags);
    mapping = CreateFileMappingA(file, 0, protect, (DWORD)(end >> 32), (DWORD)end, 0);
    if (mapping == 0) {
      return (void*)(intptr_t)-map_windows_error(GetLastError());
    }
    access = windows_mapping_access(prot, flags);
    result = MapViewOfFileEx(mapping, access, (DWORD)((unsigned long long)offset >> 32),
                             (DWORD)(unsigned long long)offset, (size_t)length,
                             (flags & MAP_FIXED) != 0 ? addr : 0);
    CloseHandle(mapping);
    if (result == 0) {
      return (void*)(intptr_t)-map_windows_error(GetLastError());
    }
    return result;
  }
}

__declspec(dllimport) void CRT_WINAPI GetCurrentThreadStackLimits(size_t* low_limit, size_t* high_limit);

/* The calling thread's stack: lowest committed-or-reserved address and its size. Exact for any
 * thread (the initial one and CreateThread's), which is what pthread_getattr_np() has to report
 * for stack-bounds consumers such as WTF::StackBounds. */
long __crt_sys_current_stack_bounds(void** base, size_t* size) {
  size_t low = 0;
  size_t high = 0;

  GetCurrentThreadStackLimits(&low, &high);
  if (high <= low) {
    return -ENOSYS;
  }
  *base = (void*)low;
  *size = high - low;
  return 0;
}

long __crt_sys_mprotect(void* addr, size_t length, int prot) {
  unsigned char* cursor = (unsigned char*)addr;
  unsigned char* end = cursor + length;
  DWORD protect = windows_page_protect(prot);

  /* Demand-committed pages that are still reserved only take the new protection note. */
  __crt_windows_demand_protect(addr, length, protect);

  /* Walk the range region by region: pages that are only reserved are committed with the new
   * protection (a PROT_NONE mapping is a reservation, see mmap), pages that are committed just
   * change protection, and a gap is ENOMEM as in POSIX. */
  while (cursor < end) {
    struct crt_memory_basic_information info;
    unsigned char* region_end;
    size_t span;
    DWORD old_protect;

    if (VirtualQuery(cursor, &info, sizeof(info)) == 0) {
      return fail_last_error();
    }
    region_end = (unsigned char*)info.BaseAddress + info.RegionSize;
    if (region_end > end) {
      region_end = end;
    }
    span = (size_t)(region_end - cursor);
    if (info.State == MEM_FREE) {
      return -ENOMEM;
    }
    if (info.State == MEM_RESERVE) {
      void* demand_stop = 0;

      if (__crt_windows_demand_covered(cursor, &demand_stop)) {
        if ((unsigned char*)demand_stop < region_end) {
          region_end = (unsigned char*)demand_stop;
        }
      } else if (prot != PROT_NONE && VirtualAlloc(cursor, span, MEM_COMMIT, protect) == 0) {
        return fail_last_error();
      }
    } else if (!VirtualProtect(cursor, span, protect, &old_protect)) {
      return fail_last_error();
    }
    cursor = region_end;
  }
  return 0;
}

/* munmap(addr, length). A VirtualAlloc reservation can only be released whole, and only from its
 * base address, so a POSIX partial unmap (the head or tail trim that WTF::OSAllocator and every
 * "reserve more, keep the aligned part" allocator does) decommits the pages: the memory is given
 * back at once, what is kept never leaves the process, and the reservation is released when its
 * last part is unmapped. Until then the unmapped range cannot be mapped again (documented
 * limitation). File views (MEM_MAPPED) are unmapped whole, from their base. */
static long unmap_reserved(unsigned char* start, size_t length) {
  struct crt_memory_basic_information info;
  unsigned char* stop;
  unsigned char* base;
  unsigned char* walk;

  if (VirtualQuery(start, &info, sizeof(info)) == 0) {
    return fail_last_error();
  }
  if (info.State == MEM_FREE) {
    return 0; /* munmap of an unmapped range succeeds */
  }
  base = (unsigned char*)info.AllocationBase;
  stop = start + ((length + 0xFFFUL) & ~(size_t)0xFFFUL); /* unsigned long is 32-bit here */

  /* Find the end of the whole allocation. */
  walk = base;
  for (;;) {
    struct crt_memory_basic_information part;

    if (VirtualQuery(walk, &part, sizeof(part)) == 0 || part.AllocationBase != (void*)base ||
        part.State == MEM_FREE) {
      break;
    }
    walk = (unsigned char*)part.BaseAddress + part.RegionSize;
  }
  if (stop > walk) {
    stop = walk;
  }

  /* Before the pages go: a fault must not commit them again. */
  __crt_windows_demand_remove(start, (size_t)(stop - start));

  if (start != base || stop != walk) {
    if (!VirtualFree(start, (size_t)(stop - start), MEM_DECOMMIT)) {
      return fail_last_error();
    }
    if (!unmapped_add(base, start, stop, walk)) {
      return 0;
    }
  }
  unmapped_forget(base);
  __crt_windows_demand_remove(base, (size_t)(walk - base));
  return VirtualFree(base, 0, MEM_RELEASE) ? 0 : fail_last_error();
}

long __crt_sys_munmap(void* addr, size_t length) {
  struct crt_memory_basic_information info;
  long result;

  if (VirtualQuery(addr, &info, sizeof(info)) == 0) {
    return fail_last_error();
  }
  if (info.State != MEM_FREE && info.Type == MEM_MAPPED) {
    if (!UnmapViewOfFile(info.AllocationBase)) {
      return fail_last_error();
    }
    return 0;
  }
  crt_spin_lock(&unmapped_lock);
  result = unmap_reserved((unsigned char*)addr, length);
  crt_spin_unlock(&unmapped_lock);
  return result;
}

long __crt_sys_msync(void* addr, size_t length, int flags) {
  (void)flags;
  if (!FlushViewOfFile(addr, (size_t)length)) {
    return fail_last_error();
  }
  return 0;
}

void* __crt_sys_mremap(void* old_addr, size_t old_size, size_t new_size, int flags, void* new_addr) {
  (void)old_addr;
  (void)old_size;
  (void)new_size;
  (void)flags;
  (void)new_addr;
  return (void*)(intptr_t)-ENOSYS;
}

long __crt_sys_mlockall(int flags) {
  (void)flags;
  return -ENOSYS;
}

long __crt_sys_munlockall(void) {
  return -ENOSYS;
}

long __crt_sys_mlock(const void* addr, size_t length) {
  if (!VirtualLock((void*)addr, (size_t)length)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_mlock2(const void* addr, size_t length, int flags) {
  if (flags != 0) {
    return -EINVAL;
  }
  return __crt_sys_mlock(addr, length);
}

long __crt_sys_munlock(const void* addr, size_t length) {
  if (!VirtualUnlock((void*)addr, (size_t)length)) {
    return fail_last_error();
  }
  return 0;
}

long __crt_sys_mincore(void* addr, size_t length, unsigned char* vector) {
  (void)addr;
  (void)length;
  (void)vector;
  return -ENOSYS;
}

long __crt_sys_madvise(void* addr, size_t length, int advice) {
  /* Only demand-committed mappings act on these; Linux gives zero pages back after DONTNEED. */
  if (advice == MADV_DONTNEED && ((uintptr_t)addr & 0xFFF) == 0) {
    __crt_windows_demand_decommit(addr, length);
  } else if (advice == MADV_WILLNEED) {
    __crt_windows_demand_commit(addr, length);
  }
  if (advice == MADV_NORMAL || advice == MADV_RANDOM || advice == MADV_SEQUENTIAL ||
      advice == MADV_WILLNEED || advice == MADV_DONTNEED || advice == POSIX_MADV_NORMAL ||
      advice == POSIX_MADV_RANDOM || advice == POSIX_MADV_SEQUENTIAL ||
      advice == POSIX_MADV_WILLNEED || advice == POSIX_MADV_DONTNEED) {
    return 0;
  }
  return -EINVAL;
}

long __crt_sys_gettimeofday(struct timeval* tv) {
  struct crt_filetime ft;
  unsigned long long ticks;

  GetSystemTimeAsFileTime(&ft);
  ticks = ((unsigned long long)ft.high << 32) | ft.low;
  ticks -= SEC_TO_UNIX_EPOCH * WINDOWS_TICK;
  tv->tv_sec = (time_t)(ticks / WINDOWS_TICK);
  tv->tv_usec = (long)((ticks % WINDOWS_TICK) / 10ULL);
  return 0;
}

struct crt_win_filetime {
  unsigned long low;
  unsigned long high;
};
__declspec(dllimport) BOOL CRT_WINAPI GetProcessTimes(HANDLE process, struct crt_win_filetime* creation,
    struct crt_win_filetime* exit_time, struct crt_win_filetime* kernel, struct crt_win_filetime* user);
__declspec(dllimport) HANDLE CRT_WINAPI GetCurrentThread(void);
__declspec(dllimport) BOOL CRT_WINAPI GetThreadTimes(HANDLE thread, struct crt_win_filetime* creation,
    struct crt_win_filetime* exit_time, struct crt_win_filetime* kernel, struct crt_win_filetime* user);

static unsigned long long crt_win_filetime_100ns(const struct crt_win_filetime* value) {
  return ((unsigned long long)value->high << 32) | value->low;
}

long __crt_sys_clock_gettime(clockid_t clock_id, struct timespec* tp) {
  /* Linux/Bionic clock ids with no separate Windows counter: coarse/raw read the
   * same source, and QueryPerformanceCounter already advances across suspend, so
   * CLOCK_BOOTTIME shares CLOCK_MONOTONIC's implementation. */
  if (clock_id == CLOCK_REALTIME_COARSE) {
    clock_id = CLOCK_REALTIME;
  } else if (clock_id == CLOCK_MONOTONIC_RAW || clock_id == CLOCK_MONOTONIC_COARSE ||
             clock_id == CLOCK_BOOTTIME) {
    clock_id = CLOCK_MONOTONIC;
  }
  if (clock_id == CLOCK_PROCESS_CPUTIME_ID || clock_id == CLOCK_THREAD_CPUTIME_ID) {
    struct crt_win_filetime creation, exit_time, kernel, user;
    unsigned long long total;
    BOOL ok = clock_id == CLOCK_PROCESS_CPUTIME_ID
        ? GetProcessTimes(GetCurrentProcess(), &creation, &exit_time, &kernel, &user)
        : GetThreadTimes(GetCurrentThread(), &creation, &exit_time, &kernel, &user);
    if (!ok) {
      return fail_last_error();
    }
    total = (crt_win_filetime_100ns(&kernel) + crt_win_filetime_100ns(&user)) * 100ULL;
    tp->tv_sec = (time_t)(total / 1000000000ULL);
    tp->tv_nsec = (long)(total % 1000000000ULL);
    return 0;
  }
  if (clock_id == CLOCK_REALTIME) {
    struct timeval tv;
    long result = __crt_sys_gettimeofday(&tv);
    if (result != 0) {
      return result;
    }
    tp->tv_sec = tv.tv_sec;
    tp->tv_nsec = tv.tv_usec * 1000L;
    return 0;
  }

  if (clock_id == CLOCK_MONOTONIC) {
    long long count;
    long long frequency;
    long long seconds;
    long long remainder;

    if (!QueryPerformanceFrequency(&frequency) || frequency <= 0 ||
        !QueryPerformanceCounter(&count)) {
      return fail_last_error();
    }
    seconds = count / frequency;
    remainder = count % frequency;
    tp->tv_sec = (time_t)seconds;
    tp->tv_nsec = (long)((remainder * 1000000000LL) / frequency);
    return 0;
  }

  return -EINVAL;
}

int __crt_windows_signal_sleep(unsigned long milliseconds);

long __crt_sys_nanosleep(const struct timespec* req, struct timespec* rem) {
  struct timespec start;
  struct timespec now;
  long long left_sec;
  long left_nsec;
  unsigned long long ms;

  if (req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000L) {
    return -EINVAL;
  }
  ms = (unsigned long long)req->tv_sec * 1000ULL + ((unsigned long long)req->tv_nsec + 999999ULL) / 1000000ULL;
  if (ms > 0xffffffffULL) {
    ms = 0xffffffffULL;
  }
  (void)__crt_sys_clock_gettime(CLOCK_MONOTONIC, &start);
  if (__crt_windows_signal_sleep((unsigned long)ms) == 0) {
    return 0;
  }
  if (rem != 0) {
    /* The request less the time since the call, the handler's included. `rem` may be `req`. */
    (void)__crt_sys_clock_gettime(CLOCK_MONOTONIC, &now);
    left_sec = (long long)req->tv_sec - (long long)(now.tv_sec - start.tv_sec);
    left_nsec = req->tv_nsec - (now.tv_nsec - start.tv_nsec);
    while (left_nsec < 0) {
      left_nsec += 1000000000L;
      --left_sec;
    }
    while (left_nsec >= 1000000000L) {
      left_nsec -= 1000000000L;
      ++left_sec;
    }
    rem->tv_sec = left_sec < 0 ? 0 : (time_t)left_sec;
    rem->tv_nsec = left_sec < 0 ? 0 : left_nsec;
  }
  return -EINTR; /* a signal handler ran on this thread during the sleep */
}

long __crt_sys_sched_yield(void) {
  Sleep(0);
  return 0;
}

/* getrusage(RUSAGE_SELF) for libc/src/resource.c: CPU times from GetProcessTimes (100 ns
 * units, returned in microseconds) and the peak working set in KiB (Bionic's ru_maxrss unit).
 * Windows keeps no accounting of terminated children and none per thread here, so those
 * callers get zeros from resource.c. The CPU times advance in scheduler ticks of about
 * 15.6 ms (the same source behind clock_gettime(CLOCK_PROCESS_CPUTIME_ID) and Python's
 * process_time()): a process that has run for less than a tick can report zero. Callers,
 * and tests, must not assume a fixed amount of work moves the clock; spin for a bounded
 * amount of wall time instead (libc/tests/bionic_surface_test.c). */
long __crt_sys_getrusage_self(long long* user_us, long long* system_us, long* max_rss_kib, long* page_faults) {
  struct crt_win_filetime creation;
  struct crt_win_filetime exit_time;
  struct crt_win_filetime kernel;
  struct crt_win_filetime user;
  struct crt_win_process_memory_counters counters;

  *user_us = 0;
  *system_us = 0;
  *max_rss_kib = 0;
  *page_faults = 0;
  if (GetProcessTimes(GetCurrentProcess(), &creation, &exit_time, &kernel, &user)) {
    *user_us = (long long)((((unsigned long long)user.high << 32) | user.low) / 10ULL);
    *system_us = (long long)((((unsigned long long)kernel.high << 32) | kernel.low) / 10ULL);
  }
  memset(&counters, 0, sizeof(counters));
  counters.cb = (DWORD)sizeof(counters);
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, (DWORD)sizeof(counters))) {
    *max_rss_kib = (long)(counters.PeakWorkingSetSize / 1024);
    *page_faults = (long)counters.PageFaultCount;
  }
  return 0;
}

long __crt_sys_thread_id(void) {
  return (long)GetCurrentThreadId();
}

#if defined(__aarch64__) || defined(_M_ARM64) || defined(__x86_64__) || defined(_M_X64)
/* Cygwin/MSYS-style memory-copy fork(), verified on real Windows aarch64
 * hardware and (via this machine's x64 emulation) Windows x86_64 -- see
 * libc/src/arch/windows/{aarch64,x86_64}/fork_memcopy.c and
 * docs/design/windows_fork_emulation.md, "Spawn Broker Retired". Replaces the
 * RtlCloneUserProcess path below: the child is a normally
 * CreateProcessA()'d, CSRSS-registered process, so none of the
 * "unregistered clone" workarounds (windows_unregistered_clone,
 * __crt_windows_is_unregistered_clone()) ever come into play here. */
long __crt_sys_fork(void) {
  unsigned char inherit_touched[CRT_FD_TABLE_SIZE];
  DWORD old_inherit_flags[CRT_FD_TABLE_SIZE];
  unsigned long child_pid = 0;
  void* child_process = 0;
  struct crt_signal_channel channel;
  long result;
  int group_slot;

  crt_debug_handle_count("fork_entry_handles");
  memset(old_inherit_flags, 0, sizeof(old_inherit_flags));
  init_fd_table();
  crt_spin_lock(&fd_slots_lock);
  fd_set_inherit_for_fork(inherit_touched, old_inherit_flags);
  if (__crt_windows_channel_create(&channel) != 0) {
    memset(&channel, 0, sizeof(channel)); /* that child cannot be signalled */
  }
  __crt_windows_channel_fork_set(&channel);
  group_slot = reserve_fork_group();
  result = __crt_windows_memcopy_fork(&child_pid, &child_process);
  if (result == 0) {
    __atomic_add_fetch(&windows_fork_epoch, 1, __ATOMIC_RELAXED);
    /* _Fork() bypasses the higher-level child hooks. Invalidate here as
     * well as checking the PID at use, so reuse of an older ancestor's
     * PID can never make its copied DLL address appear current. */
    __atomic_store_n(&rng_process_id, 0, __ATOMIC_RELEASE);
  }
  crt_debug_handle_count("fork_after_memcopy_handles");
  fd_restore_inherit_after_fork(inherit_touched, old_inherit_flags);
  /* The child resumes here with a copy of the lock held by this thread. */
  crt_spin_unlock(&fd_slots_lock);

  if (result <= 0) {
    if (result < 0) {
      __crt_windows_channel_discard(&channel);
      finish_fork_group(group_slot, 0, 0);
    }
    return result; /* the child: crt_runtime_after_fork_child() takes its own channel */
  }
  __crt_windows_channel_fork_set(0);
  finish_fork_group(group_slot, (HANDLE)child_process, (DWORD)child_pid);
  crt_debug_spawn_trace("remember_from_memcopy_fork", 1);
  result = remember_child_process((DWORD)child_pid, (HANDLE)child_process);
  if (result > 0) {
    __crt_windows_channel_remember(child_pid, &channel);
  } else {
    __crt_windows_channel_discard(&channel);
  }
  return result;
}
#else
/* Reached only on a Windows architecture other than aarch64/x86_64 (both
 * covered by the memory-copy fork() above) -- currently no such target is
 * actually built by this project, but kept as a fallback rather than a
 * hard #error, matching how this codebase treats unanticipated
 * architectures elsewhere. Retains the pre-Phase-C "unregistered clone"
 * behavior: correct for a pure fork()+_exit() pattern, but fork()-then-
 * spawn-an-external-command from the child does not work (see
 * docs/design/windows_fork_emulation.md's Summary section). */
long __crt_sys_fork(void) {
  struct crt_rtl_user_process_information info;
  unsigned char inherit_touched[CRT_FD_TABLE_SIZE];
  DWORD old_inherit_flags[CRT_FD_TABLE_SIZE];
  ULONG status;
  long result;
  DWORD child_pid;

  result = init_ntdll();
  if (result < 0) {
    return result;
  }
  memset(&info, 0, sizeof(info));
  info.Length = sizeof(info);
  memset(old_inherit_flags, 0, sizeof(old_inherit_flags));
  init_fd_table();
  crt_spin_lock(&fd_slots_lock);
  fd_set_inherit_for_fork(inherit_touched, old_inherit_flags);
  status = ntdll.RtlCloneUserProcess(
      CRT_RTL_CLONE_PROCESS_FLAGS_INHERIT_HANDLES,
      0,
      0,
      0,
      &info);
  fd_restore_inherit_after_fork(inherit_touched, old_inherit_flags);
  crt_spin_unlock(&fd_slots_lock);
  if (status == CRT_STATUS_PROCESS_CLONED) {
    windows_unregistered_clone = 1;
    return 0;
  }
  if (status != CRT_STATUS_SUCCESS) {
    return -ENOTSUP;
  }
  child_pid = (DWORD)(uintptr_t)info.ClientId.UniqueProcess;
  if (child_pid == 0) {
    child_pid = GetCurrentProcessId();
  }
  if (info.Thread != 0 && info.Thread != INVALID_HANDLE_VALUE) {
    CloseHandle(info.Thread);
  }
  if (info.Process == 0 || info.Process == INVALID_HANDLE_VALUE) {
    return -ECHILD;
  }
  return remember_child_process(child_pid, info.Process);
}
#endif

int __crt_windows_is_unregistered_clone(void) {
  return windows_unregistered_clone;
}

long __crt_sys_getpid(void) {
  return (long)GetCurrentProcessId();
}

long __crt_sys_getppid(void) {
  return 0;
}

long __crt_sysconf_page_size(void) {
  struct crt_system_info info;

  memset(&info, 0, sizeof(info));
  GetSystemInfo(&info);
  return info.dwPageSize != 0 ? (long)info.dwPageSize : 4096;
}

long __crt_sysconf_nprocessors_conf(void) {
  struct crt_system_info info;

  memset(&info, 0, sizeof(info));
  GetSystemInfo(&info);
  return info.dwNumberOfProcessors != 0 ? (long)info.dwNumberOfProcessors : 1;
}

long __crt_sysconf_nprocessors_onln(void) {
  return __crt_sysconf_nprocessors_conf();
}

static long windows_phys_pages(int available) {
  struct crt_memory_status_ex status;
  unsigned long long bytes;
  long page_size = __crt_sysconf_page_size();

  if (page_size <= 0) {
    return -1;
  }
  memset(&status, 0, sizeof(status));
  status.dwLength = sizeof(status);
  if (!GlobalMemoryStatusEx(&status)) {
    return -1;
  }
  bytes = available ? status.ullAvailPhys : status.ullTotalPhys;
  return (long)(bytes / (unsigned long long)page_size);
}

long __crt_sysconf_phys_pages(void) {
  return windows_phys_pages(0);
}

long __crt_sysconf_avphys_pages(void) {
  return windows_phys_pages(1);
}

/* Matches libc/src/user_group.c's synthetic_passwd/synthetic_group entries
 * (both hardcode uid/gid 0, the "shell" user) -- geteuid() returning 1
 * here instead was a genuine mismatch nothing had exercised until toybox's
 * `id`/`xargs`-adjacent `getpwuid()` lookup actually needed the two to
 * agree: `id` (via toybox's xgetpwuid(), shell/toybox/src/lib/xwrap.c)
 * calls getpwuid(geteuid()), and libc's own getpwuid() only recognizes
 * uid 0 -- so getpwuid(1) always failed ("bad uid 1"), even though this
 * PAL's own synthetic passwd database was designed around uid 0 being a
 * valid, resolvable identity throughout. */
long __crt_sys_geteuid(void) {
  return 0;
}

long __crt_sys_fchown(int fd, unsigned int owner, unsigned int group) {
  HANDLE handle = get_fd_handle(fd);

  (void)owner;
  (void)group;
  if (handle == INVALID_HANDLE_VALUE) {
    return -EBADF;
  }
  return 0;
}

/* kill(pid, sig) for a process other than the caller; the rules are in docs/design/signal_delivery.md,
 * "kill() and the pid domain". Windows has no signals; what is honest to offer is the existence
 * probe (sig 0) and SIGKILL, which cannot be caught on any system and so is exactly
 * TerminateProcess(). Negative group ids address only the jobs this process made for its spawned
 * and fork()ed children (kill_owned_group above).
 *
 * The target comes first, as in the kernel's lookup: one that does not exist is ESRCH whatever the
 * signal, one that exists but cannot be opened is EPERM, and ENOSYS is left for a live target and a
 * signal Windows cannot deliver. A group that is not one of this process's owned jobs does not
 * exist for this purpose. kill(0/-1) is not supported (ENOSYS); no process-name or PID-tree
 * enumeration. The public kill() has already rejected a signal number outside 0..NSIG-1. */
long __crt_sys_kill(long pid, int sig) {
  HANDLE process;
  DWORD error;

  if (pid < -1) {
    return kill_owned_group((DWORD)(0UL - (unsigned long)pid), sig);
  }
  if (sig == 0 && pid == (long)GetCurrentProcessId()) {
    return 0;
  }
  if (pid <= 0) {
    return -ENOSYS;
  }
  process = OpenProcess(sig == 9 /* SIGKILL */
                            ? (0x0001UL /* PROCESS_TERMINATE */ | 0x1000UL)
                            : (0x00100000UL /* SYNCHRONIZE */ | 0x1000UL /* PROCESS_QUERY_LIMITED_INFORMATION */),
                        0, (DWORD)pid);
  if (process == 0 && sig != 9 /* SIGKILL */ && GetLastError() == 5 /* ERROR_ACCESS_DENIED */) {
    process = OpenProcess(0x1000UL, 0, (DWORD)pid);
  }
  if (process == 0) {
    error = GetLastError();
    return error == 5 /* ERROR_ACCESS_DENIED */ ? -EPERM : -ESRCH;
  }
  if (sig != 9 /* SIGKILL */) {
    long sent;
    /* The handle's signaled state says whether the process ended; its exit code cannot (a process
     * may exit with 259, STILL_ACTIVE). A process that refuses SYNCHRONIZE only has the code. */
    DWORD state = WaitForSingleObject(process, 0);
    DWORD code = 0;
    int exited = state == CRT_WAIT_OBJECT_0 ||
                 (state == CRT_WAIT_FAILED && GetExitCodeProcess(process, &code) &&
                  code != 259 /* STILL_ACTIVE */);

    /* SIGTERM travels over the channel of a child this process started; its handle is what tells
     * an unclaimed child that exited from one still starting. */
    sent = -ENOSYS;
    if (!exited && sig == 15 /* SIGTERM */ && state != CRT_WAIT_FAILED) {
      sent = __crt_windows_channel_send((unsigned long)pid, sig, process);
    }
    CloseHandle(process);
    /* A process that has exited but whose object is still referenced is gone for this purpose
     * (a POSIX zombie would answer 0; nothing here depends on that difference). */
    if (exited) {
      return -ESRCH;
    }
    /* Live: the probe succeeds, any other signal but SIGKILL is one Windows cannot deliver. */
    return sig == 0 ? 0 : sent;
  }
  if (!TerminateProcess(process, (unsigned int)(CRT_EXIT_SIGNAL_TAG | (unsigned int)sig))) {
    long result = fail_last_error();

    CloseHandle(process);
    return result;
  }
  CloseHandle(process);
  return 0;
}

/*
 * A second, separate spawn-path issue found once the pipeline handle leak
 * above was fixed (see close_fd_slot()'s comment and HISTORY.md's
 * 2026-09-10 entries): CreateProcessA() was observed, repeatedly, to fail
 * with ERROR_FILE_NOT_FOUND (2) deep into an isolated FreeType port
 * build's `make install`. This retry was added suspecting transient
 * Windows CreateProcessA flakiness under bursty spawn load (a real,
 * documented class of Windows behavior -- loader-lock/image-section
 * contention, real-time antivirus hooking process creation, etc.), before
 * the per-attempt application_path logging below existed to say
 * otherwise. It turned out NOT to be transient: logging the exact path on
 * every retry proved the failure 100% deterministic and path-specific
 * (the same application_path failing every single time, across
 * independent runs) -- two real packaging bugs (a packaged dist SDK's own
 * `bin/sh` never existing, then `system/bin/sh.exe` being the wrong
 * binary), fixed in create_dist.py, not a PAL race at all. See
 * HISTORY.md's 2026-09-10 entry and crt-dist-porting-examples-design.md
 * for the full chain. The retry stays anyway, for two reasons: it is
 * genuinely harmless, low-risk defense-in-depth for the transient-
 * flakiness class of problem it was built for, should that ever occur for
 * real; and its logging is what makes a *future* ERROR_FILE_NOT_FOUND
 * failure -- transient or not -- immediately diagnosable by the exact
 * path it names, instead of requiring this same investigation again.
 * Tranche 6's forced WebProcess death/recovery replay later found the real
 * transient variant: immediately replacing the same executable after a
 * forced termination can return ERROR_ACCESS_DENIED while Windows or an
 * image/security filter still retires the old image section. The identical
 * path succeeds moments later, so that one error shares this bounded retry.
 * Every other CreateProcessA() failure is returned to the caller exactly
 * as before, on the first attempt: this must never
 * silently hide a real, persistent failure (this project's own stage-
 * runner rule), and a genuinely missing/broken application_path fails
 * identically on every retry, so it still surfaces, just after a brief,
 * visible delay. Each retry is logged unconditionally (not gated behind
 * CRT_DEBUG_SPAWN) via a direct write(2, ...) -- mirroring
 * crt_debug_spawn_trace()'s single-write-call rationale so concurrent
 * siblings sharing inherited stderr can't interleave/corrupt the line --
 * so a retry storm would be loud and visible in build logs, not silently
 * absorbed.
 */
#define CRT_SPAWN_CREATEPROCESS_RETRY_MAX 5
static void crt_log_createprocess_retry(
    const char* application_path, DWORD error, int attempt, int attempt_max) {
  char line[4096];
  size_t len = 0;
  size_t path_len = strlen(application_path);
  const char* prefix = error == CRT_WIN_ERROR_ACCESS_DENIED
      ? "crt: CreateProcessA transient ERROR_ACCESS_DENIED for '"
      : "crt: CreateProcessA transient ERROR_FILE_NOT_FOUND for '";
  const char* mid = "', retrying (attempt ";
  size_t prefix_len = strlen(prefix);
  size_t mid_len = strlen(mid);

  if (path_len > sizeof(line) - prefix_len - mid_len - 32) {
    path_len = sizeof(line) - prefix_len - mid_len - 32;
  }
  memcpy(line + len, prefix, prefix_len);
  len += prefix_len;
  memcpy(line + len, application_path, path_len);
  len += path_len;
  memcpy(line + len, mid, mid_len);
  len += mid_len;
  {
    char numbuf[12];
    int i;

    i = 11;
    numbuf[i] = 0;
    do {
      numbuf[--i] = (char)('0' + (attempt % 10));
      attempt /= 10;
    } while (attempt > 0 && i > 0);
    memcpy(line + len, numbuf + i, (size_t)(11 - i));
    len += (size_t)(11 - i);
  }
  line[len++] = '/';
  {
    char numbuf[12];
    int i;

    i = 11;
    numbuf[i] = 0;
    do {
      numbuf[--i] = (char)('0' + (attempt_max % 10));
      attempt_max /= 10;
    } while (attempt_max > 0 && i > 0);
    memcpy(line + len, numbuf + i, (size_t)(11 - i));
    len += (size_t)(11 - i);
  }
  line[len++] = ')';
  line[len++] = '\n';
  write(2, line, len);
}

/* Test hook (kill_child_sigterm_test): a spawn or execve() reports its new child and stops, so that
 * the caller can be killed at that point. */
#define CRT_TEST_HOLD_NEW_CHILD 32
extern volatile int __crt_windows_channel_test_hold; /* signal_channel.c */
static void test_hold_new_child(DWORD pid) {
  if ((__crt_windows_channel_test_hold & CRT_TEST_HOLD_NEW_CHILD) != 0) {
    (void)write(1, &pid, sizeof(pid));
    Sleep(60000);
  }
}

__declspec(dllimport) DWORD CRT_WINAPI GetProcessId(HANDLE Process);

/* The same stop for fork(), which holds the fd lock here: written to the handle itself. */
static void test_hold_forked_child(HANDLE process) {
  if ((__crt_windows_channel_test_hold & CRT_TEST_HOLD_NEW_CHILD) != 0) {
    DWORD pid = GetProcessId(process);
    DWORD written = 0;

    (void)WriteFile(fd_table[1], &pid, (DWORD)sizeof(pid), &written, 0);
    Sleep(60000);
  }
}

static BOOL crt_createprocess_with_retry(
    const char* application_path,
    char* command_line,
    DWORD creation_flags,
    void* environment_block,
    const char* current_directory,
    struct crt_startupinfo* startup,
    struct crt_process_information* process,
    HANDLE* out_job,
    DWORD* out_error) {
  struct {
    struct crt_startupinfo info;
    void* attributes;
  } extended; /* STARTUPINFOEXA */
  unsigned long long attribute_list[32];
  size_t attribute_size = sizeof(attribute_list);
  struct crt_startupinfo* used_startup = startup;
  DWORD used_flags = creation_flags;
  HANDLE job = (creation_flags & CRT_CREATE_SUSPENDED) != 0 ? create_creation_job() : 0;
  int attempt;
  BOOL created = 0;
  DWORD error = 0;

  /* A suspended child is in its job from the moment it exists: there is no point at which killing
   * the caller leaves it behind, never run. */
  if (job != 0 && InitializeProcThreadAttributeList(attribute_list, 1, 0, &attribute_size)) {
    if (UpdateProcThreadAttribute(attribute_list, 0, 0x0002000DUL /* PROC_THREAD_ATTRIBUTE_JOB_LIST */,
                                  &job, sizeof(job), 0, 0)) {
      extended.info = *startup;
      extended.info.cb = (DWORD)sizeof(extended);
      extended.attributes = attribute_list;
      used_startup = &extended.info;
      used_flags |= 0x00080000UL /* EXTENDED_STARTUPINFO_PRESENT */;
    } else {
      DeleteProcThreadAttributeList(attribute_list);
    }
  }

  for (attempt = 1; attempt <= CRT_SPAWN_CREATEPROCESS_RETRY_MAX; ++attempt) {
    created = CreateProcessA(
        application_path, command_line, 0, 0, 1, used_flags,
        environment_block, current_directory, used_startup, process);
    error = created ? 0 : GetLastError();
    /* A file that is not there stays not there: execvp() asks every PATH directory in turn. */
    if (error == (DWORD)CRT_ERROR_FILE_NOT_FOUND &&
        GetFileAttributesA(application_path) == INVALID_FILE_ATTRIBUTES) {
      break;
    }
    if (created || (error != (DWORD)CRT_ERROR_FILE_NOT_FOUND &&
                    error != CRT_WIN_ERROR_ACCESS_DENIED) ||
        attempt == CRT_SPAWN_CREATEPROCESS_RETRY_MAX) {
      break;
    }
    crt_log_createprocess_retry(
        application_path, error, attempt, CRT_SPAWN_CREATEPROCESS_RETRY_MAX);
    Sleep((DWORD)(10 * attempt));
  }
  if (used_startup != startup) {
    DeleteProcThreadAttributeList(attribute_list);
    if (!created) {
      /* A surrounding job may not allow nesting. Start it untied rather than fail. */
      CloseHandle(job);
      job = 0;
      created = CreateProcessA(application_path, command_line, 0, 0, 1, creation_flags,
                               environment_block, current_directory, startup, process);
      error = created ? 0 : GetLastError();
    }
  } else if (job != 0) {
    CloseHandle(job); /* no attribute list: untied */
    job = 0;
  }
  if (!created && job != 0) {
    CloseHandle(job);
    job = 0;
  }
  *out_job = job;
  *out_error = error;
  return created;
}

/* An argument vector that does not fit the 32,767-character command line: written as
 * {magic, argc, byte count} followed by the NUL-terminated arguments, to a private file in the
 * temp directory that the child's startup consumes (__crt_windows_take_spilled_argv). */
static long spill_argv_to_file(char* const argv[], char* path, size_t path_size) {
  static unsigned long counter;
  char temp[260];
  char name[32];
  unsigned long long stamp = 0;
  unsigned long id;
  DWORD header[3];
  DWORD written;
  HANDLE file;
  size_t argc = 0;
  size_t bytes = 0;
  size_t i;
  size_t length;
  size_t pos;
  DWORD temp_length;
  int digits;
  unsigned long long value;

  while (argv[argc] != 0) {
    bytes += strlen(argv[argc]) + 1;
    ++argc;
  }
  if (bytes > (size_t)0x7fffffff / 2) {
    return -E2BIG;
  }
  temp_length = GetTempPathA((DWORD)sizeof(temp), temp);
  if (temp_length == 0 || temp_length >= sizeof(temp)) {
    return -ENOENT;
  }
  (void)QueryPerformanceCounter((long long*)&stamp);
  id = (unsigned long)GetCurrentProcessId() ^ (unsigned long)(stamp & 0xffffffffULL) ^ ++counter;
  /* "crtargv-" + decimal pid + "-" + decimal stamp + ".tmp", without snprintf (not needed here). */
  length = 0;
  {
    static const char prefix[] = "crtargv-";
    for (i = 0; i < sizeof(prefix) - 1; ++i) {
      name[length++] = prefix[i];
    }
  }
  value = (unsigned long long)id;
  digits = 0;
  {
    char reversed[24];
    do {
      reversed[digits++] = (char)('0' + (int)(value % 10ULL));
      value /= 10ULL;
    } while (value != 0 && digits < 20);
    while (digits > 0) {
      name[length++] = reversed[--digits];
    }
  }
  name[length++] = '.';
  name[length++] = 't';
  name[length++] = 'm';
  name[length++] = 'p';
  name[length] = 0;
  if ((size_t)temp_length + length + 1 > path_size) {
    return -ENAMETOOLONG;
  }
  memcpy(path, temp, temp_length);
  memcpy(path + temp_length, name, length + 1);
  file = CreateFileA(path, 0x40000000UL /* GENERIC_WRITE */, 0, 0, 1 /* CREATE_NEW */,
                     0x80 /* FILE_ATTRIBUTE_NORMAL */, 0);
  if (file == INVALID_HANDLE_VALUE) {
    path[0] = 0;
    return -EACCES;
  }
  header[0] = CRT_ARGV_FILE_MAGIC;
  header[1] = (DWORD)argc;
  header[2] = (DWORD)bytes;
  if (!WriteFile(file, header, (DWORD)sizeof(header), &written, 0) || written != sizeof(header)) {
    goto fail;
  }
  for (pos = 0; pos < argc; ++pos) {
    size_t arg_length = strlen(argv[pos]) + 1;
    size_t done = 0;

    while (done < arg_length) {
      DWORD chunk = (DWORD)((arg_length - done) > 65536 ? 65536 : (arg_length - done));

      if (!WriteFile(file, argv[pos] + done, chunk, &written, 0) || written == 0) {
        goto fail;
      }
      done += written;
    }
  }
  CloseHandle(file);
  return 0;
fail:
  CloseHandle(file);
  DeleteFileA(path);
  path[0] = 0;
  return -ENOSPC;
}

/* Child side: if a spawning parent spilled this process's argument vector, load it. Returns the
 * number of arguments (and sets *argv_out to a heap array) or 0 when nothing was spilled. */
int __crt_windows_take_spilled_argv(char*** argv_out) {
  const char* path = getenv(CRT_ARGV_FILE_ENV);
  char path_copy[1024];
  DWORD header[3];
  DWORD got;
  HANDLE file;
  char* strings;
  char** vector;
  size_t length;
  DWORD i;
  DWORD index;

  if (path == 0 || path[0] == 0) {
    return 0;
  }
  length = strlen(path);
  if (length >= sizeof(path_copy)) {
    unsetenv(CRT_ARGV_FILE_ENV);
    return 0;
  }
  memcpy(path_copy, path, length + 1);
  unsetenv(CRT_ARGV_FILE_ENV);
  file = CreateFileA(path_copy, 0x80000000UL /* GENERIC_READ */, 0x1 | 0x4 /* SHARE_READ|DELETE */, 0, 3,
                     0x80, 0);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  if (!ReadFile(file, header, (DWORD)sizeof(header), &got, 0) || got != sizeof(header) ||
      header[0] != CRT_ARGV_FILE_MAGIC || header[1] == 0 || header[1] > 0x3fffffffUL ||
      header[2] == 0 || header[2] > 0x7fffffffUL) {
    CloseHandle(file);
    DeleteFileA(path_copy);
    return 0;
  }
  strings = (char*)malloc((size_t)header[2] + 1);
  vector = (char**)malloc(((size_t)header[1] + 1) * sizeof(char*));
  if (strings == 0 || vector == 0) {
    free(strings);
    free(vector);
    CloseHandle(file);
    DeleteFileA(path_copy);
    return 0;
  }
  {
    size_t done = 0;

    while (done < header[2]) {
      DWORD chunk = (DWORD)((header[2] - done) > 65536 ? 65536 : (header[2] - done));

      if (!ReadFile(file, strings + done, chunk, &got, 0) || got == 0) {
        break;
      }
      done += got;
    }
    if (done != header[2]) {
      free(strings);
      free(vector);
      CloseHandle(file);
      DeleteFileA(path_copy);
      return 0;
    }
  }
  CloseHandle(file);
  DeleteFileA(path_copy);
  strings[header[2]] = 0;
  index = 0;
  for (i = 0; i < header[2] && index < header[1]; ) {
    vector[index++] = strings + i;
    while (i < header[2] && strings[i] != 0) {
      ++i;
    }
    ++i;
  }
  vector[index] = 0;
  *argv_out = vector;
  return (int)index;
}

struct crt_windows_spawn_context {
  char argv_spill_path[1024];
  char application_path[4096];
  char command_line[32768];  /* CreateProcess's own limit is 32767 */
  struct crt_startupinfo startup;
  struct crt_process_information process;
  char current_directory_buffer[4096];
  char fd_snapshot_text[65536];
  char bootstrap_cwd[4096];
  char shebang_interpreter[4096];
  char shebang_arg[4096];
  char shebang_script_path[4096];
  char* shebang_argv[16388];
};

long __crt_sys_posix_spawn(
    const char* path,
    char* const argv[],
    char* const envp[],
    long* pid,
    int search_path,
    const posix_spawn_file_actions_t actions,
    const posix_spawnattr_t attr) {
  struct crt_windows_spawn_context* ctx;
  const char* current_directory;
  DWORD creation_flags;
  char* environment_block;
  struct crt_fd_snapshot fd_snapshot;
  char bootstrap_pipe_text[17];
  char sigmask_text[17];
  char sigdefault_text[17];
  char sigignore_text[17];
  struct crt_env_extra extras[9];
  size_t extra_count = 0;
  sigset64_t sigmask;
  sigset64_t sigdefault;
  int fd_snapshot_ready = 0;
  int fd_snapshot_pipe_mode = 0;
  int native_windows_spawn = 0;
  HANDLE fd_snapshot_pipe_read = 0;
  HANDLE fd_snapshot_pipe_write = 0;
  unsigned char spawn_inherit_touched[CRT_FD_TABLE_SIZE];
  DWORD spawn_old_inherit_flags[CRT_FD_TABLE_SIZE];
  HANDLE native_stdio_handles[3];
  DWORD native_stdio_old_flags[3];
  unsigned char native_stdio_touched[3];
  BOOL process_created;
  DWORD process_error;
  long result;
  long remembered;
  struct crt_signal_channel channel;
  int owned_group_slot = -1;
  HANDLE owned_group_job = 0;
  HANDLE creation_job = 0;

  if (path == 0) {
    return -EINVAL;
  }
#define application_path (ctx->application_path)
#define command_line (ctx->command_line)
#define startup (ctx->startup)
#define process (ctx->process)
#define current_directory_buffer (ctx->current_directory_buffer)
#define fd_snapshot_text (ctx->fd_snapshot_text)
#define bootstrap_cwd (ctx->bootstrap_cwd)
#define RETURN(value) do { long crt_spawn_return_value__ = (value); \
    if (crt_spawn_return_value__ != 0 && ctx->argv_spill_path[0] != 0) DeleteFileA(ctx->argv_spill_path); \
    finish_owned_spawn_job(owned_group_slot, crt_spawn_return_value__, process.dwProcessId);     release_creation_job(creation_job); \
    free(ctx); return crt_spawn_return_value__; } while (0)
  ctx = (struct crt_windows_spawn_context*)calloc(1, sizeof(*ctx));
  if (ctx == 0) {
    return -ENOMEM;
  }
  if (attr != 0 && (attr->flags & (POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSID)) != 0) {
    if ((attr->flags & POSIX_SPAWN_SETPGROUP) != 0 && attr->pgroup != 0) {
      RETURN(attr->pgroup < 0 ? -EINVAL : -ENOTSUP);
    }
    result = reserve_owned_spawn_job(&owned_group_slot, &owned_group_job);
    if (result != 0) RETURN(result);
  }
  result = resolve_process_application_path(
      path, search_path, application_path, sizeof(application_path));
  if (result != 0) {
    RETURN(result);
  }
  {
    int shebang_has_arg = 0;

    if (windows_read_shebang(application_path, ctx->shebang_interpreter,
                              sizeof(ctx->shebang_interpreter), ctx->shebang_arg,
                              sizeof(ctx->shebang_arg), &shebang_has_arg)) {
      size_t argv_count = 0;
      size_t new_index = 0;
      size_t k;

      memcpy(ctx->shebang_script_path, application_path, sizeof(ctx->shebang_script_path));
      result = resolve_process_application_path(
          ctx->shebang_interpreter, 1, application_path, sizeof(application_path));
      if (result != 0) {
        RETURN(result);
      }
      if (argv != 0) {
        while (argv[argv_count] != 0) {
          ++argv_count;
        }
      }
      if (argv_count > 0) {
        --argv_count; /* original argv[0] is replaced by the resolved script path below */
      }
      if (argv_count + 4 > (sizeof(ctx->shebang_argv) / sizeof(ctx->shebang_argv[0]))) {
        RETURN(-E2BIG);
      }
      ctx->shebang_argv[new_index++] = ctx->shebang_interpreter;
      if (shebang_has_arg) {
        ctx->shebang_argv[new_index++] = ctx->shebang_arg;
      }
      ctx->shebang_argv[new_index++] = ctx->shebang_script_path;
      for (k = 0; k < argv_count; ++k) {
        ctx->shebang_argv[new_index++] = argv[k + 1];
      }
      ctx->shebang_argv[new_index] = 0;
      argv = ctx->shebang_argv;
    }
  }
  native_windows_spawn = getenv("CRT_SPAWN_NATIVE_WINDOWS") != 0 ||
                         envp_has_name(envp, "CRT_SPAWN_NATIVE_WINDOWS");
  result = build_process_command_line(path, argv, command_line, sizeof(command_line));
  if (result == -E2BIG && !native_windows_spawn && argv != 0 && argv[0] != 0) {
    /* A CRT child takes a longer vector out of band (see spill_argv_to_file). A native Windows
     * program has only the command line, so it keeps E2BIG. */
    char* const first_only[2] = {argv[0], 0};

    result = spill_argv_to_file(argv, ctx->argv_spill_path, sizeof(ctx->argv_spill_path));
    if (result == 0) {
      result = build_process_command_line(path, first_only, command_line, sizeof(command_line));
    }
  }
  if (result != 0) {
    RETURN(result);
  }
  memset(&channel, 0, sizeof(channel));
  if (native_windows_spawn) {
    extras[extra_count].name = "CRT_SPAWN_NATIVE_WINDOWS";
    extras[extra_count].value = 0;
    ++extra_count;
    result = __crt_fd_snapshot_export(&fd_snapshot);
    if (result != 0) {
      RETURN(-result);
    }
    fd_snapshot_ready = 1;
    result = prepare_native_windows_spawn_startup(
        actions,
        attr,
        &startup,
        &current_directory,
        current_directory_buffer,
        &fd_snapshot,
        &creation_flags);
    if (result != 0) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      RETURN(result);
    }
    environment_block = build_windows_environment_block(envp, extras, extra_count);
    if (environment_block == 0) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      RETURN(-ENOMEM);
    }
    if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
      creation_flags |= CRT_CREATE_SUSPENDED;
    }
    memset(&process, 0, sizeof(process));
    memset(native_stdio_old_flags, 0, sizeof(native_stdio_old_flags));
    set_native_spawn_stdio_inherit(
        &startup, native_stdio_handles, native_stdio_old_flags, native_stdio_touched);
    process_created = crt_createprocess_with_retry(
            application_path,
            command_line,
            creation_flags,
            environment_block,
            current_directory,
            &startup,
            &process,
            &creation_job,
            &process_error);
    if (!process_created) {
      crt_debug_spawn_trace("native_createprocess_gle", (unsigned long long)process_error);
    }
    restore_native_spawn_stdio_inherit(
        native_stdio_handles, native_stdio_old_flags, native_stdio_touched);
    __crt_fd_snapshot_dispose(&fd_snapshot);
    fd_snapshot_ready = 0;
    free(environment_block);
    if (!process_created) {
      SetLastError(process_error);
      RETURN(fail_last_error());
    }
    test_hold_new_child(process.dwProcessId);
    if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
      creation_job = 0; /* execve(): kept until this process ends */
    }
    if (owned_group_job != 0) {
      result = attach_owned_spawn_job(owned_group_slot, owned_group_job, process.hProcess);
      if (result == 0 && ResumeThread(process.hThread) == (DWORD)0xffffffffUL) result = fail_last_error();
      if (result != 0) {
        TerminateProcess(process.hProcess, 127);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        RETURN(result);
      }
    }
    if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
      __crt_windows_channel_execing(CRT_CHANNEL_EXEC_WAITING); /* never claimed: this process receives */
      if (ResumeThread(process.hThread) == (DWORD)0xffffffffUL) {
        result = fail_last_error();
        __crt_windows_channel_execing(CRT_CHANNEL_EXEC_NONE);
        TerminateProcess(process.hProcess, 127);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        RETURN(result);
      }
    }
    CloseHandle(process.hThread);
    if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
      private_wait_process = process.hProcess;
      private_wait_pid = process.dwProcessId;
      *pid = (long)process.dwProcessId;
      RETURN(0);
    }
    crt_debug_spawn_trace("remember_from_native_spawn", 1);
    remembered = remember_child_process(process.dwProcessId, process.hProcess);
    if (remembered < 0) {
      CloseHandle(process.hProcess);
      RETURN(remembered);
    }
    if (pid != 0) {
      *pid = remembered;
    }
    RETURN(0);
  }
  crt_debug_handle_count("spawn_entry_handles");
  result = __crt_fd_snapshot_export(&fd_snapshot);
  crt_debug_handle_count("after_export_handles");
  crt_debug_spawn_trace("export_entry_count", (unsigned long long)fd_snapshot.count);
  if (result != 0) {
    RETURN(result);
  }
  result = prepare_spawn_startup(
      actions, attr, &startup, &current_directory, current_directory_buffer, &fd_snapshot,
      &creation_flags);
  if (result != 0) {
    __crt_fd_snapshot_dispose(&fd_snapshot);
    RETURN(result);
  }
  fd_snapshot_pipe_mode = 1;
  startup.dwFlags &= ~CRT_STARTF_USESTDHANDLES;
  startup.hStdInput = INVALID_HANDLE_VALUE;
  startup.hStdOutput = INVALID_HANDLE_VALUE;
  startup.hStdError = INVALID_HANDLE_VALUE;
  if (fd_snapshot_pipe_mode) {
    struct {
      DWORD nLength;
      void* lpSecurityDescriptor;
      BOOL bInheritHandle;
    } security_attributes;

    security_attributes.nLength = sizeof(security_attributes);
    security_attributes.lpSecurityDescriptor = 0;
    security_attributes.bInheritHandle = 1;
    if (!CreatePipe(&fd_snapshot_pipe_read, &fd_snapshot_pipe_write, &security_attributes, CRT_PIPE_BUFFER_SIZE)) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      RETURN(fail_last_error());
    }
    crt_debug_handle_count("after_createpipe_handles");
    (void)SetHandleInformation(fd_snapshot_pipe_write, HANDLE_FLAG_INHERIT, 0);
    format_hex_u64((unsigned long long)(uintptr_t)fd_snapshot_pipe_read, bootstrap_pipe_text);
    creation_flags |= CRT_CREATE_SUSPENDED;
  } else {
    result = __crt_fd_snapshot_encode(&fd_snapshot, fd_snapshot_text, sizeof(fd_snapshot_text));
    if (result != 0) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      RETURN(-result);
    }
  }
  fd_snapshot_ready = 1;
  if (current_directory != 0) {
    size_t len = strlen(current_directory);

    if (len >= sizeof(bootstrap_cwd)) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      if (fd_snapshot_pipe_read != 0) {
        CloseHandle(fd_snapshot_pipe_read);
      }
      if (fd_snapshot_pipe_write != 0) {
        CloseHandle(fd_snapshot_pipe_write);
      }
      RETURN(-ENAMETOOLONG);
    }
    memcpy(bootstrap_cwd, current_directory, len + 1);
  } else {
    DWORD cwd_result = GetCurrentDirectoryA((DWORD)sizeof(bootstrap_cwd), bootstrap_cwd);

    if (cwd_result == 0) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      if (fd_snapshot_pipe_read != 0) {
        CloseHandle(fd_snapshot_pipe_read);
      }
      if (fd_snapshot_pipe_write != 0) {
        CloseHandle(fd_snapshot_pipe_write);
      }
      RETURN(fail_last_error());
    }
    if (cwd_result >= (DWORD)sizeof(bootstrap_cwd)) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
      if (fd_snapshot_pipe_read != 0) {
        CloseHandle(fd_snapshot_pipe_read);
      }
      if (fd_snapshot_pipe_write != 0) {
        CloseHandle(fd_snapshot_pipe_write);
      }
      RETURN(-ERANGE);
    }
  }
  if (attr != 0 && (attr->flags & POSIX_SPAWN_SETSIGMASK) != 0) {
    sigmask = attr->sigmask64;
  } else {
    __crt_signal_get_mask(&sigmask);
  }
  sigdefault = attr != 0 && (attr->flags & POSIX_SPAWN_SETSIGDEF) != 0 ? attr->sigdefault64 : 0;
  format_hex_u64((unsigned long long)sigmask, sigmask_text);
  format_hex_u64((unsigned long long)sigdefault, sigdefault_text);
  /* Ignored dispositions cross a program start, as with exec; POSIX_SPAWN_SETSIGDEF overrides. */
  format_hex_u64((unsigned long long)(__crt_signal_ignored_set() & ~sigdefault), sigignore_text);
  add_env_extra(extras, &extra_count, CRT_CHILD_BOOTSTRAP_ENV, CRT_CHILD_BOOTSTRAP_VERSION);
  if (fd_snapshot_pipe_mode) {
    add_env_extra(extras, &extra_count, CRT_FD_SNAPSHOT_PIPE_ENV, bootstrap_pipe_text);
  } else if (fd_snapshot_ready) {
    add_env_extra(extras, &extra_count, CRT_FD_SNAPSHOT_ENV, fd_snapshot_text);
  }
  add_env_extra(extras, &extra_count, CRT_BOOTSTRAP_CWD_ENV, bootstrap_cwd);
  add_env_extra(extras, &extra_count, CRT_BOOTSTRAP_ROOTFS_ENV,
                spawn_environment_value(envp, "CRT_ROOTFS"));
  add_env_extra(extras, &extra_count, CRT_BOOTSTRAP_SIGMASK_ENV, sigmask_text);
  add_env_extra(extras, &extra_count, CRT_BOOTSTRAP_SIGDEFAULT_ENV, sigdefault_text);
  add_env_extra(extras, &extra_count, CRT_BOOTSTRAP_SIGIGNORE_ENV, sigignore_text);
  add_env_extra(extras, &extra_count, CRT_ARGV_FILE_ENV, ctx->argv_spill_path);
  environment_block = build_windows_environment_block(envp, extras, extra_count);
  if (environment_block == 0) {
    if (fd_snapshot_ready) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
    }
    if (fd_snapshot_pipe_read != 0) {
      CloseHandle(fd_snapshot_pipe_read);
    }
    if (fd_snapshot_pipe_write != 0) {
      CloseHandle(fd_snapshot_pipe_write);
    }
    RETURN(-ENOMEM);
  }
  memset(&process, 0, sizeof(process));
  memset(spawn_old_inherit_flags, 0, sizeof(spawn_old_inherit_flags));
  fd_clear_inherit_for_spawn(spawn_inherit_touched, spawn_old_inherit_flags);
  crt_debug_handle_count("before_createprocessa_handles");
  process_created = crt_createprocess_with_retry(
          application_path,
          command_line,
          creation_flags,
          environment_block,
          current_directory,
          &startup,
          &process,
          &creation_job,
          &process_error);
  if (process_created) {
    crt_debug_handle_count("right_after_createprocessa_handles");
  }
  fd_restore_inherit_after_fork(spawn_inherit_touched, spawn_old_inherit_flags);
  if (process_created) {
    crt_debug_handle_count("after_createprocess_handles");
  }
  if (!process_created) {
    crt_debug_spawn_trace("createprocess_gle", (unsigned long long)process_error);
    free(environment_block);
    if (fd_snapshot_ready) {
      __crt_fd_snapshot_dispose(&fd_snapshot);
    }
    if (fd_snapshot_pipe_read != 0) {
      CloseHandle(fd_snapshot_pipe_read);
    }
    if (fd_snapshot_pipe_write != 0) {
      CloseHandle(fd_snapshot_pipe_write);
    }
    SetLastError(process_error);
    RETURN(fail_last_error());
  }
  free(environment_block);
  test_hold_new_child(process.dwProcessId);
  if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
    creation_job = 0; /* execve(): kept until this process ends */
  }
  result = owned_group_job != 0
      ? attach_owned_spawn_job(owned_group_slot, owned_group_job, process.hProcess) : 0;
  if (result != 0) {
    TerminateProcess(process.hProcess, 127);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    __crt_fd_snapshot_dispose(&fd_snapshot);
    if (fd_snapshot_pipe_read != 0) CloseHandle(fd_snapshot_pipe_read);
    if (fd_snapshot_pipe_write != 0) CloseHandle(fd_snapshot_pipe_write);
    RETURN(result);
  }
  if (fd_snapshot_pipe_mode) {
    uint32_t length;

    CloseHandle(fd_snapshot_pipe_read);
    fd_snapshot_pipe_read = 0;
    crt_debug_handle_count("after_close_readend_handles");
    result = fd_snapshot_prepare_child_duplicates(
        &fd_snapshot, process.hProcess, process.dwProcessId);
    crt_debug_handle_count("after_prepare_dup_handles");
    crt_debug_spawn_trace("prepare_dup_remaining_count", (unsigned long long)fd_snapshot.count);
    if (result == 0) {
      result = __crt_fd_snapshot_encode(&fd_snapshot, fd_snapshot_text, sizeof(fd_snapshot_text));
      if (result != 0) {
        result = -result;
      }
    }
    if (result == 0) {
      length = (uint32_t)strlen(fd_snapshot_text);
      if (bootstrap_write_exact(fd_snapshot_pipe_write, &length, (DWORD)sizeof(length)) != 0 ||
          bootstrap_write_exact(fd_snapshot_pipe_write, fd_snapshot_text, length) != 0) {
        result = -EIO;
      }
    }
    if (result == 0) {
      uint64_t channel_values[CRT_SIGNAL_CHANNEL_VALUES];

      /* execve()'s successor (the private wait) takes over this process's own channel, so the
       * parent keeps signalling the same word. A child that cannot get one just cannot be
       * signalled. */
      if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
        __crt_windows_channel_pass_on(process.hProcess, channel_values);
      } else {
        (void)__crt_windows_channel_create(&channel);
        /* A child that starts a group joins that one, not this process's own. */
        __crt_windows_channel_give(&channel, process.hProcess,
                                   owned_group_job != 0 ? &owned_group_sections[owned_group_slot] : 0, channel_values);
      }
      if (bootstrap_write_exact(fd_snapshot_pipe_write, channel_values, (DWORD)sizeof(channel_values)) != 0) {
        result = -EIO;
      }
    }
    CloseHandle(fd_snapshot_pipe_write);
    fd_snapshot_pipe_write = 0;
    if (result != 0) {
      TerminateProcess(process.hProcess, 127);
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
      __crt_windows_channel_discard(&channel);
      if (fd_snapshot_ready) {
        __crt_fd_snapshot_dispose(&fd_snapshot);
      }
      RETURN(result);
    }
  }
  if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
    __crt_windows_channel_execing(CRT_CHANNEL_EXEC_WAITING);
  }
  if ((creation_flags & CRT_CREATE_SUSPENDED) != 0) {
    if (ResumeThread(process.hThread) == (DWORD)0xffffffffUL) {
      result = fail_last_error();
      __crt_windows_channel_execing(CRT_CHANNEL_EXEC_NONE);
      TerminateProcess(process.hProcess, 127);
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
      __crt_windows_channel_discard(&channel);
      if (fd_snapshot_ready) {
        __crt_fd_snapshot_dispose(&fd_snapshot);
      }
      RETURN(result);
    }
  }
  if (fd_snapshot_ready) {
    __crt_fd_snapshot_dispose(&fd_snapshot);
  }
  crt_debug_handle_count("after_dispose_handles");
  CloseHandle(process.hThread);
  if (pid != 0 && *pid == CRT_SPAWN_PRIVATE_WAIT_PID) {
    private_wait_process = process.hProcess;
    private_wait_pid = process.dwProcessId;
    *pid = (long)process.dwProcessId;
    RETURN(0);
  }
  crt_debug_spawn_trace("remember_from_pipe_spawn", 1);
  remembered = remember_child_process(process.dwProcessId, process.hProcess);
  if (remembered < 0) {
    CloseHandle(process.hProcess);
    __crt_windows_channel_discard(&channel);
    RETURN(remembered);
  }
  __crt_windows_channel_remember(process.dwProcessId, &channel);
  if (pid != 0) {
    *pid = remembered;
  }
  RETURN(0);
#undef RETURN
#undef bootstrap_cwd
#undef fd_snapshot_text
#undef current_directory_buffer
#undef process
#undef startup
#undef command_line
#undef application_path
}

/* Blocks until one of `count` (at most 64) children exits, or until a handler installed without
 * SA_RESTART runs on this thread: returns the child's index, -EINTR, or another negative errno. */
static long wait_for_children(const HANDLE* handles, DWORD count) {
  HANDLE all[CRT_FD_TABLE_SIZE];
  unsigned long interrupts = __crt_windows_signal_interrupts();

  memcpy(all, handles, count * sizeof(all[0]));
  for (;;) {
    HANDLE wake;
    DWORD waiting = count;
    DWORD result = CRT_WAIT_TIMEOUT;
    DWORD milliseconds = CRT_INFINITE;
    int blocked = __crt_windows_signal_wait_begin(0);

    wake = __crt_windows_signal_wake_event();
    if (wake != 0 && count < CRT_FD_TABLE_SIZE) {
      all[waiting++] = wake;
    } else {
      milliseconds = 10; /* a full table leaves no room for the event */
    }
    if (!blocked) {
      result = WaitForMultipleObjects(waiting, all, 0, milliseconds);
    }
    (void)__crt_windows_signal_wait_end();
    if (result == CRT_WAIT_FAILED) {
      return fail_last_error();
    }
    if (result >= CRT_WAIT_OBJECT_0 && result < CRT_WAIT_OBJECT_0 + count) {
      return (long)(result - CRT_WAIT_OBJECT_0);
    }
    if (__crt_windows_signal_interrupts() != interrupts) {
      /* A child that is already waitable wins over the interruption. */
      result = WaitForMultipleObjects(count, all, 0, 0);
      return result >= CRT_WAIT_OBJECT_0 && result < CRT_WAIT_OBJECT_0 + count
                 ? (long)(result - CRT_WAIT_OBJECT_0)
                 : -EINTR;
    }
  }
}

void __crt_windows_signal_reaped_child(siginfo_t* info);

long __crt_sys_waitpid(long pid, int* status, int options) {
  HANDLE process;
  HANDLE wait_handles[CRT_FD_TABLE_SIZE];
  int wait_indices[CRT_FD_TABLE_SIZE];
  DWORD wait_count = 0;
  DWORD wait_result;
  DWORD exit_code = 127;
  int index = -1;
  DWORD timeout = CRT_INFINITE;
  DWORD child_pid;
  int unreported;

  if ((options & ~WNOHANG) != 0) {
    return -ENOTSUP;
  }
  if ((options & WNOHANG) != 0) {
    timeout = 0;
  }
  if (pid != -1 && private_wait_process != 0 && private_wait_pid == (DWORD)pid) {
    process = private_wait_process;
    child_pid = private_wait_pid;
    wait_result = WaitForSingleObject(process, timeout);
    if (wait_result != CRT_WAIT_OBJECT_0 && (options & WNOHANG) != 0) {
      return 0;
    }
    if (wait_result == CRT_WAIT_FAILED) {
      return fail_last_error();
    }
    if (wait_result != CRT_WAIT_OBJECT_0) {
      return -ECHILD;
    }
    if (!GetExitCodeProcess(process, &exit_code)) {
      return fail_last_error();
    }
    CloseHandle(process);
    private_wait_process = 0;
    private_wait_pid = 0;
    if (status != 0) {
      *status = child_wait_status(exit_code);
    }
    return (long)child_pid;
  }
  /* waitpid(-1) must wait for whichever child exits first. Selecting the
   * first registered handle and then blocking on it is not equivalent: a
   * later child may already be done while the first is still running. That
   * mismatch deadlocked mksh job accounting and, in FFmpeg's configure,
   * left completed command-substitution fork children registered until the
   * fixed 64-slot table filled with EMFILE. Windows supports exactly 64
   * handles in one WaitForMultipleObjects() call, matching this table. */
  if (pid == -1) {
    int i;

    for (i = 0; i < CRT_FD_TABLE_SIZE; ++i) {
      if (child_process_table[i] != 0) {
        wait_handles[wait_count] = child_process_table[i];
        wait_indices[wait_count] = i;
        ++wait_count;
      }
    }
    if (wait_count == 0) {
      return -ECHILD;
    }
    if (timeout != 0) {
      long found = wait_for_children(wait_handles, wait_count);

      if (found < 0) {
        return found;
      }
      wait_result = CRT_WAIT_OBJECT_0 + (DWORD)found;
    } else {
      wait_result = WaitForMultipleObjects(wait_count, wait_handles, 0, 0);
    }
    if (wait_result == CRT_WAIT_TIMEOUT && (options & WNOHANG) != 0) {
      return 0;
    }
    if (wait_result == CRT_WAIT_FAILED ||
        wait_result < CRT_WAIT_OBJECT_0 ||
        wait_result >= CRT_WAIT_OBJECT_0 + wait_count) {
      return fail_last_error();
    }
    index = wait_indices[wait_result - CRT_WAIT_OBJECT_0];
    process = child_process_table[index];
    child_pid = child_pid_table[index];
  } else {
    process = find_child_process(pid, &index);
    if (process == 0) {
      crt_debug_spawn_trace("waitpid_echild_for_pid", (unsigned long long)(unsigned long)pid);
      return -ECHILD;
    }
    child_pid = child_pid_table[index];
    if (timeout != 0) {
      long found = wait_for_children(&process, 1);

      if (found < 0) {
        return found;
      }
      wait_result = CRT_WAIT_OBJECT_0;
    } else {
      wait_result = WaitForSingleObject(process, 0);
    }
    if (wait_result != CRT_WAIT_OBJECT_0 && (options & WNOHANG) != 0) {
      return 0;
    }
    if (wait_result == CRT_WAIT_FAILED) {
      return fail_last_error();
    }
    if (wait_result != CRT_WAIT_OBJECT_0) {
      return -ECHILD;
    }
  }
  if (!GetExitCodeProcess(process, &exit_code)) {
    long result = fail_last_error();
    return result;
  }
  /* A blocking wait that reaps an exit nothing has reported yet still owes its SIGCHLD: on Linux the
   * handler has run by the time such a call returns (Toybox timeout takes the status there). */
  unreported = (options & WNOHANG) == 0 && child_notified_table[index] == 0;
  forget_child_process_at(index);
  CloseHandle(process);
  crt_debug_handle_count("after_waitpid_reap_handles");
  if (status != 0) {
    *status = child_wait_status(exit_code);
  }
  if (unreported) {
    siginfo_t info;

    fill_child_siginfo(&info, child_pid, exit_code);
    __crt_windows_signal_reaped_child(&info); /* last: the handler may not return */
  }
  return (long)child_pid;
}

void __crt_sys_thread_exit(int status) {
  ExitThread((DWORD)status);
}

void __crt_windows_signal_before_exit(void); /* signal_backend.c */

void __crt_sys_exit(int status) {
  /* Process termination closes every handle abortively: end the connections this process alone
   * holds gracefully first (see crt_socket_is_sole_handle()). */
  if (winsock.shutdown != 0) {
    int fd;

    for (fd = 0; fd < CRT_FD_TABLE_SIZE; ++fd) {
      if (fd_kind[fd] == CRT_FD_KIND_SOCKET && fd_table[fd] != 0 && fd_table[fd] != INVALID_HANDLE_VALUE) {
        SOCKET sock = (SOCKET)(uintptr_t)fd_table[fd];

        if (winsock.closesocket != 0 && crt_socket_is_sole_handle((HANDLE)(uintptr_t)sock)) {
          (void)winsock.shutdown(sock, 1 /* SD_SEND */);
          (void)winsock.closesocket(sock);
        }
      }
    }
  }
  __crt_windows_signal_before_exit();
  ExitProcess((unsigned int)status);
}
