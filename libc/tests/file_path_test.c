#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <unistd.h>

static int fail(const char* message) {
  fprintf(stderr, "file_path_test: %s\n", message);
  return 1;
}

static void cleanup_file_path_test_dir(void) {
  DIR* dir;
  struct dirent* entry;

  if (chdir("file_path_test.dir") != 0) {
    return;
  }
  (void)chmod("sample.tmp", 0600);
  (void)remove("sample.link");
  (void)remove("sample.tmp");
  (void)remove("append.tmp");
  (void)remove("created.tmp");
  (void)remove("mkstemp_test.XXXXXX");
  (void)remove("realpath_dir/nested.link");
  (void)rmdir("realpath_dir");
  dir = opendir(".");
  if (dir != 0) {
    while ((entry = readdir(dir)) != 0) {
      if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
        (void)chmod(entry->d_name, 0600);
        (void)remove(entry->d_name);
      }
    }
    (void)closedir(dir);
  }
  (void)chdir("..");
  (void)rmdir("file_path_test.dir");
}

static int read_to_buffer(int fd, char* buffer, size_t size) {
  size_t offset = 0;

  if (size == 0) {
    return -1;
  }
  while (offset + 1 < size) {
    ssize_t got = read(fd, buffer + offset, size - offset - 1);

    if (got < 0) {
      return -1;
    }
    if (got == 0) {
      break;
    }
    offset += (size_t)got;
  }
  buffer[offset] = 0;
  return 0;
}

