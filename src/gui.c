/* The window: same choices as the command line, plus the display language and the list of updates to download.
   Standard Win32 controls with their own drawing, so it looks the same from Windows XP RTM to Windows 7.
   The work runs in one worker thread (main.c). */
#define WINVER 0x0501
#define _WIN32_WINNT 0x0501
#define _WIN32_IE 0x0600
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"

#define NAVY   RGB(0x1E, 0x3A, 0x5F)   /* sidebar */
#define NAVY2  RGB(0x2E, 0x4D, 0x76)   /* sidebar: current page, hover */
#define SKY    RGB(0xC7, 0xD5, 0xE8)   /* text on the sidebar */
#define BLUE   RGB(0x25, 0x63, 0xEB)
#define BLUE2  RGB(0x1D, 0x4E, 0xD8)
#define PALE   RGB(0xE8, 0xEF, 0xFD)
#define PAPER  RGB(0xF8, 0xFA, 0xFC)
#define WHITE  RGB(0xFF, 0xFF, 0xFF)
#define INK    RGB(0x0F, 0x17, 0x2A)
#define MUTED  RGB(0x47, 0x55, 0x69)
#define GRAY   RGB(0x64, 0x74, 0x8B)
#define LINE   RGB(0xCB, 0xD5, 0xE1)
#define TRACK  RGB(0xE2, 0xE8, 0xF0)
#define GREEN  RGB(0x04, 0x78, 0x57)
#define RED    RGB(0xB9, 0x1C, 0x1C)

/* in tab order; ID_SET0 is followed by one button per system */
enum { ID_DL = 100, ID_INST, ID_FR, ID_EN, ID_TITLE, ID_SUB, ID_SET0, ID_SETN = ID_SET0 + 4, ID_ALL, ID_NONE, ID_COUNT, ID_LIST,
       ID_LOG, ID_STATUS, ID_PCT, ID_BAR, ID_STOP, ID_GO, ID_END };
enum { WM_SAY = WM_APP, WM_ASK, WM_ITEM, WM_PROGRESS, WM_ELEVATE, WM_DONE };

HWND gui;
static HFONT font, boldfont, bigfont;
static HBRUSH paper, white;
static HICON logo;
static WNDPROC button_base, list_base;
static HWND hot;                                    /* button under the mouse */
static RECT card;                                   /* white area around the list or the log */
static int dpi = 96, busy, closing, filling;
static int agreed;                                  /* first installation only: resumed without the missing updates */
static int installing, set;                         /* the Install page is shown; system shown on the Download page */
static int barpos, barnow, barmax;                  /* finished steps, same plus the current one, total */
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
    int first = agreed;
    agreed = 0;
    if (installing) install(first); else download();
    PostMessageW(gui, WM_DONE, 0, 0);
    return 0;
}

