#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <unistd.h>

#include <private/crt_atomic.h>
#include <private/crt_fd_table.h>
#include <private/crt_seqpacket.h>

#ifndef TMP_MAX
#define TMP_MAX 308915776
#endif

long __crt_sys_read(int fd, void* buf, unsigned long count);
long __crt_sys_write(int fd, const void* buf, unsigned long count);
long __crt_sys_fcntl(int fd, int cmd, void* arg);
long __crt_sys_ioctl(int fd, unsigned long request, void* arg);
long __crt_sys_pread(int fd, void* buf, unsigned long count, long long offset);
long __crt_sys_pwrite(int fd, const void* buf, unsigned long count, long long offset);
long __crt_sys_open(const char* path, int flags, unsigned int mode);
long __crt_sys_close(int fd);
long long __crt_sys_lseek(int fd, long long offset, int whence);
long __crt_sys_ftruncate(int fd, long long length);
long __crt_sys_fsync(int fd);
long __crt_sys_access(const char* path, int mode);
long __crt_sys_mkdir(const char* path, unsigned int mode);
long __crt_sys_rmdir(const char* path);
long __crt_sys_chdir(const char* path);
long __crt_sys_fchdir(int fd);
long __crt_sys_chmod(const char* path, unsigned int mode);
long __crt_sys_fchmod(int fd, unsigned int mode);
#if !defined(CRT_TARGET_OS_WINDOWS)
long __crt_sys_umask(unsigned int mask);
#endif
#if defined(CRT_TARGET_OS_MACOS)
long __crt_sys_macos_fcntl(int fd, int cmd, void* arg);
#else
long __crt_sys_getcwd(char* buf, unsigned long size);
#endif
long __crt_sys_dup(int oldfd);
long __crt_sys_dup2(int oldfd, int newfd);
long __crt_sys_pipe(int pipefd[2]);
long __crt_sys_unlink(const char* path);
long __crt_sys_readlink(const char* path, char* buf, unsigned long size);
long __crt_sys_symlink(const char* target, const char* linkpath);
long __crt_sys_link(const char* oldpath, const char* newpath);
long __crt_sys_geteuid(void);
long __crt_sys_fchown(int fd, unsigned int owner, unsigned int group);
long __crt_sys_statfs(const char* path, struct statfs* buf);
long __crt_sys_fstatfs(int fd, struct statfs* buf);
#if defined(CRT_TARGET_OS_LINUX)
long __crt_sys_statx(long dirfd, const char* path, int flags, unsigned int mask, void* statxbuf);
#elif defined(CRT_TARGET_OS_WINDOWS)
long __crt_sys_realpath_path(const char* path, char* resolved_path, unsigned long size);
long __crt_sys_realpath_fd(int fd, char* resolved_path, unsigned long size);
long __crt_sys_isatty(int fd);
long __crt_sys_stat_path(const char* path, struct stat* st);
long __crt_sys_lstat_path(const char* path, struct stat* st);
long __crt_sys_fstat(int fd, struct stat* st);
#elif defined(CRT_TARGET_OS_MACOS)
long __crt_sys_macos_stat64(const char* path, void* statbuf);
long __crt_sys_macos_fstat64(int fd, void* statbuf);
long __crt_sys_macos_lstat64(const char* path, void* statbuf);
long __crt_sys_macos_statfs64(const char* path, void* statfsbuf);
long __crt_sys_macos_fstatfs64(int fd, void* statfsbuf);
#endif

#if defined(CRT_TARGET_OS_LINUX)
#define CRT_AT_FDCWD (-100L)
#define CRT_AT_EMPTY_PATH 0x1000
#define CRT_AT_SYMLINK_NOFOLLOW 0x0100
#define CRT_STATX_BASIC_STATS 0x000007ffU
#define CRT_STATX_ATTR_MODE 0x00000002U
#define CRT_STATX_ATTR_NLINK 0x00000004U
#define CRT_STATX_ATTR_UID 0x00000008U
#define CRT_STATX_ATTR_GID 0x00000010U
#define CRT_STATX_ATTR_ATIME 0x00000020U
#define CRT_STATX_ATTR_MTIME 0x00000040U
#define CRT_STATX_ATTR_CTIME 0x00000080U
#define CRT_STATX_ATTR_INO 0x00000100U
#define CRT_STATX_ATTR_SIZE 0x00000200U
#define CRT_STATX_ATTR_BLOCKS 0x00000400U

struct crt_statx_timestamp {
  int64_t tv_sec;
  uint32_t tv_nsec;
  int32_t reserved;
};

struct crt_statx {
  uint32_t mask;
  uint32_t blksize;
  uint64_t attributes;
  uint32_t nlink;
  uint32_t uid;
  uint32_t gid;
  uint16_t mode;
  uint16_t reserved0;
  uint64_t ino;
  uint64_t size;
  uint64_t blocks;
  uint64_t attributes_mask;
  struct crt_statx_timestamp atime;
  struct crt_statx_timestamp btime;
  struct crt_statx_timestamp ctime;
  struct crt_statx_timestamp mtime;
  uint32_t rdev_major;
  uint32_t rdev_minor;
  uint32_t dev_major;
  uint32_t dev_minor;
  uint64_t spare[14];
};
#endif

#if defined(CRT_TARGET_OS_MACOS)
struct crt_darwin_timespec {
  int64_t tv_sec;
  int64_t tv_nsec;
};

struct crt_darwin_stat64 {
  int32_t dev;
  uint16_t mode;
  uint16_t nlink;
  uint64_t ino;
  uint32_t uid;
  uint32_t gid;
  int32_t rdev;
  int32_t padding0;
  struct crt_darwin_timespec atime;
  struct crt_darwin_timespec mtime;
  struct crt_darwin_timespec ctime;
  struct crt_darwin_timespec birthtime;
  int64_t size;
  int64_t blocks;
  int32_t blksize;
  uint32_t flags;
  uint32_t gen;
  int32_t lspare;
  int64_t qspare[2];
};

struct crt_darwin_statfs64 {
  uint32_t f_bsize;
  int32_t f_iosize;
  uint64_t f_blocks;
  uint64_t f_bfree;
  uint64_t f_bavail;
  uint64_t f_files;
  uint64_t f_ffree;
  fsid_t f_fsid;
  uint32_t f_owner;
  uint32_t f_type;
  uint32_t f_flags;
  uint32_t f_fssubtype;
  char f_fstypename[16];
  char f_mntonname[1024];
  char f_mntfromname[1024];
  uint32_t f_flags_ext;
  uint32_t f_reserved[7];
};

struct crt_darwin_flock {
  int64_t l_start;
  int64_t l_len;
  int32_t l_pid;
  int16_t l_type;
  int16_t l_whence;
};

#define CRT_DARWIN_F_GETLK 7
#define CRT_DARWIN_F_SETLK 8
#define CRT_DARWIN_F_SETLKW 9
#define CRT_DARWIN_F_RDLCK 1
#define CRT_DARWIN_F_UNLCK 2
#define CRT_DARWIN_F_WRLCK 3
#define CRT_DARWIN_FIONREAD 0x4004667fUL
#define CRT_DARWIN_TIOCGPGRP 0x40047477UL
#define CRT_DARWIN_TIOCSPGRP 0x80047476UL
#define CRT_DARWIN_TIOCGETA 0x40487413UL
#define CRT_DARWIN_TIOCGWINSZ 0x40087468UL
#define CRT_DARWIN_TIOCSWINSZ 0x80087467UL

static long macos_fcntl_lock(int fd, int cmd, struct flock* lock);
static long macos_ioctl(int fd, unsigned long request, void* arg);

typedef char crt_darwin_stat64_size_check[
    sizeof(struct crt_darwin_stat64) == 144 ? 1 : -1];

#define CRT_MACOS_F_GETPATH 50
#define CRT_MACOS_MAXPATHLEN 1024
#endif

static long normalize_syscall_result(long result) {
  if (result < 0 && result >= -4095) {
    return __set_errno((int)-result);
  }
  return result;
}

static char fd_snapshot_hex_digit(unsigned int value) {
  return (char)(value < 10 ? '0' + value : 'a' + (value - 10));
}

static int fd_snapshot_hex_value(int c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

static int fd_snapshot_append_hex(char* buffer, unsigned long size, unsigned long* pos, uintptr_t value) {
  char digits[sizeof(uintptr_t) * 2];
  unsigned int count = 0;

  do {
    digits[count++] = fd_snapshot_hex_digit((unsigned int)(value & 0xfU));
    value >>= 4;
  } while (value != 0);
  while (count > 0) {
    if (*pos + 1 >= size) {
      return ENOSPC;
    }
    buffer[(*pos)++] = digits[--count];
  }
  buffer[*pos] = 0;
  return 0;
}

static int fd_snapshot_parse_hex(const char** cursor, uintptr_t* value) {
  uintptr_t parsed = 0;
  int digits = 0;

  while (**cursor != 0 && **cursor != '|' && **cursor != ':' && **cursor != ';') {
    int digit = fd_snapshot_hex_value((unsigned char)**cursor);

    if (digit < 0) {
      return EINVAL;
    }
    parsed = (parsed << 4) | (uintptr_t)digit;
    ++*cursor;
    ++digits;
  }
  if (digits == 0) {
    return EINVAL;
  }
  *value = parsed;
  return 0;
}

static int fd_snapshot_append_bytes(
    char* buffer,
    unsigned long size,
    unsigned long* pos,
    const unsigned char* bytes,
    unsigned int count) {
  static const char hex[] = "0123456789abcdef";
  unsigned int i;

  if (*pos + (unsigned long)count * 2UL >= size) {
    return ENOSPC;
  }
  for (i = 0; i < count; ++i) {
    buffer[(*pos)++] = hex[(bytes[i] >> 4) & 0xfU];
    buffer[(*pos)++] = hex[bytes[i] & 0xfU];
  }
  buffer[*pos] = 0;
  return 0;
}

static int fd_snapshot_parse_bytes(
    const char** cursor,
    unsigned char* bytes,
    unsigned int count) {
  unsigned int i;

  for (i = 0; i < count; ++i) {
    int high = fd_snapshot_hex_value((unsigned char)(*cursor)[0]);
    int low = fd_snapshot_hex_value((unsigned char)(*cursor)[1]);

    if (high < 0 || low < 0) {
      return EINVAL;
    }
    bytes[i] = (unsigned char)((high << 4) | low);
    *cursor += 2;
  }
  return 0;
}

int __crt_fd_snapshot_encode(const struct crt_fd_snapshot* snapshot, char* buffer, unsigned long size) {
  unsigned long pos = 0;
  unsigned int i;
  int result;

  if (snapshot == 0 || buffer == 0 || size == 0 ||
      snapshot->magic != CRT_FD_SNAPSHOT_MAGIC ||
      snapshot->version != CRT_FD_SNAPSHOT_VERSION ||
      snapshot->count > snapshot->capacity ||
      snapshot->capacity > CRT_FD_SNAPSHOT_MAX) {
    return EINVAL;
  }
  buffer[0] = 0;
  result = fd_snapshot_append_hex(buffer, size, &pos, snapshot->version);
  if (result != 0) {
    return result;
  }
  if (pos + 1 >= size) {
    return ENOSPC;
  }
  buffer[pos++] = '|';
  buffer[pos] = 0;
  for (i = 0; i < snapshot->count; ++i) {
    const struct crt_fd_snapshot_entry* entry = &snapshot->entries[i];

    result = fd_snapshot_append_hex(buffer, size, &pos, (uintptr_t)entry->fd);
    if (result != 0 || pos + 1 >= size) {
      return result != 0 ? result : ENOSPC;
    }
    buffer[pos++] = ':';
    result = fd_snapshot_append_hex(buffer, size, &pos, (uintptr_t)entry->kind);
    if (result != 0 || pos + 1 >= size) {
      return result != 0 ? result : ENOSPC;
    }
    buffer[pos++] = ':';
    result = fd_snapshot_append_hex(buffer, size, &pos, (uintptr_t)entry->flags);
    if (result != 0 || pos + 1 >= size) {
      return result != 0 ? result : ENOSPC;
    }
    buffer[pos++] = ':';
    result = fd_snapshot_append_hex(buffer, size, &pos, entry->handle);
    if (result != 0 || pos + 1 >= size) {
      return result != 0 ? result : ENOSPC;
    }
    if (entry->socket_protocol_info_size != 0) {
      buffer[pos++] = ':';
      result = fd_snapshot_append_hex(
          buffer, size, &pos, (uintptr_t)entry->socket_protocol_info_size);
      if (result != 0 || pos + 1 >= size) {
        return result != 0 ? result : ENOSPC;
      }
      buffer[pos++] = ':';
      result = fd_snapshot_append_bytes(
          buffer,
          size,
          &pos,
          entry->socket_protocol_info,
          entry->socket_protocol_info_size);
      if (result != 0 || pos + 1 >= size) {
        return result != 0 ? result : ENOSPC;
      }
    }
    buffer[pos++] = ';';
    buffer[pos] = 0;
  }
  return 0;
}

int __crt_fd_snapshot_decode(const char* text, struct crt_fd_snapshot* snapshot) {
  const char* cursor = text;
  uintptr_t version = 0;
  int result;

  if (text == 0 || snapshot == 0) {
    return EINVAL;
  }
  memset(snapshot, 0, sizeof(*snapshot));
  result = fd_snapshot_parse_hex(&cursor, &version);
  if (result != 0 || *cursor != '|' || version != CRT_FD_SNAPSHOT_VERSION) {
    return EINVAL;
  }
  ++cursor;
  snapshot->magic = CRT_FD_SNAPSHOT_MAGIC;
  snapshot->version = CRT_FD_SNAPSHOT_VERSION;
  snapshot->capacity = CRT_FD_SNAPSHOT_MAX;
  while (*cursor != 0) {
    struct crt_fd_snapshot_entry* entry;
    uintptr_t value = 0;

    if (snapshot->count == CRT_FD_SNAPSHOT_MAX) {
      memset(snapshot, 0, sizeof(*snapshot));
      return EMFILE;
    }
    entry = &snapshot->entries[snapshot->count];
    result = fd_snapshot_parse_hex(&cursor, &value);
    if (result != 0 || *cursor != ':') {
      memset(snapshot, 0, sizeof(*snapshot));
      return EINVAL;
    }
    entry->fd = (int)value;
    ++cursor;
    result = fd_snapshot_parse_hex(&cursor, &value);
    if (result != 0 || *cursor != ':') {
      memset(snapshot, 0, sizeof(*snapshot));
      return EINVAL;
    }
    entry->kind = (int)value;
    ++cursor;
    result = fd_snapshot_parse_hex(&cursor, &value);
    if (result != 0 || *cursor != ':') {
      memset(snapshot, 0, sizeof(*snapshot));
      return EINVAL;
    }
    entry->flags = (unsigned int)value;
    ++cursor;
    result = fd_snapshot_parse_hex(&cursor, &value);
    if (result != 0 || (*cursor != ':' && *cursor != ';')) {
      memset(snapshot, 0, sizeof(*snapshot));
      return EINVAL;
    }
    entry->handle = value;
    if (*cursor == ':') {
      ++cursor;
      result = fd_snapshot_parse_hex(&cursor, &value);
      if (result != 0 ||
          *cursor != ':' ||
          value > CRT_FD_SOCKET_PROTOCOL_INFO_SIZE) {
        memset(snapshot, 0, sizeof(*snapshot));
        return EINVAL;
      }
      ++cursor;
      entry->socket_protocol_info_size = (unsigned int)value;
      result = fd_snapshot_parse_bytes(
          &cursor,
          entry->socket_protocol_info,
          entry->socket_protocol_info_size);
      if (result != 0) {
        memset(snapshot, 0, sizeof(*snapshot));
        return EINVAL;
      }
    }
    if (*cursor != ';') {
      memset(snapshot, 0, sizeof(*snapshot));
      return EINVAL;
    }
    ++cursor;
    ++snapshot->count;
  }
  return 0;
}

#if !defined(CRT_TARGET_OS_WINDOWS)
int __crt_fd_snapshot_export(struct crt_fd_snapshot* snapshot) {
  if (snapshot == 0) {
    return EINVAL;
  }
  memset(snapshot, 0, sizeof(*snapshot));
  snapshot->magic = CRT_FD_SNAPSHOT_MAGIC;
  snapshot->version = CRT_FD_SNAPSHOT_VERSION;
  snapshot->capacity = CRT_FD_SNAPSHOT_MAX;
  return ENOTSUP;
}

int __crt_fd_snapshot_import(const struct crt_fd_snapshot* snapshot) {
  if (snapshot == 0 ||
      snapshot->magic != CRT_FD_SNAPSHOT_MAGIC ||
      snapshot->version != CRT_FD_SNAPSHOT_VERSION ||
      snapshot->count > snapshot->capacity ||
      snapshot->capacity > CRT_FD_SNAPSHOT_MAX) {
    return EINVAL;
  }
  return ENOTSUP;
}

void __crt_fd_snapshot_dispose(struct crt_fd_snapshot* snapshot) {
  if (snapshot != 0) {
    memset(snapshot, 0, sizeof(*snapshot));
  }
}

int __crt_fd_get_cloexec(int fd) {
  long result;

  result = __crt_sys_fcntl(fd, F_GETFD, 0);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return 0;
  }
  return ((int)result & FD_CLOEXEC) != 0;
}

