#include "core.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

int parse_line(char *line, struct item *it) {
    char *f[7]; int n = 0;
    line[strcspn(line, "\r\n")] = 0;
    if (!*line || *line == '#') return 0;
    for (char *p = line; n < 7; n++) {
        f[n] = p;
        if (n == 6) break;                      /* description keeps any further text */
        p = strchr(p, ';');
        if (!p) return 0;
        *p++ = 0;
    }
    if (strlen(f[5]) != 40 || strspn(f[5], "0123456789abcdefABCDEF") != 40) return 0;
    it->os = f[0]; it->arch = f[1]; it->order = atoi(f[2]); it->kb = f[3];
    it->url = f[4]; it->sha1 = f[5]; it->desc = f[6];
    return 1;
}

int wanted(const struct item *it, const struct sys *s) {
    if (strcmp(it->os, s->xp ? "XP" : "7")) return 0;
    if (strcmp(it->arch, s->x64 ? "x64" : "x86")) return 0;
    if (!strcmp(it->kb, "KB835935")) return s->sp < 2;  /* XP SP2 */
    if (!strcmp(it->kb, "KB936929")) return s->sp < 3;  /* XP SP3 */
    if (!strcmp(it->kb, "KB976932")) return s->sp < 1;  /* Windows 7 SP1 */
    return 1;
}

const char *file_name(const char *url) {
    const char *p = strrchr(url, '/');
    return p ? p + 1 : url;
}

int is_msu(const char *name) {
    size_t n = strlen(name);
    return n > 4 && ieq(name + n - 4, ".msu");
}

const char *quiet_args(const char *name) {
    /* .NET installers use the older /q switch; Windows update packages use /quiet */
    if (!strncmp(name, "dotnetfx", 8) || !strncmp(name, "ndp", 3)) return "/q /norestart";
    return "/quiet /norestart";
}

int result_kind(unsigned long code) {
    switch (code) {
    case 0: return R_OK;
    case 3010: case 1641: return R_REBOOT;
    case 0x240006UL: return R_SKIP;    /* already installed */
    case 0x80240017UL: return R_NA;    /* not applicable now, but may be once a missing prerequisite is installed */
    default: return R_FAIL;
    }
}

int is_service_pack(const struct item *it) {
    return !strcmp(it->kb, "KB835935") || !strcmp(it->kb, "KB936929") || !strcmp(it->kb, "KB976932");
}

int needs_reboot_now(const struct item *it) {
    /* service packs, servicing stacks and SHA-2 must be active before the next updates install */
    static const char *k[] = {"KB835935", "KB936929", "KB976932", "KB3125574", "KB4490628", "KB4474419", "NDP48", 0};
    for (int i = 0; k[i]; i++) if (!strcmp(it->kb, k[i])) return 1;
    return 0;
}

int in_list(const char *list, const char *name) {
    size_t n = strlen(name);
    for (const char *p = list; *p; ) {
        size_t len = strcspn(p, "\r\n");
        if (len == n && !strncmp(p, name, n)) return 1;
        p += len;
        p += strspn(p, "\r\n");
    }
    return 0;
}

int safe_name(const char *name) {
    return *name && !strpbrk(name, "/\\:") && !strstr(name, "..");
}

const char *set_dir(const struct item *it, char out[16]) {
    snprintf(out, 16, "%s-%s", it->os, it->arch);
    return out;
}

int in_set(const struct item *it, const char *only) {
    char d[16];
    return !only || ieq(only, it->os) || ieq(only, set_dir(it, d));
}
