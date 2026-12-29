/* What main.c (the work) and gui.c (the window) share. */
#ifndef APP_H
#define APP_H
#include <windows.h>
#include "core.h"

#define MAXITEMS 512
#define L(fr, en) (french ? (fr) : (en))   /* every message is written in both display languages */

/* main.c */
extern struct item items[MAXITEMS];
extern int nitems, french;
extern char chosen[MAXITEMS];      /* 1 = download this item */
extern volatile LONG stop;         /* set by the window: finish the current step, then return */
void say(int log, const char *fmt, ...);
void item_path(wchar_t *out, const struct item *it);
void set_language(int fr);
void download(void);
void install(int agreed);

/* gui.c. Called from the worker thread; they do nothing on the command line. */
enum { ST_NONE, ST_PRESENT, ST_BUSY, ST_OK, ST_FAIL };
extern HWND gui;                   /* NULL on the command line */
int gui_run(int start_install, int partial);
void gui_say(const char *s);
int gui_ask(const char *question);
void gui_item(int item, int status, int percent);
void gui_progress(int pos, int max);
int gui_elevate(void);             /* restarts the window as administrator; 0 if not possible */
#endif