int __crt_fd_set_cloexec(int fd, int cloexec) {
  long result;
  int flags;

  result = __crt_sys_fcntl(fd, F_GETFD, 0);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return -1;
  }
  flags = (int)result;
  if (cloexec) {
    flags |= FD_CLOEXEC;
  } else {
    flags &= ~FD_CLOEXEC;
  }
  result = __crt_sys_fcntl(fd, F_SETFD, (void*)(long)flags);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return -1;
  }
  return 0;
}

/* F_GETFL/F_SETFL (real file status flags -- O_NONBLOCK above all): a
 * direct raw fcntl(2) syscall already implements these correctly for
 * every fd type the kernel itself understands (files, pipes, sockets),
 * so this just forwards to it, the same way __crt_fd_get_cloexec/
 * __crt_fd_set_cloexec already forward F_GETFD/F_SETFD above. Found
 * missing (fcntl()'s own F_GETFL/F_SETFL cases used to be a pure
 * software no-op that discarded the requested flags and always
 * reported success) while porting curl: its own internal wakeup
 * pipe/socketpair fallback (lib/socketpair.c) sets O_NONBLOCK via
 * fcntl() expecting a real non-blocking fd back, then does a
 * best-effort "drain if anything is pending, otherwise don't block"
 * read on it (Curl_wakeup_consume()) -- with O_NONBLOCK silently never
 * actually taking effect, that read blocked forever waiting for data
 * nothing was ever going to write, hanging curl_multi_perform() on its
 * very first call, before it ever reached DNS resolution or opened a
 * real network socket. Root-caused by direct process inspection (only
 * ever one thread, only ever the wakeup pipe fds open, 0% CPU -- a
 * real blocking read, not a busy loop) plus reading this exact
 * function's own source, not guessed. */
int __crt_fd_get_status_flags(int fd) {
  long result = __crt_sys_fcntl(fd, F_GETFL, 0);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return -1;
  }
  return (int)result;
}

int __crt_fd_set_status_flags(int fd, int flags) {
  long result = __crt_sys_fcntl(fd, F_SETFL, (void*)(long)flags);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return -1;
  }
  return 0;
}

void __crt_fd_after_fork_child(void) {
#if defined(CRT_TARGET_OS_MACOS)
  __crt_seqpacket_after_fork_child();
#endif
}
#endif

static char mkstemp_char(unsigned long value) {
  static const char alphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  return alphabet[value % (sizeof(alphabet) - 1)];
}

static int path_is_absolute(const char* path) {
  if (path == 0 || path[0] == 0) {
    return 0;
  }
#if defined(CRT_TARGET_OS_WINDOWS)
  if ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) {
    return path[1] == ':';
  }
  return (path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\');
#else
  return path[0] == '/';
#endif
}

#if !defined(CRT_TARGET_OS_WINDOWS)
/* Only used on macOS (see the CRT_TARGET_OS_MACOS-guarded open() check
 * below); guarded the same way to avoid -Wunused-function on Linux. */
#if defined(CRT_TARGET_OS_MACOS)
static int rootfs_path_is_dev_tty(const char* path) {
  return path != 0 && strcmp(path, "/dev/tty") == 0;
}

static int rootfs_path_is_dev_zero(const char* path) {
  return path != 0 && strcmp(path, "/dev/zero") == 0;
}

static int macos_use_host_dev_tty(void) {
  const char* value = getenv("CRT_USE_HOST_TTY");

  return value != 0 && value[0] == '1' && value[1] == 0;
}
#endif

/* Virtual rootfs top-level names (system, bin, usr, tmp, dev, proc, data,
 * home; see ROOTFS_DIRS in tools/create_rootfs.py) collide lexically with
 * real host top-level directory names on Linux/macOS, so an absolute path
 * cannot be classified as "guest" vs "real host path" by name alone. Instead,
 * prefer the literal path when it already exists on the host: build trees,
 * sysroot/port-prefix paths, tool scripts, and PATH-resolved host toolchain
 * binaries (e.g. /usr/bin/clang) all resolve correctly this way, and only
 * genuinely virtual guest paths (e.g. a hardcoded /bin/sh that only exists
 * under the rootfs) fall through to the CRT_ROOTFS-prefixed form. */
static int host_path_exists(const char* path) {
  char parent[PATH_MAX];
  size_t len;
  size_t i;

  if (__crt_sys_access(path, 0) == 0) {
    return 1;
  }
  /* A path being newly created (open() with O_CREAT, mkdir(), the new side of
   * rename()/symlink(), a fresh mkstemp()-style temp file, ...) will never
   * exist yet even when it names a real host directory. Fall back to
   * checking whether its parent directory is a real, already-existing host
   * directory before deciding this is a virtual guest path. */
  len = strlen(path);
  if (len == 0 || len >= sizeof(parent)) {
    return 0;
  }
  memcpy(parent, path, len + 1);
  for (i = len; i > 0; --i) {
    if (parent[i - 1] == '/') {
      if (i > 1) {
        parent[i - 1] = 0;
      } else {
        parent[1] = 0;
      }
      return __crt_sys_access(parent, 0) == 0;
    }
  }
  return 0;
}

#if defined(CRT_TARGET_OS_MACOS)
/* Real Mach-O API from libSystem, declared locally rather than including the
 * real <mach-o/dyld.h> SDK header (matching this project's existing
 * convention for macOS host APIs, e.g. time.c's clock_gettime_nsec_np() --
 * this is process.c's __crt_sys_execve()-facing twin of the same fix, for
 * the open()/stat()/readlink()-style paths this file owns instead). Unlike
 * Linux, macOS has no real /proc filesystem at all (confirmed empirically:
 * plain `ls /proc` fails with ENOENT on real macOS), so "/proc/self/exe"
 * passed straight through to a raw stat/open syscall always fails; this is
 * the one real, dynamic way to get the current process's own executable
 * path. */
extern int _NSGetExecutablePath(char* buf, unsigned int* bufsize);

static const char* macos_resolve_proc_self_exe(char buffer[PATH_MAX]) {
  unsigned int size = PATH_MAX;

  return _NSGetExecutablePath(buffer, &size) == 0 ? buffer : 0;
}
#endif

static const char* rootfs_path_for_host(const char* path, char buffer[PATH_MAX]) {
  const char* root;
  size_t root_len;
  size_t path_len;

  if (!path_is_absolute(path)) {
    return path;
  }
  if (strcmp(path, "/proc/self/exe") == 0) {
#if defined(CRT_TARGET_OS_MACOS)
    const char* resolved = macos_resolve_proc_self_exe(buffer);

    return resolved != 0 ? resolved : path;
#else
    /* Real Linux kernel /proc/self/exe resolves this natively. */
    return path;
#endif
  }
  if (strcmp(path, "/dev/null") == 0 ||
      strcmp(path, "/dev/tty") == 0 ||
      strcmp(path, "/dev/console") == 0 ||
      strncmp(path, "/proc/self/fd/", 14) == 0) {
    return path;
  }
  root = getenv("CRT_ROOTFS");
  if (root == 0 || root[0] == 0) {
    return path;
  }
  root_len = strlen(root);
  if (strncmp(path, root, root_len) == 0 &&
      (path[root_len] == 0 || path[root_len] == '/')) {
    return path;
  }
  if (host_path_exists(path)) {
    return path;
  }
  path_len = strlen(path);
  if (root_len + path_len + 1 > PATH_MAX) {
    return path;
  }
  memcpy(buffer, root, root_len);
  memcpy(buffer + root_len, path, path_len + 1);
  return buffer;
}

static void rootfs_path_for_guest(char* path) {
  const char* root = getenv("CRT_ROOTFS");
  size_t root_len;
  size_t path_len;

  if (root == 0 || root[0] == 0 || path == 0 || path[0] == 0) {
    return;
  }
  root_len = strlen(root);
  path_len = strlen(path);
  while (root_len > 1 && root[root_len - 1] == '/') {
    --root_len;
  }
  if (path_len < root_len || strncmp(path, root, root_len) != 0) {
    return;
  }
  if (path[root_len] == 0) {
    path[0] = '/';
    path[1] = 0;
    return;
  }
  if (path[root_len] != '/') {
    return;
  }
  memmove(path, path + root_len, path_len - root_len + 1);
}
#endif

#if !defined(CRT_TARGET_OS_LINUX)
/* Virtual /proc files, backed entirely in-process -- Linux already has a
 * real kernel procfs that answers every one of these paths correctly on
 * its own (rootfs_path_for_host()'s host_path_exists() check above passes
 * them straight through unchanged there), so none of this compiles in on
 * Linux. Windows has no /proc at all; macOS has no /proc at all either
 * (a real host fact, not a namespace-policy choice -- see
 * macos_resolve_proc_self_exe()'s own comment above). Scope is narrow and
 * literal, matching TODO.md's own framing ("as porting workloads require
 * them"): only these five exact paths, only for the current process
 * ("self"), nothing recursive or directory-listable. Each file's content
 * is generated fresh into a small stack buffer on every open() and handed
 * to the caller through a real pipe (see open_virtual_proc_pipe() below),
 * so ordinary open()+read()+close() usage works with no synthetic-fd
 * bookkeeping needed on either host -- unlike /dev/urandom/zero on
 * Windows (see syscall.c's CRT_FD_KIND_URANDOM/CRT_FD_KIND_ZERO), nothing
 * here needs to stay "live" across multiple reads. */
#define CRT_VIRTUAL_PROC_MAX 4096

#if defined(CRT_TARGET_OS_MACOS)
/* Real Mach-O API from libSystem (crt_externs.h), declared locally rather
 * than including the real SDK header -- matching this project's existing
 * convention (see macos_resolve_proc_self_exe()'s own comment for
 * _NSGetExecutablePath()). This is the real, dynamic way to reach this
 * process's own argc/argv on macOS, since there is no /proc/self/cmdline
 * to read it from. */