int main(void) {
  char cwd[4096];
  char byte = 'Z';
  char readback = 0;
  char linkbuf[64];
  char mktemplate[] = "mkstemp_test.XXXXXX";
  char resolved[PATH_MAX];
  char* allocated_path;
  int fd;
  int copy;
  int high_copy;
  int found_sample = 0;
  int pipefd[2];
  int created_fd;
  int dir_open_fd;
  long page_size;
  mode_t old_mask;
  DIR* dir;
  struct dirent* entry;
  struct stat st;
  struct statfs sfs;
  struct statvfs svfs;
  struct flock lock;
  struct timeval tv[2];
  struct iovec iov[2];
  char pipe_buf[4];

  if (getcwd(cwd, sizeof(cwd)) == 0 || cwd[0] == 0) {
    return fail("getcwd");
  }
  {
    /* getcwd(NULL, 0): POSIX.1-2008/GNU extension ("allocate a buffer as
     * large as necessary automatically"), matching Android Bionic's own
     * getcwd() -- not the EINVAL error this used to return for any
     * NULL buf regardless of size. Found missing via toybox's `which`
     * applet, whose own xgetcwd() (shell/toybox/src/lib/xwrap.c) calls
     * exactly this form. */
    char* dynamic_cwd = getcwd(0, 0);
    if (dynamic_cwd == 0 || strcmp(dynamic_cwd, cwd) != 0) {
      free(dynamic_cwd);
      return fail("getcwd(NULL, 0)");
    }
    free(dynamic_cwd);
    /* A real caller-owned buffer with size 0 is still the genuine error
     * case (no usable capacity at all), unaffected by the above. */
    if (getcwd(cwd, 0) != 0 || errno != EINVAL) {
      return fail("getcwd(buf, 0) should still fail EINVAL");
    }
  }
  cleanup_file_path_test_dir();
  if (mkdir("file_path_test.dir", 0777) != 0) {
    return fail("mkdir");
  }
  if (stat("file_path_test.dir", &st) != 0 || !S_ISDIR(st.st_mode)) {
    return fail("stat dir");
  }
  /* Bionic/POSIX X_OK means search permission for directories, not a PE
   * executable-file test. mksh uses W_OK|X_OK to select its TMPDIR. */
  if (access("file_path_test.dir", X_OK) != 0 ||
      access("file_path_test.dir", W_OK | X_OK) != 0 ||
      faccessat(AT_FDCWD, "file_path_test.dir", X_OK, 0) != 0) {
    return fail("directory search access");
  }
  {
    int result, error;
    /* Windows' executable .exe fallback must not turn a nonexistent path
     * into a directory search. The directory itself is searchable above. */
    if (mkdir("file_path_test.dir/shadow.exe", 0777) != 0) {
      return fail("mkdir directory with executable suffix");
    }
    errno = 0;
    result = access("file_path_test.dir/shadow", X_OK);
    error = errno;
    if (rmdir("file_path_test.dir/shadow.exe") != 0 || result != -1 ||
        (error != ENOENT && error != EACCES)) {
      return fail("missing directory is not an executable alias");
    }
  }
  if (S_ISREG(st.st_mode) || S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode) ||
      S_ISFIFO(st.st_mode) || S_ISLNK(st.st_mode) || S_ISSOCK(st.st_mode)) {
    return fail("stat type macros");
  }
  if (chdir("file_path_test.dir") != 0) {
    return fail("chdir into");
  }
  fd = open("sample.tmp", O_CREAT | O_RDWR | O_TRUNC, 0666);
  if (fd < 0) {
    return fail("open sample");
  }
  if (write(fd, &byte, 1) != 1) {
    close(fd);
    return fail("write sample");
  }
  if (fsync(fd) != 0 || fdatasync(fd) != 0) {
    close(fd);
    return fail("fsync sample");
  }
  if (access("sample.tmp", F_OK | R_OK | W_OK) != 0) {
    close(fd);
    return fail("access sample");
  }
  errno = 0;
  if (access("sample.tmp", X_OK) != -1 || errno != EACCES) {
    close(fd);
    return fail("ordinary data file is not executable");
  }
  if (fchmod(fd, 0600) != 0) {
    close(fd);
    return fail("fchmod sample");
  }
  if (chmod("sample.tmp", 0400) != 0) {
    close(fd);
    return fail("chmod readonly");
  }
  if (stat("sample.tmp", &st) != 0 ||
      (st.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)) != 0) {
    close(fd);
    return fail("chmod readonly mode");
  }
  if (chmod("sample.tmp", 0600) != 0 ||
      stat("sample.tmp", &st) != 0 ||
      (st.st_mode & S_IWUSR) == 0) {
    close(fd);
    return fail("chmod writable mode");
  }
  if (access("missing.tmp", F_OK) == 0) {
    close(fd);
    return fail("access missing");
  }
  old_mask = umask(0022);
  if (umask(old_mask) != 0022) {
    close(fd);
    return fail("umask");
  }
  high_copy = mkstemp(mktemplate);
  if (high_copy < 0 || strstr(mktemplate, "XXXXXX") != 0) {
    close(fd);
    return fail("mkstemp");
  }
  if (write(high_copy, &byte, 1) != 1) {
    close(high_copy);
    close(fd);
    return fail("write mkstemp");
  }
  close(high_copy);
  if (stat(mktemplate, &st) != 0 || !S_ISREG(st.st_mode)) {
    close(fd);
    return fail("stat mkstemp");
  }
  if (remove(mktemplate) != 0) {
    close(fd);
    return fail("remove mkstemp");
  }
  created_fd = creat("created.tmp", 0600);
  if (created_fd < 0) {
    close(fd);
    return fail("creat");
  }
  if (write(created_fd, "abcd", 4) != 4 ||
      ftruncate(created_fd, 2) != 0 ||
      fstat(created_fd, &st) != 0 ||
      st.st_size != 2) {
    close(created_fd);
    close(fd);
    return fail("ftruncate");
  }
  close(created_fd);
  if (truncate("created.tmp", 1) != 0 ||
      stat("created.tmp", &st) != 0 ||
      st.st_size != 1) {
    close(fd);
    return fail("truncate");
  }
  if (unlink("created.tmp") != 0 ||
      access("created.tmp", F_OK) == 0) {
    close(fd);
    return fail("unlink");
  }
  created_fd = open("append.tmp", O_CREAT | O_WRONLY | O_TRUNC, 0600);
  if (created_fd < 0 ||
      write(created_fd, "alpha\n", 6) != 6 ||
      close(created_fd) != 0) {
    close(fd);
    return fail("append setup");
  }
  created_fd = open("append.tmp", O_WRONLY | O_APPEND, 0);
  if (created_fd < 0 ||
      write(created_fd, "beta\n", 5) != 5 ||
      dup2(created_fd, 10) != 10 ||
      write(10, "gamma\n", 6) != 6 ||
      close(10) != 0 ||
      close(created_fd) != 0) {
    close(fd);
    return fail("append write");
  }
  created_fd = open("append.tmp", O_RDONLY, 0);
  if (created_fd < 0 ||
      read_to_buffer(created_fd, resolved, sizeof(resolved)) != 0 ||
      strcmp(resolved, "alpha\nbeta\ngamma\n") != 0 ||
      close(created_fd) != 0) {
    if (created_fd >= 0) {
      close(created_fd);
    }
    close(fd);
    return fail("append readback");
  }
  if (unlink("append.tmp") != 0) {
    close(fd);
    return fail("append unlink");
  }
  if (stat("sample.tmp", &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != 1) {
    close(fd);
    return fail("stat sample");
  }
  memset(&st, 0, sizeof(st));
  if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != 1 || st.st_nlink < 1) {
    close(fd);
    return fail("fstat sample");
  }
  byte = 'Y';
  readback = 0;
  if (pwrite(fd, &byte, 1, 0) != 1 ||
      pread(fd, &readback, 1, 0) != 1 ||
      readback != 'Y') {
    close(fd);
    return fail("pread pwrite");
  }
  memset(&sfs, 0, sizeof(sfs));
  if (statfs("sample.tmp", &sfs) != 0 ||
      sfs.f_bsize < 4096 ||
      sfs.f_namelen == 0) {
    close(fd);
    return fail("statfs sample");
  }
  memset(&sfs, 0, sizeof(sfs));
  if (fstatfs(fd, &sfs) != 0 ||
      sfs.f_bsize < 4096 ||
      sfs.f_namelen == 0) {
    close(fd);
    return fail("fstatfs sample");
  }
  memset(&svfs, 0, sizeof(svfs));
  if (statvfs("sample.tmp", &svfs) != 0 ||
      svfs.f_bsize < 4096 ||
      svfs.f_frsize == 0 ||
      svfs.f_namemax == 0) {
    close(fd);
    return fail("statvfs sample");
  }
  memset(&svfs, 0, sizeof(svfs));
  if (fstatvfs(fd, &svfs) != 0 ||
      svfs.f_bsize < 4096 ||
      svfs.f_frsize == 0 ||
      svfs.f_namemax == 0) {
    close(fd);
    return fail("fstatvfs sample");
  }
  page_size = sysconf(_SC_PAGESIZE);
  if (page_size < 4096 || (page_size & (page_size - 1)) != 0) {
    close(fd);
    return fail("sysconf pagesize");
  }
  tv[0].tv_sec = 1000;
  tv[0].tv_usec = 125000;
  tv[1].tv_sec = 1000;
  tv[1].tv_usec = 250000;
  if (utimes("sample.tmp", tv) != 0 ||
      stat("sample.tmp", &st) != 0 ||
      st.st_mtime != 1000) {
    close(fd);
    return fail("utimes timestamp");
  }
  tv[0].tv_sec = 1001;
  tv[0].tv_usec = 125000;
  tv[1].tv_sec = 1001;
  tv[1].tv_usec = 250000;
  if (futimes(fd, tv) != 0 ||
      fstat(fd, &st) != 0 ||
      st.st_mtime != 1001) {
    close(fd);
    return fail("futimes timestamp");
  }
  if (geteuid() == (uid_t)-1) {
    close(fd);
    return fail("geteuid");
  }
  if (fchown(fd, geteuid(), (gid_t)-1) != 0) {
    close(fd);
    return fail("fchown");
  }
