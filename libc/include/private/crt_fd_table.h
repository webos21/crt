#ifndef CRT_PRIVATE_CRT_FD_TABLE_H
#define CRT_PRIVATE_CRT_FD_TABLE_H

#include <stdint.h>

#define CRT_FD_SNAPSHOT_MAGIC 0x43525446U
#define CRT_FD_SNAPSHOT_VERSION 1U
#define CRT_FD_SNAPSHOT_MAX 64U
#define CRT_FD_SOCKET_PROTOCOL_INFO_SIZE 512U

#define CRT_FD_SNAPSHOT_KIND_NONE 0
#define CRT_FD_SNAPSHOT_KIND_FILE 1
#define CRT_FD_SNAPSHOT_KIND_SOCKET 2

#define CRT_FD_SNAPSHOT_FLAG_INHERITABLE 0x00000001U
#define CRT_FD_SNAPSHOT_FLAG_SOCKET_DUPLICATED 0x00000002U
#define CRT_FD_SNAPSHOT_FLAG_REMOTE_PROCESS_HANDLE 0x00000004U
/* Mirrors the exporting fd's O_APPEND state (the only fd_flags bit that
 * matters across a spawn -- FD_CLOEXEC is meaningless on the far side of
 * an exec, and no other flag is tracked in fd_flags at all). Without
 * this, a child process that inherits an fd its parent opened with
 * O_APPEND has no way to know that, and __crt_sys_write() silently
 * writes from the file's current position (0, freshly opened) instead
 * of seeking to the end first -- observed as autoconf's own `printf ...
 * >>confdefs.h` idiom (an external command, unlike mksh's built-in
 * `echo`, so it always goes through this snapshot) losing every write
 * but the last. */
#define CRT_FD_SNAPSHOT_FLAG_APPEND 0x00000008U
/* A SOCK_SEQPACKET AF_UNIX socket (Windows frames it over a stream socket; the child must keep
 * treating it that way). */
#define CRT_FD_SNAPSHOT_FLAG_SEQPACKET 0x00000010U

#define CRT_FD_SNAPSHOT_ENV "CRT_FD_SNAPSHOT"
#define CRT_FD_SNAPSHOT_PIPE_ENV "CRT_FD_SNAPSHOT_PIPE"
#define CRT_CHILD_BOOTSTRAP_ENV "CRT_CHILD_BOOTSTRAP"
#define CRT_CHILD_BOOTSTRAP_VERSION "1"
#define CRT_BOOTSTRAP_CWD_ENV "CRT_BOOTSTRAP_CWD"
#define CRT_BOOTSTRAP_ROOTFS_ENV "CRT_BOOTSTRAP_ROOTFS"
#define CRT_BOOTSTRAP_SIGMASK_ENV "CRT_BOOTSTRAP_SIGMASK"
#define CRT_BOOTSTRAP_SIGDEFAULT_ENV "CRT_BOOTSTRAP_SIGDEFAULT"
#define CRT_BOOTSTRAP_SIGIGNORE_ENV "CRT_BOOTSTRAP_SIGIGNORE"
/* The argument vector of a spawn that does not fit CreateProcess's 32,767-character command line
 * (a Linux program may pass up to ARG_MAX, 2 MiB): the parent writes it to a file and names the
 * file here; the child's startup reads it, deletes the file and unsets this variable. */
#define CRT_ARGV_FILE_ENV "CRT_ARGV_FILE"
#define CRT_ARGV_FILE_MAGIC 0x47524143U /* "CARG" */

struct crt_fd_snapshot_entry {
  int fd;
  int kind;
  unsigned int flags;
  uintptr_t handle;
  unsigned int socket_protocol_info_size;
  unsigned char socket_protocol_info[CRT_FD_SOCKET_PROTOCOL_INFO_SIZE];
};

struct crt_fd_snapshot {
  unsigned int magic;
  unsigned int version;
  unsigned int count;
  unsigned int capacity;
  struct crt_fd_snapshot_entry entries[CRT_FD_SNAPSHOT_MAX];
};

int __crt_fd_snapshot_export(struct crt_fd_snapshot* snapshot);
int __crt_fd_snapshot_import(const struct crt_fd_snapshot* snapshot);
void __crt_fd_snapshot_dispose(struct crt_fd_snapshot* snapshot);
int __crt_fd_snapshot_encode(const struct crt_fd_snapshot* snapshot, char* buffer, unsigned long size);
int __crt_fd_snapshot_decode(const char* text, struct crt_fd_snapshot* snapshot);
int __crt_fd_get_cloexec(int fd);
int __crt_fd_set_cloexec(int fd, int cloexec);
/* __crt_fd_get_status_flags/__crt_fd_set_status_flags (F_GETFL/F_SETFL,
 * O_NONBLOCK above all): defined in libc/src/fd.c itself for Linux/
 * macOS (a direct fcntl(2) forward) and in libc/src/arch/windows/
 * common/syscall.c for Windows (real per-fd-type handling -- no
 * unified syscall to forward to there) -- declared here, unconditionally,
 * so fd.c's own fcntl() can call either implementation the same way on
 * every OS, matching __crt_fd_get_cloexec/__crt_fd_set_cloexec just
 * above. */
int __crt_fd_get_status_flags(int fd);
int __crt_fd_set_status_flags(int fd, int flags);
void __crt_fd_after_fork_child(void);
void __crt_child_bootstrap(void);

/* Windows-only (declared unconditionally since this header carries no OS
 * guards elsewhere; only ever called from Windows aarch64 code). Lets
 * libc/src/arch/windows/common/fork_capable_relaunch.c hand this
 * process's current fd table across its own CreateProcessA() self-
 * relaunch hop, reusing the exact duplicate-into-child + pipe transport
 * __crt_sys_posix_spawn() uses for every ordinary spawn. See the
 * implementation in libc/src/arch/windows/common/syscall.c for the full
 * begin/finish/abort contract. */
int __crt_windows_fd_snapshot_relaunch_begin(unsigned long long* out_pipe_read_handle);
int __crt_windows_fd_snapshot_relaunch_finish(unsigned long long child_process_handle, unsigned long child_pid);
void __crt_windows_fd_snapshot_relaunch_abort(void);

/* Windows-only (same "declared unconditionally" note as the relaunch
 * trio above). The raw Windows HANDLE backing an already-open fd, cast
 * to uintptr_t so this cross-platform header needs no <windows.h> of its
 * own -- 0 if fd is not a real Windows HANDLE-backed entry. Exposes
 * libc/src/arch/windows/common/syscall.c's own private get_fd_handle()
 * for use outside libc itself: the imported libc++ recipe's own
 * filesystem/print/fstream support code needs exactly this (the same
 * capability a real MSVC CRT's _get_osfhandle() provides), and this
 * project's own independent fd model has no other public way to recover
 * a native OS handle from a small-integer fd -- see
 * libstdc++/third_party/win32_shim/windows.h's own _get_osfhandle()
 * shim, the actual consumer. */
uintptr_t __crt_windows_fd_get_handle(int fd);
/* Windows-only: adopts an open kernel HANDLE as a CRT descriptor (close() closes it) so it can be sent with
 * SCM_RIGHTS or inherited like any other. -1 with errno set on failure; the handle then stays the caller's. */
int __crt_windows_fd_adopt_handle(uintptr_t handle);

#endif