extern int* _NSGetArgc(void);
extern char*** _NSGetArgv(void);
#elif defined(CRT_TARGET_OS_WINDOWS)
/* Storage lives here, inside libc itself, not in crt1.c -- crt1.c's own
 * object is only ever linked into the final executable
 * (CRT_STARTUP_OBJECTS), never into c_shared.dll, so a raw global defined
 * there would leave this file's own copy of it (also compiled into
 * c_shared.dll) permanently unresolved at link time. Same reason
 * libc/src/env.c owns `environ`'s storage rather than crt1.c, and calls it
 * via a setter (__crt_env_set_initial()) instead. Set once by
 * mainCRTStartup(), right before main() runs; never mutated afterward. */
static int windows_argc;
static char** windows_argv;

void __crt_windows_set_args(int argc, char** argv) {
  windows_argc = argc;
  windows_argv = argv;
}
#endif

static int virtual_proc_get_args(int* out_argc, char*** out_argv) {
#if defined(CRT_TARGET_OS_MACOS)
  *out_argc = *_NSGetArgc();
  *out_argv = *_NSGetArgv();
  return 1;
#elif defined(CRT_TARGET_OS_WINDOWS)
  *out_argc = windows_argc;
  *out_argv = windows_argv;
  return 1;
#else
  (void)out_argc;
  (void)out_argv;
  return 0;
#endif
}

static void vproc_appendf(char* buffer, size_t size, size_t* offset, const char* format, ...) {
  va_list args;
  int written;

  if (*offset >= size) {
    return;
  }
  va_start(args, format);
  written = vsnprintf(buffer + *offset, size - *offset, format, args);
  va_end(args);
  if (written > 0) {
    size_t added = (size_t)written;

    if (added > size - *offset) {
      added = size - *offset;
    }
    *offset += added;
  }
}

/* NUL-separated, like the real Linux file -- not a text line format. */
static long build_proc_self_cmdline(char* buffer, size_t size) {
  int argc = 0;
  char** argv = 0;
  size_t offset = 0;
  int i;

  if (!virtual_proc_get_args(&argc, &argv) || argv == 0) {
    return -1;
  }
  for (i = 0; i < argc && argv[i] != 0; ++i) {
    size_t len = strlen(argv[i]) + 1;

    if (offset + len > size) {
      break;
    }
    memcpy(buffer + offset, argv[i], len);
    offset += len;
  }
  return (long)offset;
}

/* NUL-separated "KEY=VALUE" entries, like the real Linux file. Reads this
 * process's own environment, which is exactly the one case a real Linux
 * /proc/self/environ always permits regardless of ptrace policy. */
static long build_proc_self_environ(char* buffer, size_t size) {
  size_t offset = 0;
  int i;

  if (environ == 0) {
    return 0;
  }
  for (i = 0; environ[i] != 0; ++i) {
    size_t len = strlen(environ[i]) + 1;

    if (offset + len > size) {
      break;
    }
    memcpy(buffer + offset, environ[i], len);
    offset += len;
  }
  return (long)offset;
}

static long build_proc_self_status(char* buffer, size_t size) {
  int argc = 0;
  char** argv = 0;
  char name_buf[16];
  const char* name = "?";
  size_t offset = 0;

  if (virtual_proc_get_args(&argc, &argv) && argv != 0 && argc > 0 && argv[0] != 0) {
    const char* base = argv[0];
    const char* cursor;
    size_t name_len;

    for (cursor = base; *cursor != 0; ++cursor) {
      if (*cursor == '/' || *cursor == '\\') {
        base = cursor + 1;
      }
    }
    /* Real Linux truncates comm/Name to 15 bytes (TASK_COMM_LEN - 1);
     * matched here for anything that greps this field expecting that
     * exact shape. */
    name_len = strlen(base);
    if (name_len > 15) {
      name_len = 15;
    }
    memcpy(name_buf, base, name_len);
    name_buf[name_len] = 0;
    name = name_buf;
  }

  vproc_appendf(buffer, size, &offset, "Name:\t%s\n", name);
  /* Always "R (running)": whatever reads its own /proc/self/status is, by
   * definition, running right now. No real per-state tracking exists (or
   * is needed) behind this. */
  vproc_appendf(buffer, size, &offset, "State:\tR (running)\n");
  vproc_appendf(buffer, size, &offset, "Pid:\t%d\n", (int)getpid());
  vproc_appendf(buffer, size, &offset, "PPid:\t%d\n", (int)getppid());
  vproc_appendf(buffer, size, &offset, "Uid:\t%u\t%u\t%u\t%u\n",
      (unsigned)getuid(), (unsigned)getuid(), (unsigned)getuid(), (unsigned)getuid());
  vproc_appendf(buffer, size, &offset, "Gid:\t%u\t%u\t%u\t%u\n",
      (unsigned)getgid(), (unsigned)getgid(), (unsigned)getgid(), (unsigned)getgid());
  vproc_appendf(buffer, size, &offset, "Threads:\t1\n");
  return (long)offset;
}

/* Deliberately minimal: a real per-core jiffies/tick breakdown (user/nice/
 * system/idle/...) needs host-specific timing this PAL does not currently
 * track anywhere, on either host -- reporting fabricated nonzero numbers
 * would be actively misleading, so every counter here is a real, honest
 * zero rather than a guess. What genuinely is real: the "cpu"/"cpuN" line
 * count itself, from the same sysconf(_SC_NPROCESSORS_ONLN) PAL hook
 * docs/porting/sysroot_ports.md already documents (GetSystemInfo on Windows,
 * Darwin sysctl on macOS) -- enough for anything that only wants this
 * file's line shape or core count, not real CPU-time accounting. */
static long build_proc_stat(char* buffer, size_t size) {
  long nproc = sysconf(_SC_NPROCESSORS_ONLN);
  size_t offset = 0;
  int i;

  if (nproc < 1) {
    nproc = 1;
  }
  vproc_appendf(buffer, size, &offset, "cpu  0 0 0 0 0 0 0 0 0 0\n");
  for (i = 0; i < nproc && i < 4096; ++i) {
    vproc_appendf(buffer, size, &offset, "cpu%d 0 0 0 0 0 0 0 0 0 0\n", i);
  }
  vproc_appendf(buffer, size, &offset, "intr 0\n");
  vproc_appendf(buffer, size, &offset, "ctxt 0\n");
  vproc_appendf(buffer, size, &offset, "btime 0\n");
  vproc_appendf(buffer, size, &offset, "processes 1\n");
  return (long)offset;
}

/* One line, describing this PAL's own CRT_ROOTFS mapping rather than
 * claiming a real host filesystem type this code never actually queries
 * (Windows NTFS/ReFS, macOS APFS/HFS+, ...) -- "crtfs" is an honest,
 * clearly-synthetic marker, the same spirit as Linux's own kernel using
 * the literal fstype "rootfs" for its initial ramfs mount. */
static long build_proc_mounts(char* buffer, size_t size) {
  const char* root = getenv("CRT_ROOTFS");
  size_t offset = 0;

  if (root == 0 || root[0] == 0) {
    root = "none";
  }
  vproc_appendf(buffer, size, &offset, "%s / crtfs rw 0 0\n", root);
  return (long)offset;
}

static long build_virtual_proc_content(const char* path, char* buffer, size_t size) {
  if (strcmp(path, "/proc/self/cmdline") == 0) {
    return build_proc_self_cmdline(buffer, size);
  }
  if (strcmp(path, "/proc/self/environ") == 0) {
    return build_proc_self_environ(buffer, size);
  }
  if (strcmp(path, "/proc/self/status") == 0) {
    return build_proc_self_status(buffer, size);
  }
  if (strcmp(path, "/proc/stat") == 0) {
    return build_proc_stat(buffer, size);
  }
  if (strcmp(path, "/proc/mounts") == 0) {
    return build_proc_mounts(buffer, size);
  }
  return -1;
}

static int path_is_virtual_proc(const char* path) {
  return path != 0 &&
      (strcmp(path, "/proc/self/cmdline") == 0 ||
       strcmp(path, "/proc/self/environ") == 0 ||
       strcmp(path, "/proc/self/status") == 0 ||
       strcmp(path, "/proc/stat") == 0 ||
       strcmp(path, "/proc/mounts") == 0);
}

/* Turns generated content into a real, ordinary fd via an anonymous pipe:
 * write the whole thing in (this project's own pipe buffer is comfortably
 * larger than CRT_VIRTUAL_PROC_MAX on every host -- see
 * CRT_PIPE_BUFFER_SIZE's own comment in syscall.c for Windows; real
 * Linux/macOS kernel pipe buffers clear this by a wide margin too), close
 * the write end, hand back the read end. A single-writer-then-close, no
 * concurrent reader needed, exactly matches every real consumer of these
 * files (a sequential read to EOF, then close) -- this is not a general
 * producer/consumer channel. */
static int open_virtual_proc_pipe(const char* content, long length) {
  int fds[2];
  size_t total = 0;

  if (length < 0 || pipe(fds) != 0) {
    return -1;
  }
  while (total < (size_t)length) {
    ssize_t written = write(fds[1], content + total, (size_t)length - total);

    if (written <= 0) {
      close(fds[0]);
      close(fds[1]);
      return -1;
    }
    total += (size_t)written;
  }
  close(fds[1]);
  return fds[0];
}

static int open_virtual_proc_file(const char* path, int flags) {
  char content[CRT_VIRTUAL_PROC_MAX];
  long length;

  if (!path_is_virtual_proc(path)) {
    return -1;
  }
  /* Every file here is read-only, matching real Linux procfs permissions
   * for each of these exact paths. A write-mode open falls through to the
   * real open() call in open() below, which will fail with a real, if
   * slightly different, error (ENOENT rather than Linux's own EACCES) --
   * not worth a dedicated error path for an open mode no real caller of
   * these files legitimately uses. */
  if ((flags & (O_WRONLY | O_RDWR)) != 0) {
    return -1;
  }
  length = build_virtual_proc_content(path, content, sizeof(content));
  if (length < 0) {
    return -1;
  }
  return open_virtual_proc_pipe(content, length);
}

/* Real kernel procfs entries report st_size == 0 too (content is
 * generated on read, not stored ahead of time) -- matched here exactly
 * rather than computing a real size, so a script that stats a real
 * /proc file on Linux and this virtual one on Windows/macOS sees the
 * same shape. */
static int stat_virtual_proc_path(const char* path, struct stat* st) {
  if (!path_is_virtual_proc(path) || st == 0) {
    return 0;
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFREG | S_IRUSR | S_IRGRP | S_IROTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  return 1;
}
#endif

static int path_separator(int c) {
#if defined(CRT_TARGET_OS_WINDOWS)
  return c == '/' || c == '\\';
#else
  return c == '/';
#endif
}

static size_t path_root_length(const char* path) {
#if defined(CRT_TARGET_OS_WINDOWS)
  if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
      path[1] == ':') {
    return path_separator(path[2]) ? 3 : 2;
  }
  if (path_separator(path[0]) && path_separator(path[1])) {
    return 2;
  }
#endif
  return path_separator(path[0]) ? 1 : 0;
}

#if defined(CRT_TARGET_OS_WINDOWS)
static int normalize_absolute_path(const char* input, char* output, size_t output_size) {
  size_t root;
  size_t in_pos;
  size_t out_pos;

  if (input == 0 || output == 0 || output_size == 0) {
    return (int)__set_errno(EINVAL);
  }
  root = path_root_length(input);
  if (root == 0 || root >= output_size) {
    return (int)__set_errno(EINVAL);
  }
  memcpy(output, input, root);
  out_pos = root;
  in_pos = root;

  while (path_separator(input[in_pos])) {
    ++in_pos;
  }
  while (input[in_pos] != 0) {
    size_t part_start = in_pos;
    size_t part_len;

    while (input[in_pos] != 0 && !path_separator(input[in_pos])) {
      ++in_pos;
    }
    part_len = in_pos - part_start;
    while (path_separator(input[in_pos])) {
      ++in_pos;
    }
    if (part_len == 0 || (part_len == 1 && input[part_start] == '.')) {
      continue;
    }
    if (part_len == 2 && input[part_start] == '.' && input[part_start + 1] == '.') {
      if (out_pos > root) {
        --out_pos;
        while (out_pos > root && !path_separator(output[out_pos - 1])) {
          --out_pos;
        }
      }
      continue;
    }
    if (out_pos > root && !path_separator(output[out_pos - 1])) {
      if (out_pos + 1 >= output_size) {
        return (int)__set_errno(ERANGE);
      }
      output[out_pos++] = '/';
    }
    if (out_pos + part_len >= output_size) {
      return (int)__set_errno(ERANGE);
    }
    memcpy(output + out_pos, input + part_start, part_len);
    out_pos += part_len;
  }
  if (out_pos == 0) {
    return (int)__set_errno(EINVAL);
  }
  if (out_pos > 1 && path_separator(output[out_pos - 1])) {
    --out_pos;
  }
  output[out_pos] = 0;
  return 0;
}
#endif

