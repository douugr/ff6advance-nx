/* Host test for fs_switch.c with a rename that refuses existing targets, as
 * Horizon's does:  cc switch/fs_switch.c switch/test_fs.c -o t && ./t EMPTY_DIR */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int __wrap_rename(const char *, const char *);
int __wrap_link(const char *, const char *);
void Ff6SwitchRecoverSaves(const char *);
static int fail_at, calls;
int __real_rename(const char *a, const char *b) {
  struct stat st;
  if (++calls == fail_at) { errno = EIO; return -1; }
  if (stat(b, &st) == 0) { errno = EEXIST; return -1; }
  return (rename)(a, b);
}
static void put(const char *p, const char *t) { FILE *f = fopen(p, "wb"); fputs(t, f); fclose(f); }
static int is(const char *p, const char *t) {
  char b[16] = {0}; FILE *f = fopen(p, "rb");
  if (!f) return t == NULL;
  fread(b, 1, 15, f); fclose(f); return t && !strcmp(b, t);
}
int main(int c, char **v) {
  assert(c == 2 && chdir(v[1]) == 0);
  put("t", "1"); assert(!__wrap_rename("t", "s") && is("s", "1") && is("t", NULL));
  put("t", "2"); assert(!__wrap_rename("t", "s") && is("s", "2") && is("t", NULL) && is("s.old~", NULL));
  put("s.old~", "x"); put("t", "3"); assert(!__wrap_rename("t", "s") && is("s", "3") && is("s.old~", NULL));
  calls = 0; fail_at = 2; put("t", "4");               /* publishing fails: old save stays */
  assert(__wrap_rename("t", "s") == -1 && errno == EIO && is("s", "3") && is("t", "4"));
  fail_at = 0;
  assert(__wrap_rename("missing", "s") == -1 && is("s", "3"));
  assert(__wrap_link("t", "s") == -1 && errno == EEXIST && is("s", "3"));
  assert(!__wrap_link("t", "n") && is("n", "4"));
  (rename)("s", "s.old~"); Ff6SwitchRecoverSaves("."); assert(is("s", "3") && is("s.old~", NULL));
  put("s.old~", "9"); Ff6SwitchRecoverSaves("."); assert(is("s", "3") && is("s.old~", NULL));
  puts("fs_switch: ok"); return 0;
}
