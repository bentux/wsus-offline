/* Portable logic of wsusoff: no Win32 calls, so it is unit-tested on any OS. */
#ifndef CORE_H
#define CORE_H
#include <stddef.h>

struct item { char *os, *arch, *kb, *url, *sha1, *desc; int order; };
struct sys  { const char *os; /* "XP" (French), "XP-EN" or "7", as in the manifest */
              int x64;     /* 64-bit Windows */
              int sp; };   /* installed service pack */

enum { R_OK, R_REBOOT, R_SKIP, R_NA, R_FAIL };

int parse_line(char *line, struct item *it);          /* 1 = item, 0 = comment/blank/invalid; edits line in place */
int wanted(const struct item *it, const struct sys *s); /* 1 if this item must be installed on this system */
const char *file_name(const char *url);                 /* part after the last '/' */
int is_msu(const char *name);
const char *quiet_args(const char *name);               /* switches for a silent install without reboot */
int result_kind(unsigned long code);                    /* classify an installer exit code */
int is_service_pack(const struct item *it);             /* later updates depend on it: stop if it fails */
int needs_reboot_now(const struct item *it);            /* reboot must happen before the next item */
int in_list(const char *list, const char *name);        /* name is a whole line of list */
int safe_name(const char *name);                        /* no path separators or "..": safe to join to a folder */
const char *set_dir(const struct item *it, char out[16]); /* "XP-x86", "XP-EN-x86", "7-x64"...: folder for this item */
int in_set(const struct item *it, const char *only);     /* only = NULL, "XP", "XP-EN", "7" or a set_dir name */
#endif