#if !defined(CRT_TARGET_OS_WINDOWS)
static int path_append(char* path, size_t size, const char* component, size_t component_len) {
  size_t len = strlen(path);

  if (component_len == 0) {
    return 0;
  }
  if (len > 1 && !path_separator(path[len - 1])) {
    if (len + 1 >= size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    path[len++] = '/';
  }
  if (len == 0) {
    if (len + 1 >= size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    path[len++] = '/';
  }
  if (len + component_len >= size) {
    return (int)__set_errno(ENAMETOOLONG);
  }
  memcpy(path + len, component, component_len);
  path[len + component_len] = 0;
  return 0;
}

static void path_pop_component(char* path) {
  size_t len = strlen(path);

  while (len > 1 && path_separator(path[len - 1])) {
    path[--len] = 0;
  }
  while (len > 1 && !path_separator(path[len - 1])) {
    path[--len] = 0;
  }
  while (len > 1 && path_separator(path[len - 1])) {
    path[--len] = 0;
  }
  if (len == 0) {
    path[0] = '/';
    path[1] = 0;
  }
}
#endif

static int make_absolute_input(const char* path, char* absolute, size_t size) {
  char cwd[PATH_MAX];
  size_t cwd_len;
  size_t path_len;

  if (path_is_absolute(path)) {
    if (strlen(path) + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    memcpy(absolute, path, strlen(path) + 1);
    return 0;
  }
  if (getcwd(cwd, sizeof(cwd)) == 0) {
    return -1;
  }
  cwd_len = strlen(cwd);
  path_len = strlen(path);
  if (cwd_len + 1 + path_len + 1 > size) {
    return (int)__set_errno(ENAMETOOLONG);
  }
  memcpy(absolute, cwd, cwd_len);
  absolute[cwd_len] = '/';
  memcpy(absolute + cwd_len + 1, path, path_len + 1);
  return 0;
}

#if !defined(CRT_TARGET_OS_WINDOWS)
static int resolve_symlink_path(
    const char* base,
    const char* target,
    const char* remaining,
    char* output,
    size_t size) {
  size_t len = 0;
  size_t target_len = strlen(target);
  size_t remaining_len = strlen(remaining);
  char rest[PATH_MAX];

  /* `remaining` points into `output` (realpath resolves in place): copy it before the target and
   * base overwrite it, or every path with a component after a symlink loses that tail. */
  if (remaining_len + 1 > sizeof(rest)) {
    return (int)__set_errno(ENAMETOOLONG);
  }
  memcpy(rest, remaining, remaining_len + 1);
  remaining = rest;

  if (path_is_absolute(target)) {
    if (target_len + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    memcpy(output, target, target_len + 1);
    len = target_len;
  } else {
    size_t base_len = strlen(base);

    if (base_len + 1 + target_len + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    memcpy(output, base, base_len);
    len = base_len;
    if (len > 1 && !path_separator(output[len - 1])) {
      output[len++] = '/';
    }
    memcpy(output + len, target, target_len + 1);
    len += target_len;
  }
  if (remaining_len != 0) {
    if (len + 1 + remaining_len + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    if (len == 0 || !path_separator(output[len - 1])) {
      output[len++] = '/';
    }
    memcpy(output + len, remaining, remaining_len + 1);
  }
  return 0;
}

static char* realpath_resolve_unix(const char* path, char* output, int output_owned) {
  char input[PATH_MAX];
  char resolved[PATH_MAX];
  unsigned int symlink_count = 0;

  if (make_absolute_input(path, input, sizeof(input)) != 0) {
    if (output_owned) {
      free(output);
    }
    return 0;
  }

restart:
  if (++symlink_count > 41) {
    if (output_owned) {
      free(output);
    }
    __set_errno(ELOOP);
    return 0;
  }
  resolved[0] = '/';
  resolved[1] = 0;
  {
    size_t pos = path_root_length(input);

    while (path_separator(input[pos])) {
      ++pos;
    }
    while (input[pos] != 0) {
      size_t component_start = pos;
      size_t component_len;
      char candidate[PATH_MAX];
      struct stat st;

      while (input[pos] != 0 && !path_separator(input[pos])) {
        ++pos;
      }
      component_len = pos - component_start;
      while (path_separator(input[pos])) {
        ++pos;
      }
      if (component_len == 0 ||
          (component_len == 1 && input[component_start] == '.')) {
        continue;
      }
      if (component_len == 2 && input[component_start] == '.' &&
          input[component_start + 1] == '.') {
        path_pop_component(resolved);
        continue;
      }
      memcpy(candidate, resolved, strlen(resolved) + 1);
      if (path_append(candidate, sizeof(candidate), input + component_start, component_len) != 0) {
        if (output_owned) {
          free(output);
        }
        return 0;
      }
      if (lstat(candidate, &st) != 0) {
        if (output_owned) {
          free(output);
        }
        return 0;
      }
      if (S_ISLNK(st.st_mode)) {
        char target[PATH_MAX];
        ssize_t link_len = readlink(candidate, target, sizeof(target) - 1);

        if (link_len < 0) {
          if (output_owned) {
            free(output);
          }
          return 0;
        }
        target[link_len] = 0;
        if (resolve_symlink_path(resolved, target, input + pos, input, sizeof(input)) != 0) {
          if (output_owned) {
            free(output);
          }
          return 0;
        }
        goto restart;
      }
      memcpy(resolved, candidate, strlen(candidate) + 1);
    }
  }
  if (stat(resolved, &(struct stat){0}) != 0) {
    if (output_owned) {
      free(output);
    }
    return 0;
  }
  if (strlen(resolved) + 1 > PATH_MAX) {
    if (output_owned) {
      free(output);
    }
    __set_errno(ENAMETOOLONG);
    return 0;
  }
  memcpy(output, resolved, strlen(resolved) + 1);
  return output;
}
#endif

#if defined(CRT_TARGET_OS_MACOS)
/* Real eventfd() emulation for macOS (added 2026-09-02): macOS has no
 * eventfd(2) syscall, and until now libc/src/eventfd.c's own eventfd()
 * always returned ENOSYS here for this host -- a real, unimplemented gap,
 * not just an unconfirmed one (see include/sys/eventfd.h's own history).
 * curl's own configure-time feature probe treats a merely-*declared*
 * eventfd() as proof of a real, usable implementation (the exact same
 * class of misdetection already found and fixed for the pre-emulation
 * Windows stub, HISTORY.md's 2026-09-01 entry) -- with the ENOSYS stub
 * still in place here, --disable-threaded-resolver was the only way to
 * keep curl's own resolver-thread wakeup path from silently depending on
 * a syscall that always fails.
 *
 * Design: a real pipe(2) pair is the actual kernel object backing each
 * eventfd -- unlike Windows (no POSIX fd/poll-compatible kernel object to
 * repurpose at all, hence that port's own from-scratch Win32 Event
 * HANDLE + software wait/wake machinery, libc/src/arch/windows/common/
 * syscall.c's own CRT_FD_KIND_EVENTFD), macOS already has a real,
 * poll()/select()/kqueue-compatible, cross-thread-signalable kernel
 * primitive sitting right there. The pipe's read end is the fd handed
 * back to the caller; its write end is kept purely internal (never
 * exposed), used only as a level-triggered "readable" signal: exactly
 * one byte sits in the pipe whenever this eventfd's own software counter
 * (below) is nonzero, and the pipe is drained back to empty the moment
 * the counter returns to zero -- maintained as an invariant by every one
 * of read/write below, including the "counter still nonzero but we just
 * physically consumed the one real byte via a blocking wait" case (the
 * `have_poke_byte` re-poke below), which a naive single-byte-per-write
 * model would otherwise desync from the real counter value in
 * EFD_SEMAPHORE mode. This gives real, correct poll()/select()/kqueue
 * readability and real blocking-read wakeup for free, from the real
 * kernel, without reimplementing that part at all -- only the counter/
 * semaphore-mode bookkeeping on top is this project's own, matching real
 * eventfd(2) read()/write() semantics (see the Windows CRT_FD_KIND_
 * EVENTFD comment just referenced for the full semantics being matched;
 * not repeated a second time here).
 *
 * Known, accepted gap: unlike a real Linux eventfd (one shared open file
 * description, correctly followed across dup()/dup2()/fork()), this
 * table is keyed by the exact fd number eventfd() itself returned -- a
 * dup()'d copy would read/write the real pipe bytes directly, with none
 * of this file's own counter/semaphore logic applied. No known consumer
 * of this project's eventfd() (curl's resolver-thread wakeup pipe chief
 * among them) ever dup()s it; revisit if one ever does. */
#define CRT_MACOS_EVENTFD_MAX 32

struct macos_eventfd_entry {
  int read_fd;
  int write_fd;
  unsigned long long counter;
  unsigned char semaphore;
  unsigned char in_use;
};

static struct macos_eventfd_entry macos_eventfd_table[CRT_MACOS_EVENTFD_MAX];
static crt_spinlock macos_eventfd_lock = CRT_SPINLOCK_INIT;

/* Caller must hold macos_eventfd_lock. */
static struct macos_eventfd_entry* macos_eventfd_find_locked(int fd) {
  int i;
  for (i = 0; i < CRT_MACOS_EVENTFD_MAX; ++i) {
    if (macos_eventfd_table[i].in_use && macos_eventfd_table[i].read_fd == fd) {
      return &macos_eventfd_table[i];
    }
  }
  return 0;
}

static int macos_is_eventfd(int fd) {
  int found;
  crt_spin_lock(&macos_eventfd_lock);
  found = macos_eventfd_find_locked(fd) != 0;
  crt_spin_unlock(&macos_eventfd_lock);
  return found;
}

long __crt_sys_eventfd2(unsigned int initval, int flags) {
  int pipefd[2];
  int i;
  struct macos_eventfd_entry* entry;

  /* Raw-negative-errno return convention throughout this function
   * (matching Linux's own real eventfd2(2) syscall and Windows's own
   * __crt_sys_eventfd2() -- see that function's own comment), NOT the
   * "-1 and set errno" convention macos_eventfd_read()/_write()/_close()
   * below use: libc/src/eventfd.c's own eventfd() wrapper runs this
   * function's result through the same normalize_syscall_result() it
   * already uses for Linux/Windows, which expects exactly this shape. */
  if ((flags & ~(EFD_CLOEXEC | EFD_NONBLOCK | EFD_SEMAPHORE)) != 0) {
    return -EINVAL;
  }
  if (pipe(pipefd) != 0) {
    return -errno;
  }
  /* The write end is a pure implementation detail -- never handed to the
   * caller -- so it must never leak across exec() regardless of the
   * caller's own EFD_CLOEXEC choice for the read end (applied normally,
   * below). */
  if (__crt_fd_set_cloexec(pipefd[1], 1) != 0 ||
      ((flags & EFD_CLOEXEC) != 0 && __crt_fd_set_cloexec(pipefd[0], 1) != 0) ||
      ((flags & EFD_NONBLOCK) != 0 && __crt_fd_set_status_flags(pipefd[0], O_NONBLOCK) != 0)) {
    int saved_errno = errno;
    __crt_sys_close(pipefd[0]);
    __crt_sys_close(pipefd[1]);
    return -saved_errno;
  }

  crt_spin_lock(&macos_eventfd_lock);
  entry = 0;
  for (i = 0; i < CRT_MACOS_EVENTFD_MAX; ++i) {
    if (!macos_eventfd_table[i].in_use) {
      entry = &macos_eventfd_table[i];
      break;
    }
  }
  if (entry == 0) {
    crt_spin_unlock(&macos_eventfd_lock);
    __crt_sys_close(pipefd[0]);
    __crt_sys_close(pipefd[1]);
    return -EMFILE;
  }
  entry->read_fd = pipefd[0];
  entry->write_fd = pipefd[1];
  entry->counter = (unsigned long long)initval;
  entry->semaphore = (unsigned char)((flags & EFD_SEMAPHORE) != 0);
  entry->in_use = 1;
  crt_spin_unlock(&macos_eventfd_lock);

  if (initval != 0) {
    /* Real Darwin write(2) (this file's own __crt_sys_write, not the
     * public write() below): looping back into this exact table entry's
     * own dispatch would be correct in spirit but pointless indirection
     * for a single internal poke byte. */
    unsigned char poke = 1;
    __crt_sys_write(pipefd[1], &poke, 1);
  }
  return pipefd[0];
}

static long macos_eventfd_read(int fd, void* buf, unsigned long count) {
  struct macos_eventfd_entry* entry;
  unsigned long long value;
  int nonblock;
  int have_poke_byte = 0; /* set once a blocking wait below has already
                            * physically consumed the pipe's one real
                            * byte itself, so the "drain"/"restore" steps
                            * once a value is found know not to double-
                            * count it. */

  if (count < sizeof(eventfd_t)) {
    return __set_errno(EINVAL);
  }
  nonblock = (__crt_fd_get_status_flags(fd) & O_NONBLOCK) != 0;

  for (;;) {
    crt_spin_lock(&macos_eventfd_lock);
    entry = macos_eventfd_find_locked(fd);
    if (entry == 0) {
      /* Closed out from under us by another thread mid-wait -- real
       * Linux eventfd has no equivalent race (a real open file
       * description keeps the counter alive until every fd referencing
       * it is closed), but this is at least a safe, honest EBADF rather
       * than touching freed state. */
      crt_spin_unlock(&macos_eventfd_lock);
      return __set_errno(EBADF);
    }
    if (entry->counter != 0) {
      if (entry->semaphore) {
        value = 1;
        entry->counter -= 1;
      } else {
        value = entry->counter;
        entry->counter = 0;
      }
      if (entry->counter == 0) {
        if (!have_poke_byte) {
          /* Fast path (no blocking wait happened): the pipe's own real
           * byte has been sitting there untouched since whichever write()
           * first set the counter nonzero -- drain it now so the pipe's
           * real readiness matches "counter is 0" again. Non-blocking
           * regardless of this fd's own O_NONBLOCK: the byte is known to
           * be there (we just made the counter 0 ourselves, under this
           * same lock), so this can never actually block. */
          unsigned char discard;
          __crt_sys_read(entry->read_fd, &discard, 1);
        }
      } else if (have_poke_byte) {
        /* EFD_SEMAPHORE, counter > 1: our own blocking wait below already
         * physically consumed the pipe's one real byte, but the counter
         * is still nonzero (more semaphore "posts" remain) -- restore the
         * pipe's own readiness signal so another waiter's poll()/blocking
         * read() still sees this eventfd as readable. Also naturally
         * wakes exactly one other thread already blocked in the wait
         * below, if any -- the correct cascading behavior for multiple
         * concurrent semaphore-mode waiters. */
        unsigned char poke = 1;
        __crt_sys_write(entry->write_fd, &poke, 1);
      }
      crt_spin_unlock(&macos_eventfd_lock);
      memcpy(buf, &value, sizeof(value));
      return (long)sizeof(value);
    }
    crt_spin_unlock(&macos_eventfd_lock);
    if (nonblock) {
      return __set_errno(EAGAIN);
    }
    /* Real blocking wait: pause on the real pipe fd until a writer's own
     * poke byte arrives, then loop back and re-check the counter under
     * the lock (another reader may have won the race for it in the
     * meantime -- looping, not assuming, is what keeps this correct
     * under concurrent readers). */
    {
      unsigned char poke;
      long n = __crt_sys_read(fd, &poke, 1);
      if (n < 0 && n != -EINTR) {
        return __set_errno((int)-n);
      }
      if (n == 1) {
        have_poke_byte = 1;
      }
    }
  }
}

static long macos_eventfd_write(int fd, const void* buf, unsigned long count) {
  struct macos_eventfd_entry* entry;
  unsigned long long value;
  unsigned char was_zero;

  if (count < sizeof(eventfd_t)) {
    return __set_errno(EINVAL);
  }
  memcpy(&value, buf, sizeof(value));
  if (value == (unsigned long long)-1) {
    return __set_errno(EINVAL);
  }

  crt_spin_lock(&macos_eventfd_lock);
  entry = macos_eventfd_find_locked(fd);
  if (entry == 0) {
    crt_spin_unlock(&macos_eventfd_lock);
    return __set_errno(EBADF);
  }
  /* Real eventfd(2) semantics: a write that would take the counter past
   * UINT64_MAX-1 blocks (or EAGAINs, non-blocking) until enough reads
   * make room. No consumer of this project's eventfd() ever writes more
   * than a handful of times between reads (a resolver-thread wakeup
   * pipe has at most one pending "wake up" outstanding at a time), so
   * genuinely blocking a writer here -- which would need its own,
   * separate wait/wake path on top of everything above, for a case real
   * usage never reaches -- is accepted as a documented, narrow gap: this
   * returns EAGAIN unconditionally on overflow instead, even for a
   * blocking fd. */
  if (entry->counter > (unsigned long long)-2 - value) {
    crt_spin_unlock(&macos_eventfd_lock);
    return __set_errno(EAGAIN);
  }
  was_zero = (unsigned char)(entry->counter == 0);
  entry->counter += value;
  if (was_zero && value != 0) {
    unsigned char poke = 1;
    __crt_sys_write(entry->write_fd, &poke, 1);
  }
  crt_spin_unlock(&macos_eventfd_lock);
  return (long)sizeof(value);
}

/* No-op if fd was never a tracked eventfd's read end -- close() below
 * still closes fd itself either way. */
static void macos_eventfd_close(int fd) {
  struct macos_eventfd_entry* entry;
  int write_fd;

  crt_spin_lock(&macos_eventfd_lock);
  entry = macos_eventfd_find_locked(fd);
  if (entry == 0) {
    crt_spin_unlock(&macos_eventfd_lock);
    return;
  }
  write_fd = entry->write_fd;
  entry->in_use = 0;
  crt_spin_unlock(&macos_eventfd_lock);
  __crt_sys_close(write_fd);
}
#endif /* CRT_TARGET_OS_MACOS */

ssize_t read(int fd, void* buf, size_t count) {
#if defined(CRT_TARGET_OS_MACOS)
  if (macos_is_eventfd(fd)) {
    return (ssize_t)macos_eventfd_read(fd, buf, (unsigned long)count);
  }
  if (__crt_seqpacket_fd(fd)) {
    return __crt_seqpacket_read(fd, buf, count);
  }
#endif
  return (ssize_t)normalize_syscall_result(__crt_sys_read(fd, buf, (unsigned long)count));
}

ssize_t write(int fd, const void* buf, size_t count) {
#if defined(CRT_TARGET_OS_MACOS)
  if (macos_is_eventfd(fd)) {
    return (ssize_t)macos_eventfd_write(fd, buf, (unsigned long)count);
  }
  if (__crt_seqpacket_fd(fd)) {
    return __crt_seqpacket_write(fd, buf, count);
  }
#endif
  return (ssize_t)normalize_syscall_result(__crt_sys_write(fd, buf, (unsigned long)count));
}

ssize_t readv(int fd, const struct iovec* iov, int iovcnt) {
  ssize_t total = 0;
  int i;

#if defined(CRT_TARGET_OS_MACOS)
  if (__crt_seqpacket_fd(fd)) {
    /* One record spread over the vectors, not one record per vector. */
    struct msghdr msg;

    if (iovcnt < 0 || iovcnt > IOV_MAX || (iovcnt > 0 && iov == 0)) {
      return (ssize_t)__set_errno(iovcnt > 0 && iov == 0 ? EFAULT : EINVAL);
    }
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = (struct iovec*)iov;
    msg.msg_iovlen = iovcnt;
    return recvmsg(fd, &msg, 0);
  }
#endif

  if (iovcnt < 0 || iovcnt > IOV_MAX) {
    return (ssize_t)__set_errno(EINVAL);
  }
  if (iovcnt > 0 && iov == 0) {
    return (ssize_t)__set_errno(EFAULT);
  }
  for (i = 0; i < iovcnt; ++i) {
    char* base = (char*)iov[i].iov_base;
    size_t remaining = iov[i].iov_len;

    if (remaining != 0 && base == 0) {
      return total != 0 ? total : (ssize_t)__set_errno(EFAULT);
    }
    while (remaining != 0) {
      size_t requested = remaining;
      ssize_t n = read(fd, base, remaining);

      if (n < 0) {
        return total != 0 ? total : n;
      }
      if (n == 0) {
        return total;
      }
      total += n;
      base += n;
      remaining -= (size_t)n;
      if ((size_t)n < requested) {
        return total;
      }
    }
  }
  return total;
}

ssize_t writev(int fd, const struct iovec* iov, int iovcnt) {
  ssize_t total = 0;
  int i;

#if defined(CRT_TARGET_OS_MACOS)
  if (__crt_seqpacket_fd(fd)) {
    struct msghdr msg;

    if (iovcnt < 0 || iovcnt > IOV_MAX || (iovcnt > 0 && iov == 0)) {
      return (ssize_t)__set_errno(iovcnt > 0 && iov == 0 ? EFAULT : EINVAL);
    }
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = (struct iovec*)iov;
    msg.msg_iovlen = iovcnt;
    return sendmsg(fd, &msg, 0);
  }
#endif

  if (iovcnt < 0 || iovcnt > IOV_MAX) {
    return (ssize_t)__set_errno(EINVAL);
  }
  if (iovcnt > 0 && iov == 0) {
    return (ssize_t)__set_errno(EFAULT);
  }
  for (i = 0; i < iovcnt; ++i) {
    const char* base = (const char*)iov[i].iov_base;
    size_t remaining = iov[i].iov_len;

    if (remaining != 0 && base == 0) {
      return total != 0 ? total : (ssize_t)__set_errno(EFAULT);
    }
    while (remaining != 0) {
      size_t requested = remaining;
      ssize_t n = write(fd, base, remaining);

      if (n < 0) {
        return total != 0 ? total : n;
      }
      if (n == 0) {
        return total;
      }
      total += n;
      base += n;
      remaining -= (size_t)n;
      if ((size_t)n < requested) {
        return total;
      }
    }
  }
  return total;
}

ssize_t pread(int fd, void* buf, size_t count, off_t offset) {
  if (offset < 0) {
    return (ssize_t)__set_errno(EINVAL);
  }
  return (ssize_t)normalize_syscall_result(
      __crt_sys_pread(fd, buf, (unsigned long)count, (long long)offset));
}

ssize_t pwrite(int fd, const void* buf, size_t count, off_t offset) {
  if (offset < 0) {
    return (ssize_t)__set_errno(EINVAL);
  }
  return (ssize_t)normalize_syscall_result(
      __crt_sys_pwrite(fd, buf, (unsigned long)count, (long long)offset));
}

int open(const char* path, int flags, ...) {
  unsigned int mode = 0;
#if defined(CRT_TARGET_OS_LINUX)
  /* The kernel's own O_CLOEXEC value, applied atomically by the open itself. */
  int syscall_flags = flags;
#else
  /* Applied below through fcntl(F_SETFD): this project's O_CLOEXEC value is not the host's. */
  int syscall_flags = flags & ~O_CLOEXEC;
#endif
  va_list args;
  int fd;
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if ((flags & O_CREAT) != 0) {
    va_start(args, flags);
    mode = (unsigned int)va_arg(args, int);
    va_end(args);
  }

  if ((flags & O_DIRECTORY) != 0) {
    syscall_flags &= ~O_DIRECTORY;
  }
#if !defined(CRT_TARGET_OS_LINUX)
  {
    int vfd = open_virtual_proc_file(path, syscall_flags);

    if (vfd >= 0) {
      return vfd;
    }
  }
#endif
#if !defined(CRT_TARGET_OS_WINDOWS)
#if defined(CRT_TARGET_OS_MACOS)
  if (rootfs_path_is_dev_tty(path) && !macos_use_host_dev_tty()) {
    return (int)__set_errno(ENXIO);
  }
  /* Darwin's real /dev/zero is readable but rejects write-only opens on this
   * host. Bionic/Linux accept writes and discard them, so write-only opens can
   * be represented exactly by the real /dev/null without adding another PAL fd
   * kind. Read paths still use the real /dev/zero. */
  if (rootfs_path_is_dev_zero(path) && (syscall_flags & O_ACCMODE) == O_WRONLY) {
    path = "/dev/null";
  } else
#endif
  {
  path = rootfs_path_for_host(path, translated_path);
  }
#endif
  fd = (int)normalize_syscall_result(__crt_sys_open(path, syscall_flags, mode));
  if (fd < 0) {
    return -1;
  }
#if !defined(CRT_TARGET_OS_LINUX)
  if ((flags & O_CLOEXEC) != 0 && __crt_fd_set_cloexec(fd, 1) != 0) {
    int saved_errno = errno;

    close(fd);
    errno = saved_errno;
    return -1;
  }
#endif
  if ((flags & O_DIRECTORY) != 0) {
    struct stat st;

    if (fstat(fd, &st) != 0) {
      int saved_errno = errno;
      close(fd);
      errno = saved_errno;
      return -1;
    }
    if (!S_ISDIR(st.st_mode)) {
      close(fd);
      return (int)__set_errno(ENOTDIR);
    }
  }
  return fd;
}

int creat(const char* path, mode_t mode) {
  return open(path, O_CREAT | O_WRONLY | O_TRUNC, mode);
}

static int make_at_path(int dirfd, const char* path, char* buffer, size_t size) {
  int written;

  if (path == 0 || buffer == 0 || size == 0) {
    return (int)__set_errno(EINVAL);
  }
  if (dirfd == AT_FDCWD || path_is_absolute(path)) {
    if (strlen(path) + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    strcpy(buffer, path);
    return 0;
  }
#if defined(CRT_TARGET_OS_LINUX)
  written = snprintf(buffer, size, "/proc/self/fd/%d/%s", dirfd, path);
  if (written < 0 || (size_t)written >= size) {
    return (int)__set_errno(ENAMETOOLONG);
  }
  return 0;
#elif defined(CRT_TARGET_OS_MACOS)
  {
    char dir_path[CRT_MACOS_MAXPATHLEN];
    size_t dir_len;
    size_t path_len;
    long result;

    (void)written;
    memset(dir_path, 0, sizeof(dir_path));
    result = __crt_sys_macos_fcntl(dirfd, CRT_MACOS_F_GETPATH, dir_path);
    if (result < 0 && result >= -4095) {
      return (int)__set_errno((int)-result);
    }
    dir_len = strlen(dir_path);
    path_len = strlen(path);
    if (dir_len + 1 + path_len + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    memcpy(buffer, dir_path, dir_len);
    if (dir_len == 0 || buffer[dir_len - 1] != '/') {
      buffer[dir_len++] = '/';
    }
    memcpy(buffer + dir_len, path, path_len + 1);
    return 0;
  }
#elif defined(CRT_TARGET_OS_WINDOWS)
  {
    char dir_path[PATH_MAX];
    size_t dir_len;
    size_t path_len;
    long result;

    (void)written;
    result = __crt_sys_realpath_fd(dirfd, dir_path, sizeof(dir_path));
    if (result < 0 && result >= -4095) {
      return (int)__set_errno((int)-result);
    }
    dir_len = strlen(dir_path);
    path_len = strlen(path);
    if (dir_len + 1 + path_len + 1 > size) {
      return (int)__set_errno(ENAMETOOLONG);
    }
    memcpy(buffer, dir_path, dir_len);
    if (dir_len == 0 || (buffer[dir_len - 1] != '/' && buffer[dir_len - 1] != '\\')) {
      buffer[dir_len++] = '\\';
    }
    memcpy(buffer + dir_len, path, path_len + 1);
    return 0;
  }
#else
  (void)written;
  return (int)__set_errno(ENOTSUP);
#endif
}

int openat(int dirfd, const char* path, int flags, ...) {
  unsigned int mode = 0;
  va_list args;
  char resolved[PATH_MAX];

  if ((flags & O_CREAT) != 0) {
    va_start(args, flags);
    mode = (unsigned int)va_arg(args, int);
    va_end(args);
  }
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return open(resolved, flags, mode);
}

static char* fill_temp_template(char* template_path, int create_file, int open_flags, int* fd_out) {
  static unsigned long counter;
  size_t length;
  size_t suffix;
  size_t x_count = 0;
  unsigned long attempt;

  if (fd_out != 0) {
    *fd_out = -1;
  }
  if (template_path == 0) {
    errno = EINVAL;
    return 0;
  }
  length = strlen(template_path);
  suffix = length;
  while (suffix > 0 && template_path[suffix - 1] == 'X') {
    --suffix;
    ++x_count;
  }
  if (x_count < 6) {
    errno = EINVAL;
    return 0;
  }

  for (attempt = 0; attempt < TMP_MAX; ++attempt) {
    unsigned long value = counter++ ^ (unsigned long)getpid() ^ (attempt << 16);
    size_t i;

    for (i = 0; i < x_count; ++i) {
      template_path[suffix + i] = mkstemp_char(value);
      value = value / 62UL + 0x9e3779b9UL;
    }
    if (create_file) {
      int fd = open(template_path, O_CREAT | O_EXCL | O_RDWR | open_flags, 0600);
      if (fd >= 0) {
        if (fd_out != 0) {
          *fd_out = fd;
        }
        return template_path;
      }
      if (errno != EEXIST) {
        return 0;
      }
    } else if (access(template_path, F_OK) != 0) {
      if (errno == ENOENT) {
        return template_path;
      }
      return 0;
    }
  }

  errno = EEXIST;
  return 0;
}

char* mktemp(char* template_path) {
  char* result = fill_temp_template(template_path, 0, 0, 0);

  if (result == 0 && template_path != 0) {
    template_path[0] = 0;
  }
  return result;
}

int mkstemp(char* template_path) {
  int fd = -1;

  if (fill_temp_template(template_path, 1, 0, &fd) == 0) {
    return -1;
  }
  return fd;
}

int fallocate(int fd, int mode, off_t offset, off_t length) {
#if defined(CRT_TARGET_OS_LINUX)
  long result = syscall(SYS_fallocate, (long)fd, (long)mode, (long)offset, (long)length);

  if (result < 0) {
    return -1;
  }
  return 0;
#else
  (void)fd;
  (void)mode;
  (void)offset;
  (void)length;
  errno = ENOTSUP;
  return -1;
#endif
}

int fallocate64(int fd, int mode, off_t offset, off_t length) {
  return fallocate(fd, mode, offset, length);
}

/* mkostemp(): Bionic (API 23) -- mkstemp() with extra open(2) flags; the flags
 * Bionic documents are O_CLOEXEC, O_APPEND and O_SYNC; O_SYNC is not defined by
 * this <fcntl.h> yet, so it is not passed through. */
int mkostemp(char* template_path, int flags) {
  int fd = -1;

  if (fill_temp_template(template_path, 1, flags & (O_CLOEXEC | O_APPEND), &fd) == 0) {
    return -1;
  }
  return fd;
}

char* mkdtemp(char* template_path) {
  char* result = fill_temp_template(template_path, 0, 0, 0);

  if (result == 0) {
    return 0;
  }
  if (mkdir(result, 0700) != 0) {
    return 0;
  }
  return result;
}

int close(int fd) {
  if (fd < 0) {
    return (int)__set_errno(EBADF);
  }
#if defined(CRT_TARGET_OS_MACOS)
  macos_eventfd_close(fd);
  __crt_seqpacket_close(fd);
#endif
  return (int)normalize_syscall_result(__crt_sys_close(fd));
}

off_t lseek(int fd, off_t offset, int whence) {
  long long result = __crt_sys_lseek(fd, (long long)offset, whence);
  if (result < 0 && result >= -4095) {
    return (off_t)__set_errno((int)-result);
  }
  return (off_t)result;
}

int access(const char* path, int mode) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0 || (mode & ~(R_OK | W_OK | X_OK)) != 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_LINUX)
  if (path_is_virtual_proc(path)) {
    /* Every virtual /proc path here is real-Linux-read-only; W_OK/X_OK
     * against one of them is a real "no". */
    return (mode & (W_OK | X_OK)) != 0 ? (int)__set_errno(EACCES) : 0;
  }
#endif
#if !defined(CRT_TARGET_OS_WINDOWS)
#if defined(CRT_TARGET_OS_MACOS)
  if (rootfs_path_is_dev_zero(path)) {
    return (mode & X_OK) != 0 ? (int)__set_errno(EACCES) : 0;
  }
#endif
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_access(path, mode));
}

int faccessat(int dirfd, const char* path, int mode, int flags) {
  char resolved[PATH_MAX];

  if ((flags & ~(AT_EACCESS | AT_SYMLINK_NOFOLLOW)) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return access(resolved, mode);
}

int mkdir(const char* path, mode_t mode) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_mkdir(path, (unsigned int)mode));
}

int rmdir(const char* path) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_rmdir(path));
}

int chdir(const char* path) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_chdir(path));
}