#if defined(CRT_TARGET_OS_WINDOWS)
  if (fstat(fd, &st) != 0 || st.st_uid != geteuid()) {
    close(fd);
    return fail("windows synthetic uid");
  }
#endif
  if (isatty(fd) != 0) {
    close(fd);
    return fail("isatty regular");
  }
  if (fcntl(fd, F_GETFD) != 0 ||
      fcntl(fd, F_SETFD, FD_CLOEXEC) != 0 ||
      fcntl(fd, F_SETFL, O_NONBLOCK) != 0 ||
      fcntl(fd, F_GETFL) < 0) {
    close(fd);
    return fail("fcntl flags");
  }
  memset(&lock, 0, sizeof(lock));
  lock.l_type = F_WRLCK;
  lock.l_whence = SEEK_SET;
  lock.l_start = 0;
  lock.l_len = 1;
  if (fcntl(fd, F_SETLK, &lock) != 0) {
    close(fd);
    return fail("fcntl setlk");
  }
  lock.l_type = F_UNLCK;
  if (fcntl(fd, F_SETLK, &lock) != 0) {
    close(fd);
    return fail("fcntl unlock");
  }
  lock.l_type = F_RDLCK;
  if (fcntl(fd, F_GETLK, &lock) != 0 ||
      (lock.l_type != F_UNLCK && lock.l_type != F_RDLCK && lock.l_type != F_WRLCK)) {
    close(fd);
    return fail("fcntl getlk");
  }
  memset(&st, 0, sizeof(st));
  if (lstat("sample.tmp", &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != 1) {
    close(fd);
    return fail("lstat sample");
  }
  if (realpath("./sample.tmp", resolved) == 0 || strstr(resolved, "sample.tmp") == 0) {
    close(fd);
    return fail("realpath buffer");
  }
  dir = opendir(".");
  if (dir == 0) {
    close(fd);
    return fail("opendir");
  }
  dir_open_fd = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (dir_open_fd < 0) {
    closedir(dir);
    close(fd);
    return fail("open directory");
  }
  if (fstat(dir_open_fd, &st) != 0) {
    close(dir_open_fd);
    closedir(dir);
    close(fd);
    return fail("fstat directory");
  }
  if (!S_ISDIR(st.st_mode)) {
    closedir(dir);
    close(dir_open_fd);
    close(fd);
    return fail("directory mode");
  }
  close(dir_open_fd);
  if (dirfd(dir) < 0) {
    closedir(dir);
    close(fd);
    return fail("dirfd");
  }
  if (fstat(dirfd(dir), &st) != 0 || !S_ISDIR(st.st_mode)) {
    closedir(dir);
    close(fd);
    return fail("dirfd fstat");
  }
  memset(&st, 0, sizeof(st));
  if (fstatat(dirfd(dir), "sample.tmp", &st, 0) != 0 ||
      !S_ISREG(st.st_mode) ||
      st.st_size != 1 ||
      st.st_blksize == 0 ||
      st.st_dev == 0 ||
      st.st_ino == 0) {
    closedir(dir);
    close(fd);
    return fail("dirfd fstatat metadata");
  }
  memset(&st, 0, sizeof(st));
  if (fstatat(dirfd(dir), ".", &st, 0) != 0 ||
      !S_ISDIR(st.st_mode) ||
      st.st_blksize == 0 ||
      st.st_dev == 0 ||
      st.st_ino == 0) {
    closedir(dir);
    close(fd);
    return fail("dirfd fstatat dot metadata");
  }
  memset(&st, 0, sizeof(st));
  if (fstatat(dirfd(dir), "..", &st, 0) != 0 ||
      !S_ISDIR(st.st_mode) ||
      st.st_blksize == 0 ||
      st.st_dev == 0 ||
      st.st_ino == 0) {
    closedir(dir);
    close(fd);
    return fail("dirfd fstatat dotdot metadata");
  }
  while ((entry = readdir(dir)) != 0) {
    if (strcmp(entry->d_name, "sample.tmp") == 0) {
      found_sample = 1;
#if defined(CRT_TARGET_OS_LINUX)
      /* Our native Linux temporary-filesystem lane supplies getdents64
       * types. Accepting UNKNOWN hid a read from record-tail padding. */
      if (entry->d_type != DT_REG) {
#else
      if (entry->d_type != DT_UNKNOWN && entry->d_type != DT_REG) {
#endif
        closedir(dir);
        close(fd);
        return fail("readdir type");
      }
    }
  }
  rewinddir(dir);
  found_sample = 0;
  while ((entry = readdir(dir)) != 0) {
    if (strcmp(entry->d_name, "sample.tmp") == 0) {
      found_sample = 1;
      break;
    }
  }
  if (closedir(dir) != 0 || !found_sample) {
    close(fd);
    return fail("rewinddir sample");
  }
  allocated_path = realpath("sample.tmp", 0);
  if (allocated_path == 0 || strstr(allocated_path, "sample.tmp") == 0) {
    free(allocated_path);
    close(fd);
    return fail("realpath alloc");
  }
  free(allocated_path);
#if defined(CRT_TARGET_OS_WINDOWS)
  /* A "/c/..." input must resolve to a "/"-rooted result. A drive spelling reads as a relative path to
   * POSIX code: fontconfig prefixed the current directory to it and the Web runtime found no fonts. */
  {
    char cwd[PATH_MAX];
    char posix_input[PATH_MAX];
    size_t i;

    if (getcwd(cwd, sizeof(cwd)) == 0 || cwd[1] != ':' ||
        snprintf(posix_input, sizeof(posix_input), "/%c%s/./sample.tmp", cwd[0] | 0x20, cwd + 2) >=
            (int)sizeof(posix_input)) {
      close(fd);
      return fail("realpath posix setup");
    }
    for (i = 0; posix_input[i] != 0; ++i) {
      if (posix_input[i] == '\\') {
        posix_input[i] = '/';
      }
    }
    memset(resolved, 0, sizeof(resolved));
    if (realpath(posix_input, resolved) == 0 || resolved[0] != '/' || resolved[1] != (cwd[0] | 0x20) ||
        resolved[2] != '/' || strchr(resolved, '\\') != 0 || strchr(resolved, ':') != 0 ||
        strstr(resolved, "/./") != 0 || strstr(resolved, "/sample.tmp") == 0 || stat(resolved, &st) != 0) {
      fprintf(stderr, "file_path_test: realpath(%s) = %s\n", posix_input, resolved);
      close(fd);
      return fail("realpath keeps a /-rooted path /-rooted");
    }
    /* opendir() hands its resolved path to Win32, so it must still open a "/c/..." directory. */
    {
      char* slash = strrchr(resolved, '/');
      struct dirent* item;
      DIR* posix_dir;
      int found = 0;

      *slash = 0;
      posix_dir = opendir(resolved);
      while (posix_dir != 0 && (item = readdir(posix_dir)) != 0) {
        found |= strcmp(item->d_name, "sample.tmp") == 0;
      }
      if (posix_dir == 0 || closedir(posix_dir) != 0 || !found) {
        fprintf(stderr, "file_path_test: opendir(%s) failed\n", resolved);
        close(fd);
        return fail("opendir of a /-rooted path");
      }
    }
    /* A drive-spelled input keeps its spelling. */
    if (snprintf(posix_input, sizeof(posix_input), "%s/sample.tmp", cwd) >= (int)sizeof(posix_input) ||
        realpath(posix_input, resolved) == 0 || resolved[1] != ':') {
      close(fd);
      return fail("realpath keeps a drive path");
    }
  }
  /* Both symlink() and readlink() are real (CreateSymbolicLinkA()- and
   * DeviceIoControl(FSCTL_GET_REPARSE_POINT)-backed respectively) --
   * needed for third-party ports' SONAME-style "ln -s libfoo.so.1.2.3
   * libfoo.so" build steps (symlink()) and for toybox's dirtree.c, which
   * every directory-walking applet (rm, ls, ...) shares and which calls
   * readlinkat() on every symlink entry it visits (readlink()). */
  errno = 0;
  if (symlink("sample.tmp", "sample.link") != 0) {
    close(fd);
    return fail("windows symlink create");
  }
  memset(linkbuf, 0, sizeof(linkbuf));
  if (readlink("sample.link", linkbuf, sizeof(linkbuf) - 1) != 10 ||
      strcmp(linkbuf, "sample.tmp") != 0) {
    close(fd);
    return fail("windows readlink");
  }
  memset(&st, 0, sizeof(st));
  if (lstat("sample.link", &st) != 0 || !S_ISLNK(st.st_mode)) {
    close(fd);
    return fail("windows lstat symlink");
  }
  /* __crt_sys_lstat_path() used to delegate to __crt_sys_stat_path(),
   * which opens via a plain CreateFileA() (no
   * FILE_FLAG_OPEN_REPARSE_POINT) and so transparently follows the
   * link to its target -- the opposite of what lstat() means, and
   * fatal for a *dangling* symlink specifically: the follow-through
   * open fails outright since there's nothing at the far end, so
   * lstat() itself failed even though the symlink unquestionably
   * exists and lstat() is exactly the call meant to work on it
   * regardless of whether the target does. Hit for real: autoconf's
   * own `ln -s conf$$.file conf$$.dir` "does ln -s work" sanity probe
   * (part of every generated `configure` script) deliberately creates
   * one, and both `ls -la`/`rm -f` on it failed with a bare "Input/
   * output error" during libpng's real `./configure` run. */
  if (symlink("no-such-target.tmp", "dangling.link") != 0) {
    close(fd);
    return fail("windows dangling symlink create");
  }
  memset(&st, 0, sizeof(st));
  if (lstat("dangling.link", &st) != 0 || !S_ISLNK(st.st_mode)) {
    close(fd);
    return fail("windows lstat dangling symlink");
  }
  if (remove("dangling.link") != 0) {
    close(fd);
    return fail("windows remove dangling symlink");
  }
  if (remove("sample.link") != 0) {
    close(fd);
    return fail("windows remove symlink");
  }
#else
  if (symlink("sample.tmp", "sample.link") != 0) {
    close(fd);
    return fail("symlink");
  }
  memset(linkbuf, 0, sizeof(linkbuf));
  if (readlink("sample.link", linkbuf, sizeof(linkbuf) - 1) != 10 ||
      strcmp(linkbuf, "sample.tmp") != 0) {
    close(fd);
    return fail("readlink");
  }
  memset(&st, 0, sizeof(st));
  if (lstat("sample.link", &st) != 0 || !S_ISLNK(st.st_mode)) {
    close(fd);
    return fail("lstat symlink");
  }
  memset(resolved, 0, sizeof(resolved));
  if (realpath("sample.link", resolved) == 0 ||
      strstr(resolved, "sample.tmp") == 0 ||
      strstr(resolved, "sample.link") != 0) {
    close(fd);
    return fail("realpath symlink");
  }
  if (mkdir("realpath_dir", 0777) != 0 ||
      symlink("../sample.tmp", "realpath_dir/nested.link") != 0) {
    close(fd);
    return fail("realpath nested setup");
  }
  memset(resolved, 0, sizeof(resolved));
  if (realpath("realpath_dir/nested.link", resolved) == 0 ||
      strstr(resolved, "sample.tmp") == 0 ||
      strstr(resolved, "nested.link") != 0) {
    close(fd);
    return fail("realpath relative symlink");
  }
  if (remove("realpath_dir/nested.link") != 0 ||
      rmdir("realpath_dir") != 0) {
    close(fd);
    return fail("remove realpath nested");
  }
  /* A symlink to a directory with components after it (the tail must survive the in-place resolve):
   * "/tmp/x" on macOS is a relative link at the root, and every path through it failed. */
  {
    char absolute_target[PATH_MAX];
    char cwd[PATH_MAX];
    int tail_fd;

    if (mkdir("realpath_tail", 0777) != 0 || chmod("realpath_tail", 0700) != 0 ||
        (tail_fd = open("realpath_tail/inner.txt", O_CREAT | O_WRONLY | O_TRUNC, 0666)) < 0) {
      close(fd);
      return fail("realpath tail setup");
    }
    close(tail_fd);
    if (symlink("realpath_tail", "realpath_tail.rel") != 0 || getcwd(cwd, sizeof(cwd)) == 0 ||
        snprintf(absolute_target, sizeof(absolute_target), "%s/realpath_tail", cwd) >= (int)sizeof(absolute_target) ||
        symlink(absolute_target, "realpath_tail.abs") != 0) {
      close(fd);
      return fail("realpath tail links");
    }
    memset(resolved, 0, sizeof(resolved));
    if (realpath("realpath_tail.rel/inner.txt", resolved) == 0 ||
        strstr(resolved, "realpath_tail/inner.txt") == 0 || strstr(resolved, ".rel") != 0) {
      close(fd);
      return fail("realpath through a relative directory link keeps its tail");
    }
    memset(resolved, 0, sizeof(resolved));
    if (realpath("realpath_tail.abs/inner.txt", resolved) == 0 ||
        strstr(resolved, "realpath_tail/inner.txt") == 0 || strstr(resolved, ".abs") != 0) {
      close(fd);
      return fail("realpath through an absolute directory link keeps its tail");
    }
    if (remove("realpath_tail.rel") != 0 || remove("realpath_tail.abs") != 0 ||
        unlink("realpath_tail/inner.txt") != 0 || rmdir("realpath_tail") != 0) {
      close(fd);
      return fail("remove realpath tail");
    }
  }
  if (remove("sample.link") != 0) {
    close(fd);
    return fail("remove symlink");
  }
#endif
  if (lseek(fd, 0, SEEK_SET) != 0) {
    close(fd);
    return fail("lseek sample");
  }
  copy = dup(fd);
  if (copy < 0) {
    close(fd);
    return fail("dup");
  }
  if (read(copy, &readback, 1) != 1 || readback != 'Y') {
    close(copy);
    close(fd);
    return fail("read dup");
  }
  close(copy);
  if (dup2(fd, 10) != 10) {
    close(fd);
    return fail("dup2");
  }
  close(10);
  high_copy = fcntl(fd, F_DUPFD_CLOEXEC, 8);
  if (high_copy < 8) {
    close(fd);
    return fail("fcntl dupfd cloexec");
  }
  close(high_copy);
  high_copy = fcntl(fd, F_DUPFD, 8);
  if (high_copy < 8) {
    close(fd);
    return fail("fcntl dupfd");
  }
  close(high_copy);
  if (pipe(pipefd) != 0) {
    close(fd);
    return fail("pipe");
  }
  byte = 'P';
  readback = 0;
  if (write(pipefd[1], &byte, 1) != 1 ||
      read(pipefd[0], &readback, 1) != 1 ||
      readback != 'P') {
    close(pipefd[0]);
    close(pipefd[1]);
    close(fd);
    return fail("pipe read/write");
  }
  iov[0].iov_base = (void*)"AB";
  iov[0].iov_len = 2;
  iov[1].iov_base = (void*)"CD";
  iov[1].iov_len = 2;
  if (writev(pipefd[1], iov, 2) != 4) {
    close(pipefd[0]);
    close(pipefd[1]);
    close(fd);
    return fail("writev pipe");
  }
  memset(pipe_buf, 0, sizeof(pipe_buf));
  iov[0].iov_base = pipe_buf;
  iov[0].iov_len = 1;
  iov[1].iov_base = pipe_buf + 1;
  iov[1].iov_len = 3;
  if (readv(pipefd[0], iov, 2) != 4 ||
      memcmp(pipe_buf, "ABCD", 4) != 0) {
    close(pipefd[0]);
    close(pipefd[1]);
    close(fd);
    return fail("readv pipe");
  }
  close(pipefd[0]);
  close(pipefd[1]);
  close(fd);
  if (remove("sample.tmp") != 0) {
    return fail("remove sample");
  }
  if (chdir(cwd) != 0) {
    return fail("chdir back");
  }
  if (rmdir("file_path_test.dir") != 0) {
    return fail("rmdir");
  }

  printf("file_path_test: ok\n");
  return 0;
}
