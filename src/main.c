/* wsusoff: download Windows XP (French, English) and Windows 7 updates from the Microsoft Update
   Catalog, then install them offline. One exe, runs on XP RTM through Windows 7. */
#define WINVER 0x0501
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <wininet.h>
#include <wincrypt.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"
#include "app.h"
#include "manifest.h"   /* generated from manifest.csv: static const char MANIFEST[] */

static wchar_t base[MAX_PATH], filesdir[MAX_PATH], logdir[MAX_PATH], logpath[MAX_PATH], donepath[MAX_PATH];
struct item items[MAXITEMS];
int nitems, french;
char chosen[MAXITEMS];
volatile LONG stop;
static wchar_t inipath[MAX_PATH];
static int partial_ok;   /* the running installation goes on without some updates: the user agreed */
static char manifest_buf[sizeof MANIFEST];

/* ---------- output ---------- */
static void writeu(const char *s) {
    wchar_t w[2048]; DWORD n;
    int len = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 2048);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (len > 0 && !WriteConsoleW(h, w, len - 1, &n, NULL)) WriteFile(h, s, (DWORD)strlen(s), &n, NULL);
}
static void logline(const char *s) {
    HANDLE f = CreateFileW(logpath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME t; char ts[32]; DWORD n;
    GetLocalTime(&t);
    snprintf(ts, sizeof ts, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    WriteFile(f, ts, (DWORD)strlen(ts), &n, NULL);
    WriteFile(f, s, (DWORD)strlen(s), &n, NULL);
    CloseHandle(f);
}
/* prints to the window or the console, and to the log when log is set */
void say(int log, const char *fmt, ...) {
    char s[2048]; va_list a;
    va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    if (gui) gui_say(s); else writeu(s);
    if (log) logline(s);
}
/* first character of the answer line; the rest of the line is dropped. Stops at EOF. */
static int read_choice(void) {
    int c = getchar(), d = c;
    while (d != '\n' && d != EOF) d = getchar();
    return c;
}
static int ask(const char *question) {
    say(1, "%s\n", question);
    if (gui) return gui_ask(question);
    say(0, L("(O/N) ", "(Y/N) "));
    int c = read_choice();
    return c && strchr(L("oO", "yY"), c);
}
static void pause_exit(int code) {
    say(0, L("\nAppuyez sur Entrée pour fermer.\n", "\nPress Enter to close.\n"));
    getchar();
    exit(code);
}

/* ---------- paths ---------- */
static void join(wchar_t *out, const wchar_t *dir, const char *name) {
    wchar_t w[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, w, MAX_PATH);
    _snwprintf(out, MAX_PATH, L"%ls\\%ls", dir, w);
    out[MAX_PATH - 1] = 0;
}
void item_path(wchar_t *out, const struct item *it) {
    char d[16]; wchar_t dir[MAX_PATH];
    join(dir, filesdir, set_dir(it, d));
    join(out, dir, file_name(it->url));
}
static void setup_paths(void) {
    wchar_t comp[MAX_COMPUTERNAME_LENGTH + 1]; DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
    GetModuleFileNameW(NULL, base, MAX_PATH);
    *wcsrchr(base, L'\\') = 0;
    _snwprintf(filesdir, MAX_PATH, L"%ls\\mises-a-jour", base);
    _snwprintf(logdir, MAX_PATH, L"%ls\\journal", base);
    if (!GetComputerNameW(comp, &n)) wcscpy(comp, L"poste");
    _snwprintf(logpath, MAX_PATH, L"%ls\\%ls.log", logdir, comp);
    /* not ".ok": version 1.0.0 also listed updates there that were not installed */
    _snwprintf(donepath, MAX_PATH, L"%ls\\%ls.fait", logdir, comp);
    CreateDirectoryW(filesdir, NULL);
    _snwprintf(inipath, MAX_PATH, L"%ls\\wsusoff.ini", logdir);
    CreateDirectoryW(logdir, NULL);
}
/* the display language: the one chosen in the window, else French on a French Windows and English on any other */
static void load_language(void) {
    french = GetPrivateProfileIntW(L"wsusoff", L"french", PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH, inipath);
}
void set_language(int fr) {
    french = fr;
    WritePrivateProfileStringW(L"wsusoff", L"french", fr ? L"1" : L"0", inipath);
}

/* ---------- manifest ---------- */
static int by_order(const void *a, const void *b) {
    const struct item *x = a, *y = b;
    int c = strcmp(x->os, y->os);
    return c ? c : x->order - y->order;
}
static void load_manifest(void) {
    memcpy(manifest_buf, MANIFEST, sizeof MANIFEST);
    for (char *line = strtok(manifest_buf, "\n"); line; line = strtok(NULL, "\n")) {
        if (nitems == MAXITEMS) break;
        if (parse_line(line, &items[nitems]) && safe_name(file_name(items[nitems].url))) nitems++;
    }
    qsort(items, nitems, sizeof *items, by_order);
}

/* ---------- SHA-1 (CryptoAPI, present since Windows 2000) ---------- */
struct sha { HCRYPTPROV p; HCRYPTHASH h; };
static int sha_open(struct sha *s) {
    s->p = 0; s->h = 0;
    return CryptAcquireContextW(&s->p, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) &&
           CryptCreateHash(s->p, CALG_SHA1, 0, 0, &s->h);
}
static void sha_close(struct sha *s, char hex[41]) {
    BYTE d[20]; DWORD n = 20;
    hex[0] = 0;
    if (s->h && CryptGetHashParam(s->h, HP_HASHVAL, d, &n, 0))
        for (int i = 0; i < 20; i++) sprintf(hex + 2 * i, "%02x", d[i]);
    if (s->h) CryptDestroyHash(s->h);
    if (s->p) CryptReleaseContext(s->p, 0);
}
/* Opens the file and checks its SHA-1. On success the handle is returned still open and
   denies writing and deleting, so the file cannot be swapped between the check and its use. */
static HANDLE open_verified(const wchar_t *path, const char *sha1) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return f;
    struct sha s; char hex[41]; static BYTE buf[1 << 16]; DWORD n;
    if (!sha_open(&s)) { sha_close(&s, hex); CloseHandle(f); return INVALID_HANDLE_VALUE; }
    while (ReadFile(f, buf, sizeof buf, &n, NULL) && n) CryptHashData(s.h, buf, n, 0);
    sha_close(&s, hex);
    if (_stricmp(hex, sha1)) { CloseHandle(f); return INVALID_HANDLE_VALUE; }
    return f;
}
static int file_ok(const wchar_t *path, const char *sha1) {
    HANDLE f = open_verified(path, sha1);
    if (f == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(f);
    return 1;
}

/* ---------- download ---------- */
static int fetch(HINTERNET net, int item, const char *url, const wchar_t *dest, const char *sha1) {
    wchar_t part[MAX_PATH];
    _snwprintf(part, MAX_PATH, L"%ls.part", dest);
    part[MAX_PATH - 1] = 0;
    HINTERNET h = InternetOpenUrlA(net, url, NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI, 0);
    if (!h) return 0;
    DWORD status = 0, sl = sizeof status;
    HttpQueryInfoA(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &sl, NULL);
    DWORD total = 0; ULONGLONG got = 0;
    sl = sizeof total;
    HttpQueryInfoA(h, HTTP_QUERY_CONTENT_LENGTH | HTTP_QUERY_FLAG_NUMBER, &total, &sl, NULL);
    HANDLE f = status == 200 ? CreateFileW(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
    if (f == INVALID_HANDLE_VALUE) { InternetCloseHandle(h); return 0; }
    struct sha s; char hex[41]; static BYTE buf[1 << 16]; DWORD n, w; int ok = sha_open(&s);
    while (ok && (ok = InternetReadFile(h, buf, sizeof buf, &n)) && n) {
        ok = !stop && WriteFile(f, buf, n, &w, NULL) && w == n && CryptHashData(s.h, buf, n, 0);
        got += n;
        if (total) gui_item(item, ST_BUSY, got < total ? (int)(got * 100 / total) : 100);
    }
    CloseHandle(f);
    InternetCloseHandle(h);
    sha_close(&s, hex);
    if (ok && !_stricmp(hex, sha1) && MoveFileExW(part, dest, MOVEFILE_REPLACE_EXISTING)) return 1;
    DeleteFileW(part);
    return 0;
}
/* downloads the items marked in chosen[] */
void download(void) {
    HINTERNET net = InternetOpenW(L"wsusoff", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    int ok = 0, fail = 0, total = 0;
    if (!net) { say(1, L("Impossible d'initialiser l'accès Internet.\n", "Cannot initialize Internet access.\n")); return; }
    for (int i = 0; i < nitems; i++) total += chosen[i];
    for (int i = 0; i < nitems && !stop; i++) {
        struct item *it = &items[i];
        if (!chosen[i]) continue;
        const char *name = file_name(it->url);
        wchar_t dest[MAX_PATH], *slash;
        gui_progress(ok + fail, total);
        gui_item(i, ST_BUSY, 0);
        item_path(dest, it);
        if (file_ok(dest, it->sha1)) { ok++; gui_item(i, ST_OK, 0); continue; }
        slash = wcsrchr(dest, L'\\');
        *slash = 0; CreateDirectoryW(dest, NULL); *slash = L'\\';
        say(0, L("[%s %s] %s : téléchargement de %s\n", "[%s %s] %s: downloading %s\n"), it->os, it->arch, it->kb, name);
        /* Windows XP cannot do modern HTTPS: retry the same Microsoft server over HTTP.
           Integrity comes from the SHA-1 check, not from the transport. */
        char http[1024];
        snprintf(http, sizeof http, "http://%s", strstr(it->url, "://") ? strstr(it->url, "://") + 3 : it->url);
        if (fetch(net, i, it->url, dest, it->sha1) || (!stop && fetch(net, i, http, dest, it->sha1))) { ok++; gui_item(i, ST_OK, 0); }
        else if (stop) gui_item(i, ST_NONE, 0);
        else { fail++; gui_item(i, ST_FAIL, 0); say(1, L("  ÉCHEC : %s (réseau ou empreinte incorrecte)\n", "  FAILED: %s (network error or wrong hash)\n"), name); }
    }
    InternetCloseHandle(net);
    if (stop) say(1, L("\nTéléchargement arrêté : %d fichier(s) prêt(s) sur %d.\n", "\nDownload stopped: %d file(s) ready out of %d.\n"), ok, total);
    else {
        gui_progress(total, total);
        say(1, L("\nTéléchargement terminé : %d fichier(s) prêt(s), %d échec(s).\n", "\nDownload finished: %d file(s) ready, %d failure(s).\n"), ok, fail);
    }
}

/* ---------- install ---------- */
static char *read_done(void) {
    HANDLE f = CreateFileW(donepath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size = f == INVALID_HANDLE_VALUE ? 0 : GetFileSize(f, NULL), n = 0;
    if (size == INVALID_FILE_SIZE) size = 0;   /* unreadable: treat as empty, items are re-run and report "already installed" */
    char *s = calloc(1, size + 1);
    if (!s) { say(1, L("Mémoire insuffisante.\n", "Out of memory.\n")); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); return NULL; }
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, s, size, &n, NULL); CloseHandle(f); }
    s[n] = 0;
    return s;
}
static void mark_done(const char *name) {
    HANDLE f = CreateFileW(donepath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    DWORD n;
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, name, (DWORD)strlen(name), &n, NULL);
    WriteFile(f, "\r\n", 2, &n, NULL);
    CloseHandle(f);
}
static int is_wow64(void) {
    BOOL w = FALSE;
    BOOL (WINAPI *f)(HANDLE, PBOOL) = (void *)GetProcAddress(GetModuleHandleW(L"kernel32"), "IsWow64Process");
    return f && f(GetCurrentProcess(), &w) && w;
}
static int is_admin(void) {
    BOOL (WINAPI *f)(void) = (void *)GetProcAddress(LoadLibraryW(L"shell32"), "IsUserAnAdmin");
    return !f || f();
}
static unsigned long run(const wchar_t *app, wchar_t *cmd) {
    STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; DWORD code;
    if (!CreateProcessW(app, cmd, NULL, NULL, FALSE, 0, NULL, base, &si, &pi)) return GetLastError() | 0xE0000000UL;
    WaitForSingleObject(pi.hProcess, INFINITE);
    if (!GetExitCodeProcess(pi.hProcess, &code)) code = 1;
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return code;
}
static unsigned long install_one(const struct item *it, const wchar_t *path) {
    wchar_t app[MAX_PATH], cmd[2 * MAX_PATH + 64], args[64];
    const char *name = file_name(it->url);
    MultiByteToWideChar(CP_UTF8, 0, quiet_args(name), -1, args, 64);
    if (is_msu(name)) {
        wchar_t win[MAX_PATH];
        GetWindowsDirectoryW(win, MAX_PATH);
        /* a 32-bit process sees SysWOW64 as System32; Sysnative reaches the real 64-bit wusa */
        _snwprintf(app, MAX_PATH, L"%ls\\%ls\\wusa.exe", win, is_wow64() ? L"Sysnative" : L"System32");
        _snwprintf(cmd, sizeof cmd / sizeof *cmd, L"\"%ls\" \"%ls\" %ls", app, path, args);
    } else {
        wcscpy(app, path);
        _snwprintf(cmd, sizeof cmd / sizeof *cmd, L"\"%ls\" %ls", path, args);
    }
    app[MAX_PATH - 1] = 0; cmd[sizeof cmd / sizeof *cmd - 1] = 0;
    return run(app, cmd);
}
static void ask_reboot(void) {
    wchar_t self[MAX_PATH], val[MAX_PATH + 32]; HKEY k; HANDLE tok;
    GetModuleFileNameW(NULL, self, MAX_PATH);
    _snwprintf(val, MAX_PATH + 32, L"\"%ls\" %ls%ls", self, gui ? L"gui-install" : L"install", partial_ok ? L" partial" : L"");
    val[MAX_PATH + 31] = 0;
    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL)) {
        RegSetValueExW(k, L"wsusoff", 0, REG_SZ, (BYTE *)val, (DWORD)(wcslen(val) + 1) * sizeof(wchar_t));
        RegCloseKey(k);
    }
    if (!ask(L("Un redémarrage est nécessaire. L'installation reprendra seule après l'ouverture de session\n"
               "(gardez la clé USB branchée sur le même lecteur).\nRedémarrer maintenant ?",
               "A restart is required. The installation will resume by itself after you log on\n"
               "(keep the USB drive plugged in, with the same drive letter).\nRestart now?"))) return;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        TOKEN_PRIVILEGES tp = {1};
        LookupPrivilegeValueW(NULL, L"SeShutdownPrivilege", &tp.Privileges[0].Luid);
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(tok);
    }
    if (ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OPERATINGSYSTEM | SHTDN_REASON_MINOR_UPGRADE | SHTDN_REASON_FLAG_PLANNED)) exit(0);
    say(1, L("Redémarrage impossible : redémarrez manuellement.\n", "Cannot restart: please restart manually.\n"));
}
/* agreed = the user already accepted, before a restart, to go on without the missing updates */
void install(int agreed) {
    OSVERSIONINFOEXW v = {sizeof v};
    struct sys s;
    GetVersionExW((OSVERSIONINFOW *)&v);
    if (v.dwMajorVersion == 5 && v.dwMinorVersion == 1) {
        int lang = PRIMARYLANGID(GetSystemDefaultUILanguage());
        s.os = lang == LANG_FRENCH ? "XP" : lang == LANG_ENGLISH ? "XP-EN" : NULL;
    }
    else if (v.dwMajorVersion == 6 && v.dwMinorVersion == 1) s.os = "7";
    else { say(1, L("Système non pris en charge (version %lu.%lu) : seuls Windows XP et Windows 7 le sont.\n", "Unsupported system (version %lu.%lu): only Windows XP and Windows 7 are supported.\n"), v.dwMajorVersion, v.dwMinorVersion); return; }
    s.x64 = is_wow64();
    s.sp = v.wServicePackMajor;
    say(1, L("Système détecté : Windows %s %s bits, Service Pack %d\n", "Detected system: Windows %s %s-bit, Service Pack %d\n"), v.dwMajorVersion == 5 ? "XP" : "7", s.x64 ? "64" : "32", s.sp);
    if (!s.os) {
        say(1, L("Ce Windows XP n'est pas en français : les mises à jour XP fournies sont françaises et ne s'installeraient pas.\n", "This Windows XP is neither French nor English: the XP updates provided would not install.\n"));
        return;
    }
    if (!is_admin()) { if (!gui_elevate()) say(1, L("Droits administrateur requis : clic droit sur l'outil, puis « Exécuter en tant qu'administrateur ».\n", "Administrator rights required: right-click the tool, then \"Run as administrator\".\n")); return; }

    /* check every file first: an altered file or a missing Service Pack must not leave a half-updated system */
    int todo = 0, bad = 0, absent = 0;
    static char skip[MAXITEMS];
    char *done = read_done();
    if (!done) return;
    say(0, L("Vérification des fichiers...\n", "Checking the files...\n"));
    for (int i = 0; i < nitems && !stop; i++) {
        struct item *it = &items[i];
        skip[i] = !wanted(it, &s) || in_list(done, file_name(it->url));
        if (skip[i]) continue;
        wchar_t p[MAX_PATH];
        item_path(p, it);
        if (file_ok(p, it->sha1)) { todo++; continue; }
        if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES && !is_service_pack(it)) { absent++; skip[i] = 1; }
        else bad++;
        say(1, L("Fichier absent ou modifié : %s\n", "Missing or altered file: %s\n"), file_name(it->url));
    }
    if (stop) { say(1, L("Installation arrêtée.\n", "Installation stopped.\n")); free(done); return; }
    if (!todo && !bad && (!absent || agreed)) {
        say(1, absent ? L("Toutes les mises à jour téléchargées sont installées, %d n'ont pas été téléchargées.\n", "All the downloaded updates are installed, %d were not downloaded.\n")
                      : L("Ce poste est déjà à jour.\n", "This computer is already up to date.\n"), absent);
        free(done); return;
    }
    if (bad || !todo) { say(1, L("\n%d fichier(s) manquant(s) ou invalide(s) : relancez le téléchargement.\n", "\n%d missing or invalid file(s): run the download again.\n"), bad + absent); free(done); return; }
    partial_ok = absent > 0;
    if (absent && !agreed) {
        char q[512];
        snprintf(q, sizeof q, L("%d mise(s) à jour pour ce poste n'ont pas été téléchargées. Celles qui en dépendent peuvent échouer.\nInstaller quand même les %d présentes ?",
                                "%d update(s) for this computer were not downloaded. Updates that depend on them may fail.\nInstall the %d available ones anyway?"), absent, todo);
        if (!ask(q)) { free(done); return; }
    }

    int reboot = 0, n = 0, fails = 0, na = 0;
    for (int i = 0; i < nitems; i++) {
        struct item *it = &items[i];
        const char *name = file_name(it->url);
        if (skip[i]) continue;
        if (stop) { say(1, L("Installation arrêtée.\n", "Installation stopped.\n")); break; }
        gui_progress(n, todo);
        wchar_t p[MAX_PATH];
        item_path(p, it);
        say(1, "[%d/%d] %s - %s ... ", ++n, todo, it->kb, it->desc);
        HANDLE lock = open_verified(p, it->sha1);   /* re-check right before running, and keep it locked */
        if (lock == INVALID_HANDLE_VALUE) { say(1, L("fichier modifié depuis la vérification, arrêt.\n", "file changed since it was checked, stopping.\n")); break; }
        unsigned long code = install_one(it, p);
        CloseHandle(lock);
        int kind = result_kind(code);
        switch (kind) {
        case R_OK: say(1, L("installée\n", "installed\n")); mark_done(name); break;
        case R_SKIP: say(1, L("déjà présente\n", "already installed\n")); mark_done(name); break;
        case R_NA: na++; say(1, L("non applicable pour l'instant\n", "not applicable for now\n")); break;
        case R_REBOOT: say(1, L("installée, redémarrage requis\n", "installed, restart required\n")); mark_done(name); reboot = 1; break;
        default: fails++; say(1, L("échec ou non applicable (code 0x%08lX)\n", "failed or not applicable (code 0x%08lX)\n"), code); break;
        }
        if (kind == R_FAIL && is_service_pack(it)) { say(1, L("Le Service Pack est indispensable aux mises à jour suivantes, arrêt.\n", "The next updates need this Service Pack, stopping.\n")); break; }
        if (reboot && needs_reboot_now(it)) { free(done); ask_reboot(); return; }
    }
    free(done);
    if (n == todo) gui_progress(todo, todo);
    say(1, L("\nInstallation terminée : %d échec(s), %d non applicable(s) (détail dans le dossier journal).\n", "\nInstallation finished: %d failure(s), %d not applicable (details in the journal folder).\n"), fails, na);
    if (reboot) ask_reboot();
}