int fchdir(int fd) {
  return (int)normalize_syscall_result(__crt_sys_fchdir(fd));
}

int unlink(const char* path) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_unlink(path));
}

int unlinkat(int dirfd, const char* path, int flags) {
  char resolved[PATH_MAX];

  if ((flags & ~AT_REMOVEDIR) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  if ((flags & AT_REMOVEDIR) != 0) {
    return rmdir(resolved);
  }
  return unlink(resolved);
}

int ftruncate(int fd, off_t length) {
  if (length < 0) {
    return (int)__set_errno(EINVAL);
  }
  return (int)normalize_syscall_result(__crt_sys_ftruncate(fd, (long long)length));
}

int fsync(int fd) {
  return (int)normalize_syscall_result(__crt_sys_fsync(fd));
}

int fdatasync(int fd) {
  return fsync(fd);
}

int truncate(const char* path, off_t length) {
  int fd;
  int result;

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
  if (length < 0) {
    return (int)__set_errno(EINVAL);
  }
  fd = open(path, O_WRONLY);
  if (fd < 0) {
    return -1;
  }
  result = ftruncate(fd, length);
  if (close(fd) != 0 && result == 0) {
    return -1;
  }
  return result;
}

int chmod(const char* path, mode_t mode) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (int)normalize_syscall_result(__crt_sys_chmod(path, (unsigned int)mode));
}

