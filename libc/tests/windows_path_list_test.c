/* PATH as a Windows parent hands it over ("C:\a;C:\b"), alone or mixed with ':' entries: execvp()
 * and posix_spawnp() find a program in it. */
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define PROBE "crt_path_probe"

static int copy_file(const char* from, const char* to) {
  FILE* in = fopen(from, "rb");
  FILE* out = fopen(to, "wb");
  char buffer[4096];
  size_t length;

  if (in == 0 || out == 0) {
    return -1;
  }
  while ((length = fread(buffer, 1, sizeof buffer, in)) > 0) {
    if (fwrite(buffer, 1, length, out) != length) {
      return -1;
    }
  }
  fclose(in);
  return fclose(out);
}

static int exited_seven(pid_t pid) {
  int status = 0;

  return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7;
}

int main(int argc, char** argv) {
  static const char* const forms[] = {
      "C:\\crt-no-such-dir;%s\\path list;C:\\crt-no-such-dir2", /* Windows */
      "C:/crt-no-such-dir;%s/path list;C:/crt-no-such-dir2",  /* with forward slashes */
      "/crt-no-such-dir:%s\\path list:/crt-no-such-dir2",     /* ':' entries around a drive */
      "crt-no-such-dir:path list:crt-no-such-dir2",          /* POSIX, relative */
  };
  char* args[] = {PROBE, "probe", 0};
  char directory[1024];
  char self[1100];
  char list[2200];
  int failed = 0;
  size_t i;

  if (argc == 2 && strcmp(argv[1], "probe") == 0) {
    return 7;
  }
  if (getcwd(directory, sizeof directory) == 0 || realpath(argv[0], self) == 0) {
    perror("setup");
    return 1;
  }
  mkdir("path list", 0777);
  if (copy_file(self, "path list/" PROBE ".exe") != 0) {
    perror("copy");
    return 1;
  }
  if (directory[0] == 0 || directory[1] != ':') {
    printf("windows_path_list_test: not a drive path: %s\n", directory);
    return 1;
  }
  for (i = 0; i < sizeof forms / sizeof forms[0]; ++i) {
    pid_t pid;

    snprintf(list, sizeof list, forms[i], directory);
    setenv("PATH", list, 1);
    pid = fork();
    if (pid == 0) {
      execvp(PROBE, args);
      _exit(1);
    }
    if (pid < 0 || !exited_seven(pid)) {
      printf("execvp: PATH=%s\n", list);
      failed = 1;
    }
    if (posix_spawnp(&pid, PROBE, 0, 0, args, environ) != 0 || !exited_seven(pid)) {
      printf("posix_spawnp: PATH=%s\n", list);
      failed = 1;
    }
  }
  unlink("path list/" PROBE ".exe");
  rmdir("path list");
  if (failed) {
    return 1;
  }
  puts("windows_path_list_test: ok");
  return 0;
}
