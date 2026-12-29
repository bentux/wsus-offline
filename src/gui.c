/* The window: same choices as the command line, plus the display language and the list of updates to download.
   Plain Win32 controls only, so it runs on Windows XP RTM. The work runs in one worker thread (main.c). */
#define WINVER 0x0501
#define _WIN32_WINNT 0x0501
#define _WIN32_IE 0x0600
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"

#define NAVY   RGB(0x1E, 0x3A, 0x5F)
#define PAPER  RGB(0xF8, 0xFA, 0xFC)
#define INK    RGB(0x0F, 0x17, 0x2A)
#define PALE   RGB(0xE4, 0xE7, 0xEB)

enum { ID_LANGLBL = 100, ID_LANG, ID_DL, ID_INST, ID_SYSLBL, ID_SYS, ID_ALL, ID_NONE, ID_COUNT, ID_LIST,
       ID_HELP, ID_LOG, ID_STATUS, ID_BAR, ID_GO, ID_STOP };
enum { WM_SAY = WM_APP, WM_ASK, WM_ITEM, WM_PROGRESS, WM_ELEVATE, WM_DONE };

HWND gui;
static HFONT font, bigfont;
static HBRUSH navy, paper;
static int dpi = 96, barpos, busy, closing, filling, installing;   /* installing = the Install view is shown */
static char ticked[MAXITEMS], status[MAXITEMS], percent[MAXITEMS];
/* same choices, in the same order, as the menu of version 1.1.0; NULL = everything */
static const char *const SETS[] = {"XP-x86", "XP-EN-x86", "7-x86", "7-x64", NULL};
#define NSETS (int)(sizeof SETS / sizeof *SETS)

static int S(int px) { return MulDiv(px, dpi, 96); }
static HWND ctl(int id) { return GetDlgItem(gui, id); }
static const wchar_t *wide(const char *s) {
    static wchar_t w[4096];
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 4096)) w[0] = 0;
    return w;
}
static void text(int id, const char *s) { SetWindowTextW(ctl(id), wide(s)); }

/* ---------- called from the worker thread ---------- */
/* SendMessage runs the handler in the window's thread; that thread never waits for the worker */
void gui_say(const char *s) { SendMessageW(gui, WM_SAY, 0, (LPARAM)s); }
int gui_ask(const char *q) { return (int)SendMessageW(gui, WM_ASK, 0, (LPARAM)q); }
void gui_item(int i, int st, int pc) {
    if (gui && (status[i] != st || percent[i] != pc)) SendMessageW(gui, WM_ITEM, i, MAKELPARAM(st, pc));
}
void gui_progress(int pos, int max) { if (gui) SendMessageW(gui, WM_PROGRESS, pos, max); }
int gui_elevate(void) { return gui && SendMessageW(gui, WM_ELEVATE, 0, 0); }

static DWORD WINAPI worker(void *unused) {
    (void)unused;
    if (installing) install(); else download();
    PostMessageW(gui, WM_DONE, 0, 0);
    return 0;
}

