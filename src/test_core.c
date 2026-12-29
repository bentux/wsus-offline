#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "core.h"

static struct item mk(char *buf) { struct item it; assert(parse_line(buf, &it)); return it; }

int main(void) {
    char l1[] = "XP;x86;10;KB936929;https://h/x/windowsxp-kb936929-sp3-x86-fra_414b.exe;414b61bbc86e09579d8447baa23eb1b867f9ca93;Service Pack 3\r\n";
    struct item sp3 = mk(l1);
    assert(!strcmp(sp3.os, "XP") && !strcmp(sp3.arch, "x86") && sp3.order == 10);
    assert(!strcmp(sp3.kb, "KB936929") && !strcmp(sp3.desc, "Service Pack 3"));
    assert(!strcmp(sp3.sha1, "414b61bbc86e09579d8447baa23eb1b867f9ca93"));
    char c[] = "# os;arch;ordre", e[] = "", bad[] = "XP;x86;10";
    struct item t;
    assert(!parse_line(c, &t) && !parse_line(e, &t) && !parse_line(bad, &t));
    char badsha[] = "XP;x86;10;KB1;https://h/a.exe;zz;d";
    assert(!parse_line(badsha, &t));

    struct sys xp0 = {"XP", 0, 0}, xp2 = {"XP", 0, 2}, xp3 = {"XP", 0, 3}, en2 = {"XP-EN", 0, 2}, w7x64 = {"7", 1, 0}, w7sp1 = {"7", 0, 1};
    char l2[] = "XP;x86;5;KB835935;https://h/xpsp2_da.exe;da94a031147ebd6f8d02eadb7972801843a533bb;SP2";
    struct item sp2 = mk(l2);
    assert(wanted(&sp2, &xp0) && !wanted(&sp2, &xp2));
    assert(wanted(&sp3, &xp2) && !wanted(&sp3, &xp3));
    char l6[] = "XP-EN;x86;10;KB936929;https://h/windowsxp-kb936929-sp3-x86-enu_c8.exe;c81472f7eeea2eca421e116cd4c03e2300ebfde4;SP3";
    struct item sp3en = mk(l6);
    assert(wanted(&sp3en, &en2) && !wanted(&sp3en, &xp2) && !wanted(&sp3, &en2));   /* never mix languages */
    char l3[] = "7;x64;10;KB976932;https://h/windows6.1-kb976932-x64_74.exe;74865ef2562006e51d7f9333b4a8d45b7a749dab;SP1";
    struct item w7sp = mk(l3);
    assert(wanted(&w7sp, &w7x64) && !wanted(&w7sp, &w7sp1) && !wanted(&w7sp, &xp0));
    char l4[] = "7;x86;30;KB3125574;https://h/windows6.1-kb3125574-v4-x86_ba.msu;ba1ff5537312561795cc04db0b02fbb0a74b2cbd;CR";
    struct item cr = mk(l4);
    assert(wanted(&cr, &w7sp1) && !wanted(&cr, &w7x64));
    assert(!wanted(&sp3, &w7sp1));

    assert(!strcmp(file_name("https://a/b/c.msu"), "c.msu"));
    assert(is_msu("a.msu") && is_msu("A.MSU") && !is_msu("a.exe"));
    assert(!strcmp(quiet_args("windowsxp-kb1-x86-fra_a.exe"), "/quiet /norestart"));
    assert(!strcmp(quiet_args("dotnetfx35_x86_a.exe"), "/q /norestart"));
    assert(!strcmp(quiet_args("ndp48-kb4532941-x86_a.exe"), "/q /norestart"));
    assert(!strcmp(quiet_args("xpsp2_da.exe"), "/quiet /norestart"));

    assert(result_kind(0) == R_OK);
    assert(result_kind(3010) == R_REBOOT && result_kind(1641) == R_REBOOT);
    assert(result_kind(0x240006) == R_SKIP);      /* WU_S_ALREADY_INSTALLED (wusa) */
    assert(result_kind(0x80240017UL) == R_NA);    /* WU_E_NOT_APPLICABLE (wusa): must be offered again next time */
    assert(result_kind(2359302) == R_SKIP);       /* same as 0x240006 in decimal */
    assert(result_kind(1) == R_FAIL && result_kind(0x80070005UL) == R_FAIL);

    assert(needs_reboot_now(&sp2) && needs_reboot_now(&sp3) && needs_reboot_now(&w7sp) && needs_reboot_now(&cr));
    char l5[] = "XP;x86;1000;KB942831;https://h/windowsxp-kb942831-x86-fra_56.exe;56dd76e18578e511485560f6f5e400fcc0ea4c11;x";
    struct item hf = mk(l5);
    assert(!needs_reboot_now(&hf));
    assert(is_service_pack(&sp2) && is_service_pack(&sp3) && is_service_pack(&w7sp));
    assert(!is_service_pack(&cr) && !is_service_pack(&hf));

    assert(in_list("a.exe\r\nb.msu\n", "b.msu") && in_list("a.exe\n", "a.exe"));
    assert(!in_list("aa.exe\n", "a.exe") && !in_list("a.exe.bak\n", "a.exe") && !in_list("", "a.exe"));

    assert(safe_name("windowsxp-kb1-x86-fra_a.exe"));
    assert(!safe_name("..\\evil.exe") && !safe_name("a/b.exe") && !safe_name("a\\b.exe") && !safe_name("") && !safe_name("c:x.exe"));
    /* one folder per system and architecture, so a USB key only carries what it needs */
    char d[16];
    assert(!strcmp(set_dir(&sp3, d), "XP-x86") && !strcmp(set_dir(&w7sp, d), "7-x64"));
    assert(in_set(&sp3, NULL) && in_set(&sp3, "xp") && in_set(&sp3, "XP-x86"));
    assert(!in_set(&sp3, "7") && in_set(&w7sp, "7") && in_set(&w7sp, "7-x64") && !in_set(&w7sp, "7-x86"));
    assert(!strcmp(set_dir(&sp3en, d), "XP-EN-x86") && in_set(&sp3en, "xp-en") && !in_set(&sp3en, "XP") && !in_set(&sp3, "XP-EN"));
    puts("OK");
    return 0;
}
