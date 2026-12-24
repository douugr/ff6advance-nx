/* POSIX rename() replaces an existing target; Horizon's refuses, and the SD
 * card has no hard links. The engine's save writer relies on both (write a
 * temporary, then rename or link it into place), so every save after the
 * first would fail. switch.cmake routes rename and link here with --wrap.
 *
 * The old file is moved aside before the new one takes its name, so a power
 * loss at any point leaves at least one complete copy;
 * Ff6SwitchRecoverSaves() puts a stranded one back at the next start. */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define ASIDE ".old~"

int __real_rename(const char *from, const char *to);
int __wrap_rename(const char *from, const char *to);
int __wrap_link(const char *from, const char *to);
void Ff6SwitchRecoverSaves(const char *dir);

int __wrap_rename(const char *from, const char *to) {
  struct stat src, dst;
  char aside[1100];
  if (stat(from, &src) != 0) return -1;
  if (stat(to, &dst) != 0 || !S_ISREG(dst.st_mode) || !S_ISREG(src.st_mode) ||
      !strcmp(from, to))
    return __real_rename(from, to);
  if (snprintf(aside, sizeof(aside), "%s" ASIDE, to) >= (int)sizeof(aside)) {
    errno = ENAMETOOLONG;
    return -1;
  }
  remove(aside);
  if (__real_rename(to, aside) != 0) return -1;
  if (__real_rename(from, to) != 0) {
    int err = errno;
    __real_rename(aside, to);
    errno = err;
    return -1;
  }
  remove(aside);
  return 0;
}

/* Only used to publish a new file without ever replacing one; the caller then
 * removes `from`, which has already moved. */
int __wrap_link(const char *from, const char *to) {
  struct stat st;
  if (stat(to, &st) == 0) {
    errno = EEXIST;
    return -1;
  }
  return __real_rename(from, to);
}

void Ff6SwitchRecoverSaves(const char *dir) {
  DIR *d = opendir(dir);
  if (!d) return;
  char pending[32][300];
  int n = 0;
  struct dirent *e;
  const size_t suffix = strlen(ASIDE);
  while (n < 32 && (e = readdir(d)) != NULL) {
    size_t len = strlen(e->d_name);
    if (len > suffix && len < sizeof(pending[0]) &&
        !strcmp(e->d_name + len - suffix, ASIDE))
      strcpy(pending[n++], e->d_name);
  }
  closedir(d);
  for (int i = 0; i < n; ++i) {
    char aside[1400], target[1400];
    struct stat st;
    snprintf(aside, sizeof(aside), "%s/%s", dir, pending[i]);
    strcpy(target, aside);
    target[strlen(target) - suffix] = '\0';
    if (stat(target, &st) == 0) {
      remove(aside);
    } else if (__real_rename(aside, target) == 0) {
      fprintf(stderr, "[switch] recovered %s\n", target);
    }
  }
}