/* ---------- list ---------- */
static void show_count(void) {
    int n = 0, all = ListView_GetItemCount(ctl(ID_LIST)), set = (int)SendMessageW(ctl(ID_SYS), CB_GETCURSEL, 0, 0);
    char s[128];
    for (int i = 0; i < nitems; i++) n += ticked[i] && in_set(&items[i], SETS[set]);
    wsprintfA(s, L("%d mise(s) à jour cochée(s) sur %d", "%d of %d updates selected"), n, all);
    text(ID_COUNT, s);
}
static void fit_columns(void) {
    HWND list = ctl(ID_LIST);
    RECT r;
    GetClientRect(list, &r);
    int rest = r.right - S(100) - S(150) - S(140);
    ListView_SetColumnWidth(list, 0, S(100));
    ListView_SetColumnWidth(list, 1, rest > S(160) ? rest : S(160));
    ListView_SetColumnWidth(list, 2, S(150));
    ListView_SetColumnWidth(list, 3, S(140));
}
static void fill_list(void) {
    HWND list = ctl(ID_LIST);
    int set = (int)SendMessageW(ctl(ID_SYS), CB_GETCURSEL, 0, 0), row = 0;
    filling = 1;
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    for (int i = 0; i < nitems; i++) {
        wchar_t p[MAX_PATH];
        if (!in_set(&items[i], SETS[set])) continue;
        if (status[i] == ST_NONE || status[i] == ST_PRESENT) {
            item_path(p, &items[i]);
            status[i] = GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES ? ST_NONE : ST_PRESENT;
        }
        LVITEMW v = {LVIF_TEXT | LVIF_PARAM, row++};
        v.pszText = LPSTR_TEXTCALLBACKW;
        v.lParam = i;
        v.iItem = (int)SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&v);
        ListView_SetCheckState(list, v.iItem, ticked[i]);
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, NULL, TRUE);
    filling = 0;
    fit_columns();
    show_count();
}
static void tick_all(int on) {
    HWND list = ctl(ID_LIST);
    filling = 1;
    ListView_SetCheckState(list, -1, on);
    filling = 0;
    int set = (int)SendMessageW(ctl(ID_SYS), CB_GETCURSEL, 0, 0);
    for (int i = 0; i < nitems; i++) if (in_set(&items[i], SETS[set])) ticked[i] = on;
    show_count();
}
static void cell(LVITEMW *v) {
    int i = (int)v->lParam;
    const struct item *it = &items[i];
    char s[64];
    const char *t = "";
    switch (v->iSubItem) {
    case 0: t = it->kb; break;
    case 1: t = it->desc; break;
    case 2:
        t = !strcmp(it->os, "XP") ? L("Windows XP français", "Windows XP French")
          : !strcmp(it->os, "XP-EN") ? L("Windows XP anglais", "Windows XP English")
          : !strcmp(it->arch, "x64") ? L("Windows 7 64 bits", "Windows 7 64-bit") : L("Windows 7 32 bits", "Windows 7 32-bit");
        break;
    case 3:
        switch (status[i]) {
        case ST_PRESENT: t = L("Présente, à vérifier", "Present, not checked"); break;
        case ST_BUSY: wsprintfA(s, L("En cours, %d %%", "In progress, %d%%"), percent[i]); t = s; break;
        case ST_OK: t = L("Prête", "Ready"); break;
        case ST_FAIL: t = L("Échec", "Failed"); break;
        }
    }
    lstrcpynW(v->pszText, wide(t), v->cchTextMax);
}
static LRESULT notify(NMHDR *h) {
    if (h->idFrom != ID_LIST) return 0;
    NMLISTVIEW *c = (NMLISTVIEW *)h;
    int tick = (c->uChanged & LVIF_STATE) && ((c->uNewState ^ c->uOldState) & LVIS_STATEIMAGEMASK);
    if (h->code == LVN_GETDISPINFOW) { LVITEMW *v = &((NMLVDISPINFOW *)h)->item; if (v->mask & LVIF_TEXT) cell(v); }
    else if (h->code == LVN_ITEMCHANGING) return busy && tick;   /* the choice is frozen while downloading */
    else if (h->code == LVN_ITEMCHANGED && tick && !filling) {
        ticked[c->lParam] = ListView_GetCheckState(h->hwndFrom, c->iItem) != 0;
        show_count();
    }
    return 0;
}