/* ---------- drawing ---------- */
static void fill(HDC dc, const RECT *r, COLORREF c) {
    SetBkColor(dc, c);
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, r, NULL, 0, NULL);
}
/* GDI has no smooth edges: shapes are drawn 4 times larger in memory, then reduced */
#define BIG 4
static HDC big_begin(HDC dc, const RECT *r, COLORREF back) {
    RECT all = {0, 0, (r->right - r->left) * BIG, (r->bottom - r->top) * BIG};
    HDC m = CreateCompatibleDC(dc);
    SaveDC(m);
    SelectObject(m, CreateCompatibleBitmap(dc, all.right, all.bottom));
    fill(m, &all, back);
    return m;
}
static void big_end(HDC dc, const RECT *r, HDC m) {
    int w = r->right - r->left, h = r->bottom - r->top;
    HGDIOBJ b = GetCurrentObject(m, OBJ_BITMAP);
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchBlt(dc, r->left, r->top, w, h, m, 0, 0, w * BIG, h * BIG, SRCCOPY);
    RestoreDC(m, -1);
    DeleteObject(b);
    DeleteDC(m);
}
/* px10 = width in tenths of a pixel at 96 dpi */
static HPEN pen(int px10, COLORREF c) {
    LOGBRUSH b = {BS_SOLID, c, 0};
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, S(px10 * BIG) / 10, &b, 0, NULL);
}
/* rounded box as large as r, minus inset; body = NULL for the outline alone */
static void box(HDC m, const RECT *r, int inset, int radius, const COLORREF *body, COLORREF edge, int px10) {
    HPEN p = pen(px10, edge);
    HBRUSH b = body ? CreateSolidBrush(*body) : NULL;
    int d = S(inset * BIG) + S(px10 * BIG) / 20, round = S(radius * 2 * BIG);
    SaveDC(m);
    SelectObject(m, p);
    SelectObject(m, b ? (HGDIOBJ)b : GetStockObject(NULL_BRUSH));
    RoundRect(m, d, d, (r->right - r->left) * BIG - d, (r->bottom - r->top) * BIG - d, round, round);
    RestoreDC(m, -1);
    DeleteObject(p);
    if (b) DeleteObject(b);
}
/* line through n points given on a 24 x 24 grid, drawn 20 pixels wide from x, y */
static void stroke(HDC m, int x, int y, const POINT *pt, int n, COLORREF c, int px10) {
    POINT p[8];
    HPEN k = pen(px10, c);
    SaveDC(m);
    SelectObject(m, k);
    for (int i = 0; i < n; i++) { p[i].x = x + S(pt[i].x * BIG * 20) / 24; p[i].y = y + S(pt[i].y * BIG * 20) / 24; }
    Polyline(m, p, n);
    RestoreDC(m, -1);
    DeleteObject(k);
}
static int selected(int id) {
    return id == (installing ? ID_INST : ID_DL) || id == (french ? ID_FR : ID_EN) || id == ID_SET0 + set;
}
static void draw_button(const DRAWITEMSTRUCT *d) {
    int id = d->CtlID, sel = selected(id), off = d->itemState & ODS_DISABLED;
    int over = !off && (hot == d->hwndItem || (d->itemState & ODS_SELECTED));
    int side = id <= ID_EN, nav = id <= ID_INST;
    COLORREF body, edge, ink;
    if (side) { body = edge = sel || over ? NAVY2 : NAVY; ink = sel ? WHITE : off ? RGB(0x8F, 0xA5, 0xC2) : SKY; }
    else if (id == ID_ALL || id == ID_NONE) { body = edge = over ? PALE : PAPER; ink = off ? GRAY : BLUE2; }
    else if (id == ID_GO) { body = edge = over ? BLUE2 : BLUE; ink = WHITE; }
    else if (off) { body = sel ? TRACK : PAPER; edge = LINE; ink = GRAY; }
    else { body = sel ? PALE : over ? TRACK : WHITE; edge = sel ? BLUE : LINE; ink = sel ? BLUE2 : INK; }

    RECT r = d->rcItem, t = r;
    HDC m = big_begin(d->hDC, &r, side ? NAVY : PAPER);
    box(m, &r, 0, 6, &body, edge, sel && !side ? 15 : 10);
    if (nav) {
        static const POINT arrow[] = {{12, 3}, {12, 15}}, head[] = {{7, 10}, {12, 15}, {17, 10}}, tray[] = {{4, 16}, {4, 20}, {20, 20}, {20, 16}};
        static const POINT screen[] = {{3, 4}, {21, 4}, {21, 16}, {3, 16}, {3, 4}}, foot[] = {{8, 20}, {16, 20}}, tick[] = {{8, 10}, {11, 13}, {16, 7}};
        int x = S(14 * BIG), y = ((r.bottom - r.top) * BIG - S(20 * BIG)) / 2;
        if (id == ID_DL) { stroke(m, x, y, arrow, 2, ink, 18); stroke(m, x, y, head, 3, ink, 18); stroke(m, x, y, tray, 4, ink, 18); }
        else { stroke(m, x, y, screen, 5, ink, 18); stroke(m, x, y, foot, 2, ink, 18); stroke(m, x, y, tick, 3, ink, 18); }
        t.left += S(44);
    }
    if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) box(m, &r, 2, 4, NULL, side || id == ID_GO ? WHITE : BLUE, 20);
    big_end(d->hDC, &r, m);
    wchar_t s[128];
    GetWindowTextW(d->hwndItem, s, 128);
    SelectObject(d->hDC, id == ID_GO || (sel && nav) ? boldfont : font);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, ink);
    DrawTextW(d->hDC, s, -1, &t, (nav ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | (d->itemState & ODS_NOACCEL ? DT_HIDEPREFIX : 0));
}
static void draw_bar(const DRAWITEMSTRUCT *d) {
    static const COLORREF track = TRACK, blue = BLUE;
    RECT r = d->rcItem, f = r;
    HDC m = big_begin(d->hDC, &r, PAPER);
    box(m, &r, 0, 3, &track, TRACK, 10);
    if (barmax && barnow) {
        f.right = f.left + max(S(6), MulDiv(r.right - r.left, barnow, barmax));
        box(m, &f, 0, 3, &blue, BLUE, 10);
    }
    big_end(d->hDC, &r, m);
}
/* hover and hand cursor of the buttons */
static LRESULT CALLBACK button_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE && hot != h) {
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        hot = h;
        InvalidateRect(h, NULL, FALSE);
    }
    if (m == WM_MOUSELEAVE) { if (hot == h) hot = NULL; InvalidateRect(h, NULL, FALSE); }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_SETCURSOR) { SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND)); return 1; }
    return CallWindowProcW(button_base, h, m, w, l);
}
/* flat header of the list; the header sends its notifications to the list */
static LRESULT CALLBACK list_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    NMCUSTOMDRAW *c = (NMCUSTOMDRAW *)l;
    if (m == WM_NOTIFY && c->hdr.code == NM_CUSTOMDRAW && c->hdr.hwndFrom == ListView_GetHeader(h)) {
        RECT r = c->rc;
        if (c->dwDrawStage == CDDS_PREPAINT) { GetClientRect(c->hdr.hwndFrom, &r); fill(c->hdc, &r, WHITE); return CDRF_NOTIFYITEMDRAW; }
        if (c->dwDrawStage == CDDS_ITEMPREPAINT) {
            wchar_t s[64];
            HDITEMW i = {HDI_TEXT};
            i.pszText = s; i.cchTextMax = 64;
            SendMessageW(c->hdr.hwndFrom, HDM_GETITEMW, c->dwItemSpec, (LPARAM)&i);
            fill(c->hdc, &r, WHITE);
            r.left += 6;
            SetBkMode(c->hdc, TRANSPARENT);
            SetTextColor(c->hdc, MUTED);
            DrawTextW(c->hdc, s, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            return CDRF_SKIPDEFAULT;
        }
    }
    return CallWindowProcW(list_base, h, m, w, l);
}
/* check boxes: first image = empty, second = ticked. Their height is also the height of the rows. */
static void list_images(HWND list) {
    static const POINT tick[] = {{5, 11}, {9, 15}, {16, 6}};
    static const COLORREF body[] = {WHITE, BLUE};
    int w = S(28), h = S(30), b = S(18);
    HDC dc = GetDC(list), one = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, 2 * w, h);
    HIMAGELIST boxes = ImageList_Create(w, h, ILC_COLOR24, 2, 0), rows = ImageList_Create(1, h, ILC_COLOR24, 1, 0);
    HGDIOBJ old = SelectObject(one, bmp);
    RECT all = {0, 0, 2 * w, h};
    fill(one, &all, WHITE);
    for (int i = 0; i < 2; i++) {
        RECT r = {i * w + S(5), (h - b) / 2, i * w + S(5) + b, (h - b) / 2 + b};
        HDC m = big_begin(one, &r, WHITE);
        box(m, &r, 0, 3, &body[i], i ? BLUE : GRAY, 13);
        if (i) stroke(m, 0, 0, tick, 3, WHITE, 20);
        big_end(one, &r, m);
    }
    SelectObject(one, old);
    ImageList_Add(boxes, bmp, NULL);
    ImageList_Destroy(ListView_SetImageList(list, boxes, LVSIL_STATE));
    ListView_SetImageList(list, rows, LVSIL_SMALL);
    DeleteObject(bmp);
    DeleteDC(one);
    ReleaseDC(list, dc);
}