int fchmod(int fd, mode_t mode) {
  return (int)normalize_syscall_result(__crt_sys_fchmod(fd, (unsigned int)mode));
}

mode_t umask(mode_t mask) {
#if defined(CRT_TARGET_OS_WINDOWS)
  static mode_t current_umask;
  mode_t previous = current_umask;

  current_umask = mask & 0777;
  return previous;
#else
  long result = __crt_sys_umask((unsigned int)mask);

  if (result < 0 && result >= -4095) {
    return (mode_t)__set_errno((int)-result);
  }
  return (mode_t)result;
#endif
}

// Fills a caller-supplied, already-non-null/non-zero-size buffer. Callable
// directly by getcwd() below when the caller passed a real buffer, or via
// a freshly malloc()'d one when it didn't (see getcwd()'s own comment).
static char* getcwd_into(char* buf, size_t size) {
#if defined(CRT_TARGET_OS_MACOS)
  char path[CRT_MACOS_MAXPATHLEN];
  size_t length;
  int fd;
  long result;

  fd = open(".", O_RDONLY);
  if (fd < 0) {
    return 0;
  }
  memset(path, 0, sizeof(path));
  result = __crt_sys_macos_fcntl(fd, CRT_MACOS_F_GETPATH, path);
  close(fd);
  if (result < 0 && result >= -4095) {
    __set_errno((int)-result);
    return 0;
  }
  length = strlen(path);
  if (length + 1 > size) {
    __set_errno(ERANGE);
    return 0;
  }
  memcpy(buf, path, length + 1);
  rootfs_path_for_guest(buf);
  return buf;
#else
  long result;

  result = __crt_sys_getcwd(buf, (unsigned long)size);
  if (result < 0 && result >= -4095) {
    __set_errno((int)-result);
    return 0;
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  rootfs_path_for_guest(buf);
#endif
  return buf;
#endif
}

// getcwd(NULL, 0) (and, more loosely, getcwd(NULL, size>0)) is a real
// POSIX.1-2008/GNU extension -- "allocate a buffer as large as necessary
// automatically", not an error -- and Android Bionic's own getcwd()
// (bionic/libc/bionic/getcwd.cpp) implements exactly this: buf==NULL
// mallocs `size` bytes (defaulting to PATH_MAX when size==0, since the
// real cwd length is not known ahead of the underlying getcwd call, and
// unlike glibc's own grow-and-retry loop, Bionic does not resize on
// ERANGE either -- matched here for the same reason: PATH_MAX already
// covers every real path this PAL can produce). Only a *non-null* buf
// with size==0 is the real error case (a caller-owned buffer with no
// usable capacity at all). Found missing while enabling toybox's `which`
// applet: its own xgetcwd() (shell/toybox/src/lib/xwrap.c) calls exactly
// `getcwd(NULL, 0)`, which used to fail outright with EINVAL here.
char* getcwd(char* buf, size_t size) {
  char* allocated;
  char* result;

  if (buf != 0) {
    if (size == 0) {
      __set_errno(EINVAL);
      return 0;
    }
    return getcwd_into(buf, size);
  }
  allocated = (char*)malloc(size != 0 ? size : PATH_MAX);
  if (allocated == 0) {
    __set_errno(ENOMEM);
    return 0;
  }
  result = getcwd_into(allocated, size != 0 ? size : PATH_MAX);
  if (result == 0) {
    free(allocated);
    return 0;
  }
  return result;
}

#if defined(CRT_TARGET_OS_WINDOWS)
/* "C:\\dir/file" -> "/c/dir/file" in place (never longer). Other spellings (UNC, devices) are kept. */
static void posix_drive_spelling(char* path) {
  char letter = path[0];
  size_t i;

  if (!((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z')) || path[1] != ':' ||
      (path[2] != '\\' && path[2] != '/')) {
    return;
  }
  path[0] = '/';
  path[1] = (char)(letter | 0x20);
  for (i = 2; path[i] != 0; ++i) {
    if (path[i] == '\\') {
      path[i] = '/';
    }
  }
  if (i == 3) {
    path[2] = 0; /* drive root: "/c" */
  }
}
#endif

char* realpath(const char* path, char* resolved_path) {
  char* output = resolved_path;
  struct stat st;

  if (path == 0) {
    __set_errno(EINVAL);
    return 0;
  }
  if (stat(path, &st) != 0) {
    return 0;
  }
  if (output == 0) {
    output = (char*)malloc(PATH_MAX);
    if (output == 0) {
      __set_errno(ENOMEM);
      return 0;
    }
  }

#if defined(CRT_TARGET_OS_WINDOWS)
  {
    char absolute[PATH_MAX];

    if (__crt_sys_realpath_path(path, absolute, sizeof(absolute)) == 0) {
      if (normalize_absolute_path(absolute, output, PATH_MAX) == 0) {
        /* A "/"-rooted caller ("/c/dir", or a rootfs path) expects a "/"-rooted result: POSIX code
         * treats "C:\dir" as relative. A drive-spelled or relative input keeps the host spelling. */
        if (path[0] == '/' && path[1] != '/') {
          posix_drive_spelling(output);
        }
        return output;
      }
      if (resolved_path == 0) {
        free(output);
      }
      return 0;
    }
  }

  if (path_is_absolute(path)) {
    if (normalize_absolute_path(path, output, PATH_MAX) != 0) {
      if (resolved_path == 0) {
        free(output);
      }
      return 0;
    }
    return output;
  }

  {
    char absolute[PATH_MAX];

    if (make_absolute_input(path, absolute, sizeof(absolute)) != 0 ||
        normalize_absolute_path(absolute, output, PATH_MAX) != 0) {
      if (resolved_path == 0) {
        free(output);
      }
      return 0;
    }
  }
  return output;
#else
  return realpath_resolve_unix(path, output, resolved_path == 0);
#endif
}

ssize_t readlink(const char* path, char* buf, size_t bufsiz) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0 || buf == 0) {
    return (ssize_t)__set_errno(EINVAL);
  }
#if defined(CRT_TARGET_OS_MACOS)
  if (strcmp(path, "/proc/self/exe") == 0) {
    /* Linux returns the executable's absolute path as the link target. Mapping the name to the
     * executable (rootfs_path_for_host) and reading that "link" gave EINVAL, so the path itself is
     * the answer here (canonical, no terminating NUL). */
    char raw[PATH_MAX];
    char canonical[PATH_MAX];
    const char* exe = macos_resolve_proc_self_exe(raw);
    size_t length;

    if (exe == 0 || realpath(exe, canonical) == 0) {
      return (ssize_t)__set_errno(ENOENT);
    }
    length = strlen(canonical);
    if (length > bufsiz) {
      length = bufsiz;
    }
    memcpy(buf, canonical, length);
    return (ssize_t)length;
  }
#endif
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
  return (ssize_t)normalize_syscall_result(__crt_sys_readlink(path, buf, (unsigned long)bufsiz));
}

ssize_t readlinkat(int dirfd, const char* path, char* buf, size_t bufsiz) {
  char resolved[PATH_MAX];

  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return readlink(resolved, buf, bufsiz);
}

int symlink(const char* target, const char* linkpath) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_linkpath[PATH_MAX];
#endif

  if (target == 0 || linkpath == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  linkpath = rootfs_path_for_host(linkpath, translated_linkpath);
#endif
  return (int)normalize_syscall_result(__crt_sys_symlink(target, linkpath));
}

int dup(int oldfd) {
  int result = (int)normalize_syscall_result(__crt_sys_dup(oldfd));

#if defined(CRT_TARGET_OS_MACOS)
  if (result >= 0 && __crt_seqpacket_dup(oldfd, result) != 0) {
    (void)__crt_sys_close(result); /* a framed socket beyond the table would look like a plain stream */
    return (int)__set_errno(EMFILE);
  }
#endif
  return result;
}

int dup2(int oldfd, int newfd) {
  if (newfd < 0) {
    return (int)__set_errno(EBADF);
  }
#if defined(CRT_TARGET_OS_LINUX)
  /* Bionic dup.cpp: dup2(fd, fd) keeps a valid fd open and returns it, an invalid one fails with EBADF. The
   * Linux/aarch64 __crt_sys_dup2 is dup3(), which rejects oldfd == newfd with EINVAL. */
  if (oldfd == newfd) {
    return fcntl(oldfd, F_GETFD) == -1 ? -1 : oldfd;
  }
#endif
  {
    int result = (int)normalize_syscall_result(__crt_sys_dup2(oldfd, newfd));

#if defined(CRT_TARGET_OS_MACOS)
    if (result >= 0 && __crt_seqpacket_dup(oldfd, result) != 0) {
      (void)__crt_sys_close(result);
      return (int)__set_errno(EMFILE);
    }
#endif
    return result;
  }
}

int pipe(int pipefd[2]) {
  if (pipefd == 0) {
    return (int)__set_errno(EINVAL);
  }
  return (int)normalize_syscall_result(__crt_sys_pipe(pipefd));
}

uid_t geteuid(void) {
  long result = __crt_sys_geteuid();

  if (result < 0 && result >= -4095) {
    return (uid_t)__set_errno((int)-result);
  }
  return (uid_t)result;
}

int fchown(int fd, uid_t owner, gid_t group) {
  return (int)normalize_syscall_result(
      __crt_sys_fchown(fd, (unsigned int)owner, (unsigned int)group));
}

int isatty(int fd) {
#if defined(CRT_TARGET_OS_WINDOWS)
  long result = __crt_sys_isatty(fd);

  if (result < 0 && result >= -4095) {
    __set_errno((int)-result);
    return 0;
  }
  return result != 0;
#else
  char termios_probe[128];
  unsigned long request = TCGETS;
  long result;

#if defined(CRT_TARGET_OS_MACOS)
  if (!macos_use_host_dev_tty()) {
    __set_errno(ENOTTY);
    return 0;
  }
  request = CRT_DARWIN_TIOCGETA;
#endif
  result = __crt_sys_ioctl(fd, request, termios_probe);
  if (result < 0 && result >= -4095) {
    __set_errno((int)-result);
    return 0;
  }
  return result >= 0;
#endif
}

int eaccess(const char* path, int mode) {
  return access(path, mode);
}

char* ttyname(int fd) {
  static char name[] = "/dev/tty";

  if (!isatty(fd)) {
    errno = ENOTTY;
    return 0;
  }
  return name;
}

int fcntl(int fd, int cmd, ...) {
  va_list args;
  int arg;
  int copy;
  int saved[64];
  int saved_count = 0;
  int result;

  switch (cmd) {
    case F_DUPFD:
    case F_DUPFD_CLOEXEC:
      va_start(args, cmd);
      arg = va_arg(args, int);
      va_end(args);
      if (arg < 0) {
        return (int)__set_errno(EINVAL);
      }
      do {
        copy = dup(fd);
        if (copy < 0) {
          while (saved_count > 0) {
            close(saved[--saved_count]);
          }
          return -1;
        }
        if (copy >= arg) {
          result = copy;
          if (cmd == F_DUPFD_CLOEXEC && __crt_fd_set_cloexec(result, 1) != 0) {
            int saved_errno = errno;

            close(result);
            while (saved_count > 0) {
              close(saved[--saved_count]);
            }
            errno = saved_errno;
            return -1;
          }
          while (saved_count > 0) {
            close(saved[--saved_count]);
          }
          return result;
        }
        if (saved_count == (int)(sizeof(saved) / sizeof(saved[0]))) {
          close(copy);
          while (saved_count > 0) {
            close(saved[--saved_count]);
          }
          return (int)__set_errno(EMFILE);
        }
        saved[saved_count++] = copy;
      } while (1);

    case F_GETFD:
      errno = 0;
      result = __crt_fd_get_cloexec(fd);
      if (result == 0 && errno != 0) {
        return -1;
      }
      return result ? FD_CLOEXEC : 0;

    case F_SETFD:
      va_start(args, cmd);
      arg = va_arg(args, int);
      va_end(args);
      if ((arg & ~FD_CLOEXEC) != 0) {
        return (int)__set_errno(EINVAL);
      }
      if (__crt_fd_set_cloexec(fd, (arg & FD_CLOEXEC) != 0) != 0) {
        return -1;
      }
      return 0;

    case F_GETFL:
      /* Windows: __crt_fd_get_status_flags() now has its own real
       * implementation in libc/src/arch/windows/common/syscall.c
       * (per-fd O_NONBLOCK tracking, since Windows has no unified
       * fcntl(2) syscall to forward to the way Linux/macOS do below) --
       * see that function's own comment for the full trail, including
       * the real curl hang this fixed once pipe() itself was correctly
       * detected (a separate, prerequisite bug -- see
       * porting/shims/win32/libtool_wrapper_compat.h's own notes). */
      return __crt_fd_get_status_flags(fd);

    case F_SETFL:
      va_start(args, cmd);
      arg = va_arg(args, int);
      va_end(args);
      return __crt_fd_set_status_flags(fd, arg);

    case F_GETLK:
    case F_SETLK:
    case F_SETLKW: {
      struct flock* lock;

      va_start(args, cmd);
      lock = va_arg(args, struct flock*);
      va_end(args);
      if (lock == 0) {
        return (int)__set_errno(EINVAL);
      }
#if defined(CRT_TARGET_OS_MACOS)
      return (int)normalize_syscall_result(macos_fcntl_lock(fd, cmd, lock));
#else
      return (int)normalize_syscall_result(__crt_sys_fcntl(fd, cmd, lock));
#endif
    }

    default:
      return (int)__set_errno(EINVAL);
  }
}

#if !defined(CRT_TARGET_OS_LINUX) && !defined(CRT_TARGET_OS_WINDOWS) && !defined(CRT_TARGET_OS_MACOS)
static int fallback_fstat(int fd, struct stat* st) {
  off_t current;
  off_t end;

  if (st == 0) {
    return (int)__set_errno(EINVAL);
  }
  memset(st, 0, sizeof(*st));
  st->st_mode = S_IFREG | S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH;
  st->st_nlink = 1;
  st->st_blksize = 4096;
  current = lseek(fd, 0, SEEK_CUR);
  end = lseek(fd, 0, SEEK_END);
  if (end < 0) {
    return -1;
  }
  st->st_size = end;
  st->st_blocks = (end + 511) / 512;
  if (current >= 0) {
    (void)lseek(fd, current, SEEK_SET);
  }
  return 0;
}

static int fallback_stat(const char* path, struct stat* st) {
  int fd;

  if (path == 0 || st == 0) {
    return (int)__set_errno(EINVAL);
  }
  fd = open(path, O_RDONLY);
  if (fd < 0) {
    return -1;
  }
  if (fallback_fstat(fd, st) != 0) {
    close(fd);
    return -1;
  }
  close(fd);
  return 0;
}
#endif

#if defined(CRT_TARGET_OS_MACOS)
static int darwin_stat_to_stat(const struct crt_darwin_stat64* ds, struct stat* st) {
  memset(st, 0, sizeof(*st));
  st->st_dev = (dev_t)(uint32_t)ds->dev;
  st->st_ino = (ino_t)ds->ino;
  st->st_mode = ds->mode;
  st->st_nlink = ds->nlink;
  st->st_uid = ds->uid;
  st->st_gid = ds->gid;
  st->st_rdev = (dev_t)(uint32_t)ds->rdev;
  st->st_size = (off_t)ds->size;
  st->st_blksize = (blksize_t)ds->blksize;
  st->st_blocks = (blkcnt_t)ds->blocks;
  st->st_atime = (time_t)ds->atime.tv_sec;
  st->st_mtime = (time_t)ds->mtime.tv_sec;
  st->st_ctime = (time_t)ds->ctime.tv_sec;
  st->st_atim.tv_sec = (time_t)ds->atime.tv_sec;
  st->st_atim.tv_nsec = ds->atime.tv_nsec;
  st->st_mtim.tv_sec = (time_t)ds->mtime.tv_sec;
  st->st_mtim.tv_nsec = ds->mtime.tv_nsec;
  st->st_ctim.tv_sec = (time_t)ds->ctime.tv_sec;
  st->st_ctim.tv_nsec = ds->ctime.tv_nsec;
  return 0;
}

static int macos_stat64_result(long result, const struct crt_darwin_stat64* ds, struct stat* st) {
  if (result < 0 && result >= -4095) {
    return (int)__set_errno((int)-result);
  }
  return darwin_stat_to_stat(ds, st);
}

static void darwin_statfs_to_statfs(const struct crt_darwin_statfs64* ds, struct statfs* st) {
  memset(st, 0, sizeof(*st));
  st->f_type = ds->f_type;
  st->f_bsize = ds->f_bsize;
  st->f_blocks = ds->f_blocks;
  st->f_bfree = ds->f_bfree;
  st->f_bavail = ds->f_bavail;
  st->f_files = ds->f_files;
  st->f_ffree = ds->f_ffree;
  st->f_fsid = ds->f_fsid;
  st->f_namelen = 255;
  st->f_frsize = ds->f_bsize;
  st->f_flags = ds->f_flags;
}

static int macos_statfs64_result(
    long result,
    const struct crt_darwin_statfs64* ds,
    struct statfs* st) {
  if (result < 0 && result >= -4095) {
    return (int)__set_errno((int)-result);
  }
  darwin_statfs_to_statfs(ds, st);
  return 0;
}

static int bionic_lock_type_to_darwin(short type) {
  switch (type) {
    case F_RDLCK:
      return CRT_DARWIN_F_RDLCK;
    case F_WRLCK:
      return CRT_DARWIN_F_WRLCK;
    case F_UNLCK:
      return CRT_DARWIN_F_UNLCK;
    default:
      return -1;
  }
}

static int darwin_lock_type_to_bionic(short type) {
  switch (type) {
    case CRT_DARWIN_F_RDLCK:
      return F_RDLCK;
    case CRT_DARWIN_F_WRLCK:
      return F_WRLCK;
    case CRT_DARWIN_F_UNLCK:
      return F_UNLCK;
    default:
      return type;
  }
}

static int bionic_fcntl_cmd_to_darwin(int cmd) {
  switch (cmd) {
    case F_GETLK:
      return CRT_DARWIN_F_GETLK;
    case F_SETLK:
      return CRT_DARWIN_F_SETLK;
    case F_SETLKW:
      return CRT_DARWIN_F_SETLKW;
    default:
      return cmd;
  }
}

static long macos_fcntl_lock(int fd, int cmd, struct flock* lock) {
  struct crt_darwin_flock darwin_lock;
  int darwin_type = bionic_lock_type_to_darwin(lock->l_type);
  long result;

  if (darwin_type < 0) {
    return -EINVAL;
  }
  memset(&darwin_lock, 0, sizeof(darwin_lock));
  darwin_lock.l_start = lock->l_start;
  darwin_lock.l_len = lock->l_len;
  darwin_lock.l_pid = lock->l_pid;
  darwin_lock.l_type = (int16_t)darwin_type;
  darwin_lock.l_whence = lock->l_whence;
  result = __crt_sys_macos_fcntl(fd, bionic_fcntl_cmd_to_darwin(cmd), &darwin_lock);
  if (result >= 0 && cmd == F_GETLK) {
    lock->l_start = darwin_lock.l_start;
    lock->l_len = darwin_lock.l_len;
    lock->l_pid = darwin_lock.l_pid;
    lock->l_type = (short)darwin_lock_type_to_bionic(darwin_lock.l_type);
    lock->l_whence = darwin_lock.l_whence;
  }
  return result;
}

static unsigned long macos_ioctl_request(unsigned long request) {
  switch (request) {
    case FIONREAD:
      return CRT_DARWIN_FIONREAD;
    case TIOCGPGRP:
      return CRT_DARWIN_TIOCGPGRP;
    case TIOCSPGRP:
      return CRT_DARWIN_TIOCSPGRP;
    case TIOCGWINSZ:
      return CRT_DARWIN_TIOCGWINSZ;
    case TIOCSWINSZ:
      return CRT_DARWIN_TIOCSWINSZ;
    default:
      return request;
  }
}

static long macos_ioctl(int fd, unsigned long request, void* arg) {
  return __crt_sys_ioctl(fd, macos_ioctl_request(request), arg);
}
#endif

#if defined(CRT_TARGET_OS_LINUX)
static int statx_to_stat(const struct crt_statx* sx, struct stat* st) {
  memset(st, 0, sizeof(*st));
  if ((sx->mask & CRT_STATX_ATTR_MODE) != 0) {
    st->st_mode = sx->mode;
  }
  if ((sx->mask & CRT_STATX_ATTR_NLINK) != 0) {
    st->st_nlink = sx->nlink;
  }
  if ((sx->mask & CRT_STATX_ATTR_UID) != 0) {
    st->st_uid = sx->uid;
  }
  if ((sx->mask & CRT_STATX_ATTR_GID) != 0) {
    st->st_gid = sx->gid;
  }
  if ((sx->mask & CRT_STATX_ATTR_INO) != 0) {
    st->st_ino = sx->ino;
  }
  if ((sx->mask & CRT_STATX_ATTR_SIZE) != 0) {
    st->st_size = (off_t)sx->size;
  }
  if ((sx->mask & CRT_STATX_ATTR_BLOCKS) != 0) {
    st->st_blocks = (blkcnt_t)sx->blocks;
  }
  if ((sx->mask & CRT_STATX_ATTR_ATIME) != 0) {
    st->st_atime = (time_t)sx->atime.tv_sec;
    st->st_atim.tv_sec = (time_t)sx->atime.tv_sec;
    st->st_atim.tv_nsec = sx->atime.tv_nsec;
  }
  if ((sx->mask & CRT_STATX_ATTR_MTIME) != 0) {
    st->st_mtime = (time_t)sx->mtime.tv_sec;
    st->st_mtim.tv_sec = (time_t)sx->mtime.tv_sec;
    st->st_mtim.tv_nsec = sx->mtime.tv_nsec;
  }
  if ((sx->mask & CRT_STATX_ATTR_CTIME) != 0) {
    st->st_ctime = (time_t)sx->ctime.tv_sec;
    st->st_ctim.tv_sec = (time_t)sx->ctime.tv_sec;
    st->st_ctim.tv_nsec = sx->ctime.tv_nsec;
  }
  st->st_dev = ((uint64_t)sx->dev_major << 32) | sx->dev_minor;
  st->st_rdev = ((uint64_t)sx->rdev_major << 32) | sx->rdev_minor;
  st->st_blksize = sx->blksize != 0 ? (blksize_t)sx->blksize : 4096;
  return 0;
}

static int linux_statx(long dirfd, const char* path, int flags, struct stat* st) {
  struct crt_statx sx;
  long result;

  if (st == 0 || path == 0) {
    return (int)__set_errno(EINVAL);
  }
  memset(&sx, 0, sizeof(sx));
  result = __crt_sys_statx(dirfd, path, flags, CRT_STATX_BASIC_STATS, &sx);
  if (result < 0 && result >= -4095) {
    return (int)__set_errno((int)-result);
  }
  return statx_to_stat(&sx, st);
}

static int linux_fstat_procfs_fallback(int fd, struct stat* st) {
  char path[32] = "/proc/self/fd/";
  char digits[16];
  unsigned int value;
  size_t prefix_len = strlen(path);
  size_t digit_count = 0;

  if (fd < 0) {
    return (int)__set_errno(EBADF);
  }
  value = (unsigned int)fd;
  do {
    digits[digit_count++] = (char)('0' + value % 10U);
    value /= 10U;
  } while (value != 0 && digit_count < sizeof(digits));
  if (prefix_len + digit_count + 1 > sizeof(path)) {
    return (int)__set_errno(ENAMETOOLONG);
  }
  while (digit_count > 0) {
    path[prefix_len++] = digits[--digit_count];
  }
  path[prefix_len] = 0;
  return linux_statx(CRT_AT_FDCWD, path, 0, st);
}
#endif

int stat(const char* path, struct stat* st) {
#if !defined(CRT_TARGET_OS_LINUX)
  if (stat_virtual_proc_path(path, st)) {
    return 0;
  }
#endif
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
  path = rootfs_path_for_host(path, translated_path);
#endif
#if defined(CRT_TARGET_OS_LINUX)
  return linux_statx(CRT_AT_FDCWD, path, 0, st);
#elif defined(CRT_TARGET_OS_WINDOWS)
  if (path == 0 || st == 0) {
    return (int)__set_errno(EINVAL);
  }
  return (int)normalize_syscall_result(__crt_sys_stat_path(path, st));
#elif defined(CRT_TARGET_OS_MACOS)
  {
    struct crt_darwin_stat64 ds;
    if (path == 0 || st == 0) {
      return (int)__set_errno(EINVAL);
    }
    memset(&ds, 0, sizeof(ds));
    return macos_stat64_result(__crt_sys_macos_stat64(path, &ds), &ds, st);
  }
#else
  return fallback_stat(path, st);
#endif
}

int lstat(const char* path, struct stat* st) {
#if !defined(CRT_TARGET_OS_LINUX)
  /* None of these virtual paths are ever symlinks, so lstat() reports the
   * exact same thing stat() does for them. */
  if (stat_virtual_proc_path(path, st)) {
    return 0;
  }
#endif
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
  path = rootfs_path_for_host(path, translated_path);
#endif
#if defined(CRT_TARGET_OS_LINUX)
  return linux_statx(CRT_AT_FDCWD, path, CRT_AT_SYMLINK_NOFOLLOW, st);
#elif defined(CRT_TARGET_OS_MACOS)
  {
    struct crt_darwin_stat64 ds;
    if (path == 0 || st == 0) {
      return (int)__set_errno(EINVAL);
    }
    memset(&ds, 0, sizeof(ds));
    return macos_stat64_result(__crt_sys_macos_lstat64(path, &ds), &ds, st);
  }
#elif defined(CRT_TARGET_OS_WINDOWS)
  if (path == 0 || st == 0) {
    return (int)__set_errno(EINVAL);
  }
  return (int)normalize_syscall_result(__crt_sys_lstat_path(path, st));
#else
  return stat(path, st);
#endif
}

int fstat(int fd, struct stat* st) {
#if defined(CRT_TARGET_OS_LINUX)
  int result = linux_statx((long)fd, "", CRT_AT_EMPTY_PATH, st);

  if (result == 0) {
    return 0;
  }
  return linux_fstat_procfs_fallback(fd, st);
#elif defined(CRT_TARGET_OS_WINDOWS)
  if (st == 0) {
    return (int)__set_errno(EINVAL);
  }
  return (int)normalize_syscall_result(__crt_sys_fstat(fd, st));
#elif defined(CRT_TARGET_OS_MACOS)
  {
    struct crt_darwin_stat64 ds;
    if (st == 0) {
      return (int)__set_errno(EINVAL);
    }
    memset(&ds, 0, sizeof(ds));
    return macos_stat64_result(__crt_sys_macos_fstat64(fd, &ds), &ds, st);
  }
#else
  return fallback_fstat(fd, st);
#endif
}

int fstatat(int dirfd, const char* path, struct stat* st, int flags) {
#if defined(CRT_TARGET_OS_LINUX)
  char translated_path[PATH_MAX];
  int statx_flags = 0;
#else
  char resolved[PATH_MAX];
#endif

  if ((flags & ~(AT_SYMLINK_NOFOLLOW | AT_EMPTY_PATH)) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if ((flags & AT_EMPTY_PATH) != 0 && path != 0 && path[0] == 0) {
    return fstat(dirfd, st);
  }
#if defined(CRT_TARGET_OS_LINUX)
  if (path == 0) {
    return (int)__set_errno(EINVAL);
  }
  if ((flags & AT_SYMLINK_NOFOLLOW) != 0) {
    statx_flags |= CRT_AT_SYMLINK_NOFOLLOW;
  }
  if (path_is_absolute(path) || dirfd == AT_FDCWD) {
    path = rootfs_path_for_host(path, translated_path);
    return linux_statx(CRT_AT_FDCWD, path, statx_flags, st);
  }
  return linux_statx((long)dirfd, path, statx_flags, st);
#else
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  if ((flags & AT_SYMLINK_NOFOLLOW) != 0) {
    return lstat(resolved, st);
  }
  return stat(resolved, st);
#endif
}

int mkdirat(int dirfd, const char* path, mode_t mode) {
  char resolved[PATH_MAX];

  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return mkdir(resolved, mode);
}

int fchmodat(int dirfd, const char* path, mode_t mode, int flags) {
  char resolved[PATH_MAX];

  if ((flags & ~AT_SYMLINK_NOFOLLOW) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if ((flags & AT_SYMLINK_NOFOLLOW) != 0) {
    return (int)__set_errno(ENOTSUP);
  }
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return chmod(resolved, mode);
}

int fchownat(int dirfd, const char* path, uid_t owner, gid_t group, int flags) {
  char resolved[PATH_MAX];

  if ((flags & ~AT_SYMLINK_NOFOLLOW) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  if (access(resolved, F_OK) != 0) {
    return -1;
  }
  (void)owner;
  (void)group;
  return 0;
}

int lchown(const char* path, uid_t owner, gid_t group) {
  return fchownat(AT_FDCWD, path, owner, group, AT_SYMLINK_NOFOLLOW);
}

int mknodat(int dirfd, const char* path, mode_t mode, dev_t dev) {
  char resolved[PATH_MAX];

  if (make_at_path(dirfd, path, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  (void)mode;
  (void)dev;
  return (int)__set_errno(ENOTSUP);
}

int mknod(const char* path, mode_t mode, dev_t dev) {
  return mknodat(AT_FDCWD, path, mode, dev);
}

int symlinkat(const char* target, int newdirfd, const char* linkpath) {
  char resolved[PATH_MAX];

  if (make_at_path(newdirfd, linkpath, resolved, sizeof(resolved)) != 0) {
    return -1;
  }
  return symlink(target, resolved);
}

int linkat(int olddirfd, const char* oldpath, int newdirfd, const char* newpath, int flags) {
  char resolved_old[PATH_MAX];
  char resolved_new[PATH_MAX];
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_old[PATH_MAX];
  char translated_new[PATH_MAX];
#endif

  /* AT_SYMLINK_FOLLOW is accepted (real Linux linkat() distinguishes
   * hardlinking a symlink itself vs. its target based on this flag) but
   * not actually threaded through to either host backend below: neither
   * Windows' CreateHardLinkA nor the raw link/linkat syscalls this PAL's
   * Linux/macOS backends use take that distinction as a separate
   * parameter the way openat()'s O_NOFOLLOW does -- narrow, same as this
   * function's pre-existing flag validation, not a new limitation. */
  if ((flags & ~AT_SYMLINK_FOLLOW) != 0) {
    return (int)__set_errno(EINVAL);
  }
  if (make_at_path(olddirfd, oldpath, resolved_old, sizeof(resolved_old)) != 0 ||
      make_at_path(newdirfd, newpath, resolved_new, sizeof(resolved_new)) != 0) {
    return -1;
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  return (int)normalize_syscall_result(__crt_sys_link(
      rootfs_path_for_host(resolved_old, translated_old),
      rootfs_path_for_host(resolved_new, translated_new)));
#else
  return (int)normalize_syscall_result(__crt_sys_link(resolved_old, resolved_new));
#endif
}

int link(const char* oldpath, const char* newpath) {
  return linkat(AT_FDCWD, oldpath, AT_FDCWD, newpath, 0);
}

int statfs(const char* path, struct statfs* buf) {
#if !defined(CRT_TARGET_OS_WINDOWS)
  char translated_path[PATH_MAX];
#endif

  if (path == 0 || buf == 0) {
    return (int)__set_errno(EINVAL);
  }
#if !defined(CRT_TARGET_OS_WINDOWS)
  path = rootfs_path_for_host(path, translated_path);
#endif
#if defined(CRT_TARGET_OS_MACOS)
  {
    struct crt_darwin_statfs64 ds;
    memset(&ds, 0, sizeof(ds));
    return macos_statfs64_result(__crt_sys_macos_statfs64(path, &ds), &ds, buf);
  }
#else
  return (int)normalize_syscall_result(__crt_sys_statfs(path, buf));
#endif
}

int fstatfs(int fd, struct statfs* buf) {
  if (buf == 0) {
    return (int)__set_errno(EINVAL);
  }
#if defined(CRT_TARGET_OS_MACOS)
  {
    struct crt_darwin_statfs64 ds;
    memset(&ds, 0, sizeof(ds));
    return macos_statfs64_result(__crt_sys_macos_fstatfs64(fd, &ds), &ds, buf);
  }
#else
  return (int)normalize_syscall_result(__crt_sys_fstatfs(fd, buf));
#endif
}

int statfs64(const char* path, struct statfs64* buf) {
  return statfs(path, (struct statfs*)buf);
}

int fstatfs64(int fd, struct statfs64* buf) {
  return fstatfs(fd, (struct statfs*)buf);
}

static void statfs_to_statvfs(const struct statfs* sfs, struct statvfs* svfs) {
  memset(svfs, 0, sizeof(*svfs));
  svfs->f_bsize = (unsigned long)sfs->f_bsize;
  svfs->f_frsize = (unsigned long)(sfs->f_frsize != 0 ? sfs->f_frsize : sfs->f_bsize);
  svfs->f_blocks = sfs->f_blocks;
  svfs->f_bfree = sfs->f_bfree;
  svfs->f_bavail = sfs->f_bavail;
  svfs->f_files = sfs->f_files;
  svfs->f_ffree = sfs->f_ffree;
  svfs->f_favail = sfs->f_ffree;
  svfs->f_fsid = (unsigned long)((uint32_t)sfs->f_fsid.__val[0]);
  svfs->f_flag = (unsigned long)sfs->f_flags;
  svfs->f_namemax = (unsigned long)sfs->f_namelen;
}

int statvfs(const char* path, struct statvfs* buf) {
  struct statfs sfs;

  if (buf == 0) {
    return (int)__set_errno(EINVAL);
  }
  if (statfs(path, &sfs) != 0) {
    return -1;
  }
  statfs_to_statvfs(&sfs, buf);
  return 0;
}

int fstatvfs(int fd, struct statvfs* buf) {
  struct statfs sfs;

  if (buf == 0) {
    return (int)__set_errno(EINVAL);
  }
  if (fstatfs(fd, &sfs) != 0) {
    return -1;
  }
  statfs_to_statvfs(&sfs, buf);
  return 0;
}

int ioctl(int fd, int request, ...) {
  void* arg;
  va_list ap;

  va_start(ap, request);
  arg = va_arg(ap, void*);
  va_end(ap);
#if defined(CRT_TARGET_OS_MACOS)
  return (int)normalize_syscall_result(macos_ioctl(fd, (unsigned long)request, arg));
#else
  return (int)normalize_syscall_result(__crt_sys_ioctl(fd, (unsigned long)request, arg));
#endif
}

int mount(const char* source, const char* target, const char* fs_type, unsigned long flags,
          const void* data) {
  (void)source;
  (void)target;
  (void)fs_type;
  (void)flags;
  (void)data;
  return (int)__set_errno(ENOTSUP);
}

int umount(const char* target) {
  (void)target;
  return (int)__set_errno(ENOTSUP);
}

int umount2(const char* target, int flags) {
  (void)target;
  (void)flags;
  return (int)__set_errno(ENOTSUP);
}
