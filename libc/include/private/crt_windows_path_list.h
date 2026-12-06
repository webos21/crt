#ifndef CRT_PRIVATE_WINDOWS_PATH_LIST_H
#define CRT_PRIVATE_WINDOWS_PATH_LIST_H

#include <stddef.h>

/* The length of the first entry of a PATH list on Windows. A Windows parent writes "C:\a;C:\b", the
 * CRT's own programs write "/a:/b", and one list may hold both: ';' and ':' end an entry, except the
 * ':' of a drive letter at its start ("C:", "C:\...", "C:/..."). A POSIX list naming a one-letter
 * relative directory before an absolute one ("a:/bin") therefore reads as a drive. */
static inline size_t crt_windows_path_entry_length(const char* entry) {
  size_t length = 0;

  if (((entry[0] >= 'a' && entry[0] <= 'z') || (entry[0] >= 'A' && entry[0] <= 'Z')) && entry[1] == ':' &&
      (entry[2] == 0 || entry[2] == ';' || entry[2] == '/' || entry[2] == '\\')) {
    length = 2;
  }
  while (entry[length] != 0 && entry[length] != ':' && entry[length] != ';') {
    ++length;
  }
  return length;
}

#endif