/* ---------- list ---------- */
static void show_count(void) {
    int n = 0;
    char s[128];
    for (int i = 0; i < nitems; i++) n += ticked[i] && in_set(&items[i], SETS[set]);
    wsprintfA(s, L("%d mise(s) à jour cochée(s) sur %d", "%d of %d updates selected"), n, ListView_GetItemCount(ctl(ID_LIST)));
    text(ID_COUNT, s);
}
static void fit_columns(void) {
    HWND list = ctl(ID_LIST);
    RECT r;
    GetClientRect(list, &r);
    int sys = SETS[set] ? 0 : S(150);               /* only useful when all systems are listed */
    int rest = r.right - S(130) - sys - S(150);
    ListView_SetColumnWidth(list, 0, S(130));
    ListView_SetColumnWidth(list, 1, max(rest, S(160)));
    ListView_SetColumnWidth(list, 2, sys);
    ListView_SetColumnWidth(list, 3, S(150));
}
static void fill_list(void) {
    HWND list = ctl(ID_LIST);
    int row = 0;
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
    filling = 1;
    ListView_SetCheckState(ctl(ID_LIST), -1, on);
    filling = 0;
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
static LRESULT draw_cell(NMLVCUSTOMDRAW *c) {
    static const COLORREF ink[] = {INK, MUTED, BLUE2, GREEN, RED};   /* by status */
    if (c->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (c->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
    if (c->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) {
        c->nmcd.uItemState &= ~CDIS_SELECTED;       /* the tick shows the choice; the current row only has a focus frame */
        c->clrText = c->iSubItem == 3 ? ink[(int)status[c->nmcd.lItemlParam]] : c->iSubItem == 2 ? MUTED : INK;
        c->clrTextBk = WHITE;
    }
    return CDRF_DODEFAULT;
}
static LRESULT notify(NMHDR *h) {
    if (h->idFrom != ID_LIST) return 0;
    if (h->code == NM_CUSTOMDRAW) return draw_cell((NMLVCUSTOMDRAW *)h);
    if (h->code == LVN_GETDISPINFOW) { LVITEMW *v = &((NMLVDISPINFOW *)h)->item; if (v->mask & LVIF_TEXT) cell(v); return 0; }
    if (h->code != LVN_ITEMCHANGING && h->code != LVN_ITEMCHANGED) return 0;
    NMLISTVIEW *c = (NMLISTVIEW *)h;
    int tick = (c->uChanged & LVIF_STATE) && ((c->uNewState ^ c->uOldState) & LVIS_STATEIMAGEMASK);
    if (h->code == LVN_ITEMCHANGING) return busy && tick;   /* the choice is frozen while downloading */
    if (tick && !filling) {
        ticked[c->lParam] = ListView_GetCheckState(h->hwndFrom, c->iItem) != 0;
        show_count();
    }
    return 0;
}

/* ---------- state of the window ---------- */
static void set_texts(void) {
    static const char *const fr[] = {"XP français", "XP anglais", "Win 7 32 bits", "Win 7 64 bits", "Tout"};
    static const char *const en[] = {"XP French", "XP English", "Win 7 32-bit", "Win 7 64-bit", "All"};
    for (int i = 0; i < NSETS; i++) text(ID_SET0 + i, L(fr, en)[i]);
    text(ID_DL, L("&Télécharger", "&Download"));
    text(ID_INST, L("&Installer", "&Install"));
    text(ID_ALL, L("Tout &cocher", "Select &all"));
    text(ID_NONE, L("Tout &décocher", "Select &none"));
    text(ID_STOP, L("&Arrêter", "Sto&p"));
    const char *col[] = {L("Numéro", "Number"), "Description", L("Système", "System"), L("État", "Status")};
    for (int i = 0; i < 4; i++) {
        LVCOLUMNW c = {LVCF_TEXT};
        c.pszText = (wchar_t *)wide(col[i]);
        SendMessageW(ctl(ID_LIST), LVM_SETCOLUMNW, i, (LPARAM)&c);
    }
}
static void show_bar(int now) {
    char s[16] = "";
    barnow = now;
    if (now) wsprintfA(s, "%d %%", MulDiv(100, now, barmax));
    text(ID_PCT, s);
    InvalidateRect(ctl(ID_BAR), NULL, FALSE);
}
static void refresh(void) {
    text(ID_TITLE, installing ? L("Installer sur ce poste", "Install on this computer") : L("Télécharger les mises à jour", "Download the updates"));
    text(ID_SUB, installing ? L("À lancer depuis la clé USB, sans connexion Internet. Sauvegardez d'abord ce poste.\nL'installation reprend seule après chaque redémarrage.",
                                "Run this from the USB drive; no Internet connection is needed. Back up the computer first.\nThe installation resumes by itself after each restart.")
                            : L("Choisissez le système à mettre à jour, puis les mises à jour à emporter.", "Choose the system to update, then the updates to take with you."));
    text(ID_GO, installing ? L("La&ncer l'installation", "Sta&rt installation") : L("Lancer le télécharge&ment", "Sta&rt download"));
    for (int id = ID_DL; id < ID_END; id++) {
        if (id >= ID_SET0 && id <= ID_LIST) ShowWindow(ctl(id), installing ? SW_HIDE : SW_SHOW);
        /* the choices are frozen while working, except the language */
        if (id <= ID_INST || (id >= ID_SET0 && id <= ID_NONE)) EnableWindow(ctl(id), !busy);
    }
    ShowWindow(ctl(ID_LOG), installing ? SW_SHOW : SW_HIDE);
    EnableWindow(ctl(ID_STOP), busy);
    ShowWindow(ctl(ID_STOP), busy ? SW_SHOW : SW_HIDE);
    ShowWindow(ctl(ID_GO), busy ? SW_HIDE : SW_SHOW);
    RedrawWindow(gui, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
static void ready_text(void) {
    text(ID_STATUS, installing ? L("Prêt à installer.", "Ready to install.") : L("Prêt à télécharger.", "Ready to download."));
    text(ID_LOG, L("Le détail de l'installation s'affichera ici.", "The details of the installation will appear here."));
    show_bar(0);
}
static void start(void) {
    int any = 0;
    if (busy) return;
    if (!installing) {
        for (int i = 0; i < nitems; i++) any |= chosen[i] = ticked[i] && in_set(&items[i], SETS[set]);
        if (!any) { text(ID_STATUS, L("Cochez au moins une mise à jour à télécharger.", "Select at least one update to download.")); SetFocus(ctl(ID_LIST)); return; }
    }
    text(ID_LOG, "");
    show_bar(0);
    stop = 0;
    busy = 1;
    HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (t) CloseHandle(t); else { busy = 0; text(ID_STATUS, L("Mémoire insuffisante.", "Out of memory.")); }
    refresh();
    SetFocus(ctl(busy ? ID_STOP : ID_GO));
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
    if (st == ST_BUSY) show_bar(barpos + pc);
}
static int elevate(void) {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    if ((INT_PTR)ShellExecuteW(gui, L"runas", self, L"gui-install", NULL, SW_SHOWNORMAL) <= 32) return 0;
    closing = 1;                                       /* the new window takes over */
    return 1;
}

/* ---------- layout ---------- */
#define SIDE 200                                       /* width of the sidebar */
static void place(int id, int x, int y, int w, int h) { MoveWindow(ctl(id), x, y, w, h, TRUE); }
static void layout(void) {
    RECT r;
    GetClientRect(gui, &r);
    int h = r.bottom, x = S(SIDE + 24), w = r.right - x - S(24), pill = min(S(120), (w - 4 * S(8)) / NSETS);
    int go = S(216), left = w - go - S(24);
    place(ID_DL, S(12), S(88), S(SIDE - 24), S(42));
    place(ID_INST, S(12), S(136), S(SIDE - 24), S(42));
    place(ID_FR, S(12), h - S(48), S(84), S(32));
    place(ID_EN, S(104), h - S(48), S(84), S(32));
    place(ID_TITLE, x, S(18), w, S(32));
    place(ID_SUB, x, S(54), w, S(40));
    for (int i = 0; i < NSETS; i++) place(ID_SET0 + i, x + i * (pill + S(8)), S(88), pill, S(36));
    place(ID_COUNT, x, S(143), w - S(248), S(20));
    place(ID_ALL, x + w - S(240), S(136), S(116), S(32));
    place(ID_NONE, x + w - S(116), S(136), S(116), S(32));
    SetRect(&card, x, installing ? S(108) : S(176), x + w, h - S(86));
    place(ID_LIST, card.left + S(5), card.top + S(5), w - S(10), card.bottom - card.top - S(10));
    place(ID_LOG, card.left + S(12), card.top + S(10), w - S(17), card.bottom - card.top - S(20));
    place(ID_STATUS, x, h - S(64), left - S(56), S(20));
    place(ID_PCT, x + left - S(50), h - S(64), S(50), S(20));
    place(ID_BAR, x, h - S(36), left, S(6));
    place(ID_GO, x + w - go, h - S(64), go, S(42));
    place(ID_STOP, x + w - go, h - S(64), go, S(42));
    fit_columns();
    InvalidateRect(gui, NULL, TRUE);
}
static HWND add(const wchar_t *cls, DWORD style, int id) {
    HWND c = CreateWindowExW(0, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, gui, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)(id == ID_TITLE ? bigfont : font), FALSE);
    return c;
}
static void button(int id) { button_base = (WNDPROC)SetWindowLongW(add(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, id), GWL_WNDPROC, (LONG)button_proc); }
static void create_controls(void) {
    /* creation order = tab order */
    for (int id = ID_DL; id <= ID_EN; id++) button(id);
    text(ID_FR, "Français");
    text(ID_EN, "English");
    add(L"STATIC", 0, ID_TITLE);
    add(L"STATIC", 0, ID_SUB);
    for (int id = ID_SET0; id <= ID_NONE; id++) button(id);
    add(L"STATIC", SS_ENDELLIPSIS, ID_COUNT);          /* right before the list: screen readers use it as its name */
    HWND list = add(WC_LISTVIEWW, LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER | WS_TABSTOP, ID_LIST);
    add(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP, ID_LOG);
    add(L"STATIC", SS_ENDELLIPSIS | SS_NOPREFIX, ID_STATUS);
    add(L"STATIC", SS_RIGHT, ID_PCT);
    add(L"STATIC", SS_OWNERDRAW, ID_BAR);
    button(ID_STOP);
    button(ID_GO);
    SendMessageW(ctl(ID_LOG), EM_SETLIMITTEXT, 0, 0);
    list_base = (WNDPROC)SetWindowLongW(list, GWL_WNDPROC, (LONG)list_proc);
    ListView_SetExtendedListViewStyle(list, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    list_images(list);
    for (int i = 0; i < 4; i++) {
        LVCOLUMNW c = {LVCF_WIDTH | LVCF_SUBITEM};
        c.cx = 100; c.iSubItem = i;
        SendMessageW(list, LVM_INSERTCOLUMNW, i, (LPARAM)&c);
    }
    memset(ticked, 1, sizeof ticked);   /* everything is selected, as on the command line */
}
static void label(HDC dc, const wchar_t *s, HFONT f, COLORREF c, int x, int y) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    TextOutW(dc, x, y, s, lstrlenW(s));
}
static void paint(void) {
    PAINTSTRUCT p;
    HDC dc = BeginPaint(gui, &p);
    HPEN line = CreatePen(PS_SOLID, 1, LINE);
    RECT r;
    SaveDC(dc);
    GetClientRect(gui, &r);
    r.right = S(SIDE);
    fill(dc, &r, NAVY);
    DrawIconEx(dc, S(16), S(24), logo, S(40), S(40), 0, NULL, DI_NORMAL);
    SetBkMode(dc, TRANSPARENT);
    label(dc, L"WsusOffline", boldfont, WHITE, S(66), S(27));
    label(dc, L"Windows XP, 7", font, SKY, S(66), S(45));
    label(dc, wide(L("Langue", "Language")), font, SKY, S(16), r.bottom - S(72));
    SelectObject(dc, line);
    SelectObject(dc, white);
    RoundRect(dc, card.left, card.top, card.right, card.bottom, S(12), S(12));
    RestoreDC(dc, -1);
    DeleteObject(line);
    EndPaint(gui, &p);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int id = LOWORD(w);
    switch (m) {
    case WM_SIZE: if (gui && w != SIZE_MINIMIZED) layout(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize.x = S(780); ((MINMAXINFO *)l)->ptMinTrackSize.y = S(480); return 0;
    case WM_PAINT: if (gui) { paint(); return 0; } break;
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        SaveDC(d->hDC);
        if (w == ID_BAR) draw_bar(d); else draw_button(d);
        RestoreDC(d->hDC, -1);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:
        id = GetDlgCtrlID((HWND)l);
        SetTextColor((HDC)w, id == ID_SUB || id == ID_COUNT || id == ID_PCT ? MUTED : INK);
        SetBkColor((HDC)w, id == ID_LOG ? WHITE : PAPER);
        return (LRESULT)(id == ID_LOG ? white : paper);
    case WM_NOTIFY: return notify((NMHDR *)l);
    case WM_COMMAND:
        if (id >= ID_SET0 && id <= ID_SETN) {
            if (busy || set == id - ID_SET0) return 0;
            set = id - ID_SET0;
            for (int i = 0; i < NSETS; i++) InvalidateRect(ctl(ID_SET0 + i), NULL, FALSE);
            fill_list();
            return 0;
        }
        switch (id) {
        case IDOK:                                     /* Enter: the focused button, else the main one */
            if (GetWindowLongW(GetFocus(), GWL_WNDPROC) == (LONG)button_proc) SendMessageW(GetFocus(), BM_CLICK, 0, 0);
            else start();
            break;
        case ID_FR: case ID_EN:
            if (french == (id == ID_FR)) break;
            set_language(id == ID_FR);
            set_texts(); refresh(); show_count();
            if (!busy) ready_text();
            break;
        case ID_DL: case ID_INST:
            if (busy || installing == (id == ID_INST)) break;
            installing = id == ID_INST;
            refresh(); ready_text(); layout();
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
    case WM_PROGRESS: barmax = (int)l * 100; show_bar(barpos = (int)w * 100); return 0;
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

int gui_run(int start_install, int partial) {
    INITCOMMONCONTROLSEX ic = {sizeof ic, ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    NONCLIENTMETRICSW nm = {sizeof nm};
    LOGFONTW *lf = &nm.lfMessageFont;                  /* Tahoma on XP, Segoe UI on 7 */
    WNDCLASSW wc = {0};
    RECT area;
    BOOL (WINAPI *aware)(void) = (void *)GetProcAddress(GetModuleHandleW(L"user32"), "SetProcessDPIAware");  /* not on XP */
    if (aware) aware();
    InitCommonControlsEx(&ic);
    HDC dc = GetDC(NULL);
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof nm, &nm, 0);
    lf->lfHeight = min(lf->lfHeight, -S(13));          /* negative: the larger of the two */
    font = CreateFontIndirectW(lf);
    lf->lfWeight = FW_SEMIBOLD;
    boldfont = CreateFontIndirectW(lf);
    lf->lfHeight = -S(22);
    bigfont = CreateFontIndirectW(lf);
    paper = CreateSolidBrush(PAPER);
    white = CreateSolidBrush(WHITE);
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(NULL);
    logo = LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, S(40), S(40), 0);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.hbrBackground = paper;
    wc.lpszClassName = L"wsusoff";
    RegisterClassW(&wc);
    /* a fresh Windows XP may only have an 800 x 600 screen */
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int w = min(S(1000), area.right - area.left), ht = min(S(660), area.bottom - area.top);
    HWND h = CreateWindowExW(0, L"wsusoff", L"WsusOffline", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             (area.left + area.right - w) / 2, (area.top + area.bottom - ht) / 2, w, ht, NULL, NULL, wc.hInstance, NULL);
    if (!h) return 1;
    gui = h;
    installing = start_install;
    agreed = partial;
    create_controls();
    set_texts();
    fill_list();
    refresh();
    ready_text();
    layout();
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(ctl(ID_GO));
    if (start_install) start();
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0)
        if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