/* ---------- state of the window ---------- */
static void set_texts(void) {
    static const char *const fr[] = {"Windows XP français", "Windows XP anglais", "Windows 7 32 bits", "Windows 7 64 bits", "Tout"};
    static const char *const en[] = {"Windows XP French", "Windows XP English", "Windows 7 32-bit", "Windows 7 64-bit", "All"};
    HWND sys = ctl(ID_SYS);
    int set = (int)SendMessageW(sys, CB_GETCURSEL, 0, 0);
    SendMessageW(sys, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < NSETS; i++) SendMessageW(sys, CB_ADDSTRING, 0, (LPARAM)wide(L(fr, en)[i]));
    SendMessageW(sys, CB_SETCURSEL, set < 0 ? 0 : set, 0);
    text(ID_LANGLBL, L("Lan&gue :", "&Language:"));
    text(ID_DL, L("&Télécharger", "&Download"));
    text(ID_INST, L("&Installer sur ce poste", "&Install on this computer"));
    text(ID_SYSLBL, L("&Système :", "&System:"));
    text(ID_ALL, L("Tout &cocher", "Select &all"));
    text(ID_NONE, L("Tout &décocher", "Select &none"));
    text(ID_STOP, L("&Arrêter", "Sto&p"));
    text(ID_HELP, L("À lancer sur le poste à mettre à jour, depuis la clé USB. Sauvegardez d'abord ce poste.\n"
                    "Aucune connexion Internet n'est utilisée. L'installation reprend seule après chaque redémarrage.",
                    "Run this on the computer to update, from the USB drive. Back up the computer first.\n"
                    "No Internet connection is used. The installation resumes by itself after each restart."));
    const char *col[] = {L("Numéro", "Number"), "Description", L("Système", "System"), L("État", "Status")};
    for (int i = 0; i < 4; i++) {
        LVCOLUMNW c = {LVCF_TEXT};
        c.pszText = (wchar_t *)wide(col[i]);
        SendMessageW(ctl(ID_LIST), LVM_SETCOLUMNW, i, (LPARAM)&c);
    }
}
static void refresh(void) {
    static const int dl[] = {ID_SYSLBL, ID_SYS, ID_ALL, ID_NONE, ID_COUNT, ID_LIST}, in[] = {ID_HELP, ID_LOG};
    for (int i = 0; i < 6; i++) ShowWindow(ctl(dl[i]), installing ? SW_HIDE : SW_SHOW);
    for (int i = 0; i < 2; i++) ShowWindow(ctl(in[i]), installing ? SW_SHOW : SW_HIDE);
    CheckRadioButton(gui, ID_DL, ID_INST, installing ? ID_INST : ID_DL);
    text(ID_GO, installing ? L("La&ncer l'installation", "Sta&rt installation") : L("Lancer le télécharge&ment", "Sta&rt download"));
    static const int locked[] = {ID_DL, ID_INST, ID_SYS, ID_ALL, ID_NONE, ID_GO};
    for (int i = 0; i < 6; i++) EnableWindow(ctl(locked[i]), !busy);
    EnableWindow(ctl(ID_STOP), busy);
}
static void ready_text(void) {
    text(ID_STATUS, installing ? L("Prêt à installer.", "Ready to install.") : L("Prêt à télécharger.", "Ready to download."));
    SendMessageW(ctl(ID_BAR), PBM_SETPOS, 0, 0);
}
static void start(void) {
    int any = 0, set = (int)SendMessageW(ctl(ID_SYS), CB_GETCURSEL, 0, 0);
    if (busy) return;
    if (!installing) {
        for (int i = 0; i < nitems; i++) any |= chosen[i] = ticked[i] && in_set(&items[i], SETS[set]);
        if (!any) { text(ID_STATUS, L("Cochez au moins une mise à jour à télécharger.", "Select at least one update to download.")); SetFocus(ctl(ID_LIST)); return; }
    }
    SetWindowTextW(ctl(ID_LOG), L"");
    SendMessageW(ctl(ID_BAR), PBM_SETPOS, 0, 0);
    stop = 0;
    busy = 1;
    HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (t) CloseHandle(t); else { busy = 0; text(ID_STATUS, L("Mémoire insuffisante.", "Out of memory.")); }
    refresh();
    if (busy) SetFocus(ctl(ID_STOP));
}
static void ask_stop(void) {
    stop = 1;
    EnableWindow(ctl(ID_STOP), FALSE);
    text(ID_STATUS, installing ? L("Arrêt après la mise à jour en cours...", "Stopping after the current update...") : L("Arrêt en cours...", "Stopping..."));
}