int wmain(int argc, wchar_t **argv) {
    char only[16] = "";
    int any = 0, partial = argc > 2 && !_wcsicmp(argv[2], L"partial");
    setup_paths();
    load_language();
    load_manifest();
    /* "gui-install" is how the window restarts itself, as administrator or after a reboot */
    if (argc == 1 || !_wcsicmp(argv[1], L"gui-install")) { FreeConsole(); return gui_run(argc > 1, partial); }
    if (!_wcsicmp(argv[1], L"install") || !_wcsicmp(argv[1], L"installer")) install(partial);
    else if (!_wcsicmp(argv[1], L"download") || !_wcsicmp(argv[1], L"telecharger")) {
        if (argc > 2) WideCharToMultiByte(CP_ACP, 0, argv[2], -1, only, sizeof only - 1, NULL, NULL);
        for (int i = 0; i < nitems; i++) any |= chosen[i] = in_set(&items[i], argc > 2 ? only : NULL);
        if (any) download();
        else say(0, L("Système inconnu : %s. Utilisez XP, XP-EN, 7, 7-x86 ou 7-x64.\n", "Unknown system: %s. Use XP, XP-EN, 7, 7-x86 or 7-x64.\n"), only);
    }
    else say(0, L("Usage : wsusoff [telecharger [XP|XP-EN|7|7-x86|7-x64] | installer]\nSans argument : interface graphique.\n",
                  "Usage: wsusoff [download [XP|XP-EN|7|7-x86|7-x64] | install]\nWithout arguments: graphical interface.\n"));
    pause_exit(0);
    return 0;
}
