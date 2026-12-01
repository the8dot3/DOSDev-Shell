/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK's test helpers, for TK's own tests and for any program built on TK.
 * A test program links host/TKHOST.C (the stand-in platform, and these
 * helpers) in place of TKDOS.C. It queues keys from a script, runs the
 * program, and reads the last screen shown, cell by cell.
 *
 *     t_reset();
 *     t_keys("<F10><Down>\n<Alt-X>");
 *     hello_main();                        (or tk_run(), or a dialog)
 *     CHECK(t_find("Size") > 0, "Enter shows the size");
 *
 * In a script, characters are typed as they are, "\n" is Enter, <Name> is
 * a key by name (<Down>, <F1>, <Alt-X>, <Ctrl-Shift-F>, <Snap>), and "<<"
 * is '<'. <Snap> keeps the screen showing at that moment, for
 * t_snap_has: a dialog can be seen before the next key closes it. When
 * the script runs out, the platform keeps the screen in t_snap too, and
 * answers Esc, to close whatever is open; after 2,000 of those it stops
 * the run, so a dialog that never closes cannot hang the tests. */
#ifndef TKTEST_H
#define TKTEST_H

#include "../TK.H"

/* Counting checks: CHECK(condition, "what it shows"). A failure prints
 * the text and the line. */
extern int t_passes, t_fails;
#define CHECK(cond, what) \
    do { if (cond) t_passes++; else { t_fails++; printf("  FAIL  %s (line %d)\n", (what), __LINE__); } } while (0)

/* ---- the script ---------------------------------------------------------- */
void t_keys(const char *script);       /* queue keys, as above */
void t_key(int k);                     /* queue one key */
void t_mouse(int event, int row, int col);   /* queue a mouse event (a press goes through tk_mouse_press) */
void t_wheel(int row, int col, int dir);     /* a step of the wheel: -1 up, +1 down */
void t_wait(int ms);                   /* the clock moves on ms before the next key */
/* The mouse moves to row, col with no button: no event for the program,
 * but TK's pointer follows (tk_pointer), as on DOS. */
void t_move(int row, int col);
extern int t_cell_writes;              /* cells written one at a time (tk_plat_cell): the pointer */
/* Forget what the last test left: the keys, the counts, the screen, the
 * failures the platform was told to make. The clock moves on a second, so
 * no press makes a double one with the last test's. */
void t_reset(void);
extern int t_kpos, t_nkeys, t_extra;   /* keys taken, keys queued, Esc answered after the end */

/* ---- the screen ------------------------------------------------------------ */
extern int t_rows, t_cols;             /* the screen's size (set before tk_init) */
extern unsigned short t_screen[132 * 60], t_snap[132 * 60];
extern int t_shows, t_snapped, t_cursor, t_crow, t_ccol;
char *t_row(int r);                    /* row r of the last screen shown, as text */
int   t_has(int r, const char *s);     /* 1 if row r holds s */
int   t_find(const char *s);           /* the first row holding s, or -1 */
int   t_col(int r, const char *s);     /* where s starts on row r, or -1 */
int   t_char(int r, int c);            /* a cell's character */
int   t_attr(int r, int c);            /* a cell's colour */
int   t_snap_has(const char *s);       /* 1 if the screen kept by <Snap> holds s */
void  t_use_snap(void);                /* the kept screen becomes the one t_row reads */

/* ---- what the program asked of the platform -------------------------------- */
extern int t_init_fail;                /* tk_plat_init says the screen is too small */
extern int t_inits, t_dones;
extern int t_batch;                    /* every queued key is waiting at once: tk_pending says so */
extern long t_ms;                      /* the clock: moves on 50 ms each time it is read */
extern int t_pal_calls, t_pal_set, t_pal_restores;
extern unsigned char t_pal[48];
extern int t_shapes_ok, t_shape_calls, t_shape_n, t_shape_height, t_shape_dones, t_shapes_live;
extern unsigned char t_shape_codes[64], t_shape_dots[64 * 16];
/* t_lines_ok: the display offers the eight sizes of DOSBox-X's S3 (else
 * only DOS's own); t_lines_calls counts tk_plat_set_size; t_size_fail: the
 * next change fails, leaving DOS's size, as on DOS. */
extern int t_lines_ok, t_lines_calls, t_size_fail;
extern int t_given;
/* The file work's calls: the bytes free (tk_plat_free; -1: unknown), long
 * names (1, unless 0 here), true names refused (t_true_name_off), and
 * DOS's PATH for tk_plat_which, as TK paths: "C:\DOSDEV;D:\TOOLS". */
extern long long t_free;
extern int t_lfn, t_true_name_off;
extern char t_path[1024];                    /* tk_plat_give has given the display to the program */
/* When set, hears one letter for each thing put back: S for the shapes,
 * P for the colours, D for the screen. A test that crashes the program in
 * a child process reads, through a pipe, what was put back, and in what
 * order. */
extern int t_report_fd;

/* ---- folders, files and programs --------------------------------------------- */
/* Drives are folders: with t_root "/tmp/x", D:\PROJ is /tmp/x/D/PROJ. */
extern char t_root[TK_PATH];
extern char t_dir_fail[TK_PATH];       /* a folder tk_plat_dir says it can't read */
extern int t_dir_reads, t_file_opens, t_chdirs;   /* calls counted: tk_plat_dir, tk_plat_fopen, tk_plat_chdir */
extern int t_rename_fail;              /* set: the next tk_plat_rename fails */
int t_host(const char *path, char *out, size_t size);   /* the host's path for a TK path: 0, or -1 */
/* Nothing runs: each command is kept, with its flags, the folder the last
 * tk_plat_chdir went to, and whether the program's shapes were still on. */
typedef struct { char cmd[256], dir[TK_PATH]; int flags, shapes_live; char back[16]; } T_Run;   /* back: DOSDEV_BACK then, or "(unset)" */
extern T_Run t_runs[16];
extern char t_said[200];               /* the last line tk_plat_say wrote */
extern int t_rescans;                  /* tk_plat_rescan's calls */
extern char t_rescan_drive;            /* ... and its drive, the last time */
extern int t_nruns, t_run_status;
extern char t_chdir_last[TK_PATH];
extern void (*t_run_hook)(const char *cmd);   /* called while a program "runs" */

#endif