/* ---------- messages from the worker ---------- */
static void on_say(const char *s) {
    char out[4096], line[2048] = "";
    size_t o = 0, l = 0;
    for (const char *p = s; *p && o < sizeof out - 3; p++) {
        if (*p == '\n') out[o++] = '\r';
        out[o++] = *p;
        if (*p == '\n') { if (p[1]) l = 0; }       /* the status line shows the last line that is not empty */
        else if (l < sizeof line - 1) { line[l++] = *p; line[l] = 0; }
    }
    out[o] = 0;
    HWND log = ctl(ID_LOG);
    int end = GetWindowTextLengthW(log);
    SendMessageW(log, EM_SETSEL, end, end);
    SendMessageW(log, EM_REPLACESEL, FALSE, (LPARAM)wide(out));
    if (*line) text(ID_STATUS, line);
}
static void on_item(int i, int st, int pc) {
    HWND list = ctl(ID_LIST);
    LVFINDINFOW f = {LVFI_PARAM};
    f.lParam = i;
    int row = (int)SendMessageW(list, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&f);
    if (st != status[i]) ListView_EnsureVisible(list, row, FALSE);
    status[i] = (char)st; percent[i] = (char)pc;
    ListView_RedrawItems(list, row, row);
    if (st == ST_BUSY) SendMessageW(ctl(ID_BAR), PBM_SETPOS, barpos + pc, 0);
}
static int elevate(void) {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    if ((INT_PTR)ShellExecuteW(gui, L"runas", self, L"gui-install", NULL, SW_SHOWNORMAL) <= 32) return 0;
    closing = 1;                                       /* the new window takes over */
    return 1;
}

/* ---------- layout ---------- */
static void place(int id, int x, int y, int w, int h) { MoveWindow(ctl(id), x, y, w, h, TRUE); }
static void layout(int w, int h) {
    int m = S(16), iw = w - 2 * m, bottom = h - S(124);
    place(ID_LANG, w - m - S(120), S(20), S(120), S(200));
    place(ID_LANGLBL, w - m - S(120) - S(88), S(23), S(80), S(20));
    place(ID_DL, m, S(80), S(180), S(34));
    place(ID_INST, m + S(188), S(80), S(200), S(34));
    place(ID_SYSLBL, m, S(133), S(66), S(20));
    place(ID_SYS, m + S(70), S(130), S(180), S(240));
    place(ID_ALL, m + S(262), S(128), S(106), S(28));
    place(ID_NONE, m + S(376), S(128), S(106), S(28));
    place(ID_COUNT, m + S(494), S(133), iw - S(494), S(20));
    place(ID_LIST, m, S(168), iw, bottom - S(168));
    place(ID_HELP, m, S(128), iw, S(40));
    place(ID_LOG, m, S(176), iw, bottom - S(176));
    place(ID_STATUS, m, h - S(112), iw, S(20));
    place(ID_BAR, m, h - S(86), iw, S(14));
    place(ID_GO, w - m - S(200), h - S(54), S(200), S(36));
    place(ID_STOP, w - m - S(200) - S(118), h - S(54), S(110), S(36));
    fit_columns();
}
static void add(const wchar_t *cls, DWORD style, DWORD ex, int id) {
    HWND c = CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, gui, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, FALSE);
}
static void create_controls(void) {
    /* creation order = tab order; a label comes right before its control, for screen readers */
    add(L"STATIC", SS_RIGHT, 0, ID_LANGLBL);
    add(L"COMBOBOX", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 0, ID_LANG);
    add(L"BUTTON", BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_GROUP | WS_TABSTOP, 0, ID_DL);
    add(L"BUTTON", BS_AUTORADIOBUTTON | BS_PUSHLIKE, 0, ID_INST);
    add(L"STATIC", WS_GROUP, 0, ID_SYSLBL);
    add(L"COMBOBOX", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 0, ID_SYS);
    add(L"BUTTON", WS_TABSTOP, 0, ID_ALL);
    add(L"BUTTON", WS_TABSTOP, 0, ID_NONE);
    add(L"STATIC", SS_ENDELLIPSIS, 0, ID_COUNT);
    add(WC_LISTVIEWW, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP, WS_EX_CLIENTEDGE, ID_LIST);
    add(L"STATIC", 0, 0, ID_HELP);
    add(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE, ID_LOG);
    add(L"STATIC", SS_ENDELLIPSIS | SS_NOPREFIX, 0, ID_STATUS);
    add(PROGRESS_CLASSW, 0, 0, ID_BAR);
    add(L"BUTTON", WS_TABSTOP, 0, ID_STOP);
    add(L"BUTTON", BS_DEFPUSHBUTTON | WS_TABSTOP, 0, ID_GO);
    SendMessageW(ctl(ID_LOG), EM_SETLIMITTEXT, 0, 0);
    SendMessageW(ctl(ID_LANG), CB_ADDSTRING, 0, (LPARAM)wide("Français"));
    SendMessageW(ctl(ID_LANG), CB_ADDSTRING, 0, (LPARAM)L"English");
    SendMessageW(ctl(ID_LANG), CB_SETCURSEL, !french, 0);
    ListView_SetExtendedListViewStyle(ctl(ID_LIST), LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    for (int i = 0; i < 4; i++) {
        LVCOLUMNW c = {LVCF_WIDTH | LVCF_SUBITEM};
        c.cx = 100; c.iSubItem = i;
        SendMessageW(ctl(ID_LIST), LVM_INSERTCOLUMNW, i, (LPARAM)&c);
    }
    memset(ticked, 1, sizeof ticked);   /* everything is selected, as on the command line */
}
static void paint(void) {
    PAINTSTRUCT p;
    HDC dc = BeginPaint(gui, &p);
    RECT r, t;
    GetClientRect(gui, &r);
    r.bottom = S(64);
    FillRect(dc, &r, navy);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, bigfont);
    SetTextColor(dc, RGB(255, 255, 255));
    SetRect(&t, S(16), S(8), r.right - S(240), S(38));
    DrawTextW(dc, L"WsusOffline", -1, &t, DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, font);
    SetTextColor(dc, PALE);
    SetRect(&t, S(16), S(38), r.right - S(240), S(58));
    DrawTextW(dc, wide(L("Mises à jour hors ligne pour Windows XP et Windows 7", "Offline updates for Windows XP and Windows 7")), -1, &t, DT_SINGLELINE | DT_END_ELLIPSIS);
    EndPaint(gui, &p);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: if (gui && w != SIZE_MINIMIZED) { layout(LOWORD(l), HIWORD(l)); InvalidateRect(h, NULL, TRUE); } return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize.x = S(800); ((MINMAXINFO *)l)->ptMinTrackSize.y = S(460); return 0;
    case WM_PAINT: if (gui) { paint(); return 0; } break;
    case WM_CTLCOLORSTATIC: {
        int id = GetDlgCtrlID((HWND)l);
        if (id == ID_LOG) break;
        SetTextColor((HDC)w, id == ID_LANGLBL ? RGB(255, 255, 255) : INK);
        SetBkColor((HDC)w, id == ID_LANGLBL ? NAVY : PAPER);
        return (LRESULT)(id == ID_LANGLBL ? navy : paper);
    }
    case WM_CTLCOLORBTN: return (LRESULT)paper;
    case WM_NOTIFY: return notify((NMHDR *)l);
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_LANG:
            if (HIWORD(w) != CBN_SELCHANGE) break;
            set_language(SendMessageW((HWND)l, CB_GETCURSEL, 0, 0) == 0);
            set_texts(); refresh(); show_count();
            if (!busy) ready_text();
            InvalidateRect(h, NULL, TRUE);
            InvalidateRect(ctl(ID_LIST), NULL, TRUE);
            break;
        case ID_SYS: if (HIWORD(w) == CBN_SELCHANGE) fill_list(); break;
        case ID_DL: case ID_INST:
            if (HIWORD(w) != BN_CLICKED || busy || installing == (LOWORD(w) == ID_INST)) break;
            installing = LOWORD(w) == ID_INST;
            SetWindowTextW(ctl(ID_LOG), L"");
            refresh(); ready_text();
            break;
        case ID_ALL: tick_all(1); break;
        case ID_NONE: tick_all(0); break;
        case ID_GO: start(); break;
        case ID_STOP: ask_stop(); break;
        }
        return 0;
    case WM_SAY: on_say((const char *)l); return 0;
    case WM_ASK: return MessageBoxW(h, wide((const char *)l), L"WsusOffline", MB_YESNO | MB_ICONQUESTION) == IDYES;
    case WM_ITEM: on_item((int)w, LOWORD(l), HIWORD(l)); return 0;
    case WM_PROGRESS: SendMessageW(ctl(ID_BAR), PBM_SETRANGE32, 0, l * 100); SendMessageW(ctl(ID_BAR), PBM_SETPOS, barpos = (int)w * 100, 0); return 0;
    case WM_ELEVATE: return elevate();
    case WM_DONE:
        busy = 0;
        if (closing) { DestroyWindow(h); return 0; }
        refresh();
        SetFocus(ctl(ID_GO));
        return 0;
    case WM_CLOSE:
        if (!busy) DestroyWindow(h);
        else if (!closing && MessageBoxW(h, wide(installing ? L("Une installation est en cours. S'arrêter après la mise à jour en cours, puis fermer ?", "An installation is running. Stop after the current update, then close?")
                                                           : L("Un téléchargement est en cours. L'arrêter et fermer ?", "A download is running. Stop it and close?")),
                                         L"WsusOffline", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            if (busy) { closing = 1; ask_stop(); } else DestroyWindow(h);   /* it may have finished meanwhile */
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int gui_run(int start_install) {
    INITCOMMONCONTROLSEX ic = {sizeof ic, ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    NONCLIENTMETRICSW nm = {sizeof nm};
    WNDCLASSW wc = {0};
    BOOL (WINAPI *aware)(void) = (void *)GetProcAddress(GetModuleHandleW(L"user32"), "SetProcessDPIAware");  /* not on XP */
    if (aware) aware();
    InitCommonControlsEx(&ic);
    HDC dc = GetDC(NULL);
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof nm, &nm, 0);   /* Tahoma on XP, Segoe UI on 7 */
    font = CreateFontIndirectW(&nm.lfMessageFont);
    nm.lfMessageFont.lfHeight = -S(22);
    nm.lfMessageFont.lfWeight = FW_BOLD;
    bigfont = CreateFontIndirectW(&nm.lfMessageFont);
    navy = CreateSolidBrush(NAVY);
    paper = CreateSolidBrush(PAPER);
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    wc.hbrBackground = paper;
    wc.lpszClassName = L"wsusoff";
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(0, L"wsusoff", L"WsusOffline", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, S(900), S(600), NULL, NULL, wc.hInstance, NULL);
    if (!h) return 1;
    gui = h;
    installing = start_install;
    create_controls();
    set_texts();
    fill_list();
    refresh();
    ready_text();
    RECT r;
    GetClientRect(h, &r);
    layout(r.right, r.bottom);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(ctl(installing ? ID_GO : ID_SYS));
    if (start_install) start();
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0)
        if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
