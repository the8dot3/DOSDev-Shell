/* DS - the DOS side, for DJGPP: the text screen, the keyboard, the mouse
 * and the colours, through the PC BIOS (interrupts 10h and 16h) and the
 * mouse driver (33h). Everything else in DS is plain C.
 *
 * This file began as DE's DOS.C (the DOSDev Editor's); see SHARED.md.
 *
 * Each BIOS or mouse call from protected mode is a trip to real mode and
 * back, which costs far more than the call itself, under DOSBox-X most of
 * all. So what can be read from the BIOS's own memory is read there (is a
 * key waiting, the Shift keys, the clock), and the screen is written only
 * where it changed. */
#include <crt0.h>
#include <ctype.h>
#include <dir.h>
#include <dpmi.h>
#include <fcntl.h>
#include <go32.h>
#include <io.h>
#include <limits.h>
#include <pc.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/exceptn.h>
/* <dir.h> names DOS's attribute bits FA_..., the names DS gives its own
 * (DS.H); its are put away here, and DOS_... below stand for them. */
#undef FA_RDONLY
#undef FA_HIDDEN
#undef FA_SYSTEM
#undef FA_LABEL
#undef FA_DIREC
#undef FA_ARCH
#include "DS.H"

Mouse mouse;

#define MAXCELLS (132 * 60)
static unsigned short user[MAXCELLS];  /* the DOS screen, as DS found it */
static int user_rows, user_cols, user_ok;
static unsigned short *shown;          /* what's on the screen now */
static int rows, cols, srow, scol, shape = -1, has_mouse, buttons, mrow = -1, mcol = -1;
static int has_wheel, wheel_left;      /* a wheel the driver reports, and steps not yet given */
static int crow = -1, ccol = -1;
static int mode;                       /* the BIOS video mode DS found, and keeps */

/* The BIOS data area, at segment 40h. */
#define BIOS_SHIFT    0x417            /* Shift, Ctrl, Alt ... */
#define BIOS_KBD_HEAD 0x41A            /* the keyboard buffer: the next key */
#define BIOS_KBD_TAIL 0x41C            /* ... and where the next one goes */
#define BIOS_TICKS    0x46C            /* timer ticks, 18.2 a second */
#define BIOS_MODE     0x449            /* the video mode */

static void bios(int vec, __dpmi_regs *r)
{
    r->x.ss = r->x.sp = 0;             /* the DPMI host gives the stack */
    __dpmi_int(vec, r);
}

static int mouse_call(int ax, int *bx, int *cx, int *dx)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = (unsigned short)ax;
    if (bx) r.x.bx = (unsigned short)*bx;
    if (cx) r.x.cx = (unsigned short)*cx;
    if (dx) r.x.dx = (unsigned short)*dx;
    bios(0x33, &r);
    if (bx) *bx = r.x.bx;
    if (cx) *cx = r.x.cx;
    if (dx) *dx = r.x.dx;
    return r.x.ax;
}

static void cursor_shape(int cx)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x01;
    r.x.cx = (unsigned short)cx;
    bios(0x10, &r);
}

static void blink(int on)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1003;                   /* attribute bit 7: blink, or bright background */
    r.h.bl = (unsigned char)on;
    bios(0x10, &r);
}

/* ---- colours ------------------------------------------------------------------- */
/* The VGA's colour registers (its DAC) behind the 16 text colours: DS's
 * theme while DS has the screen, and what DS found after DS ends. */
static unsigned char pal_dac[16];      /* the DAC register each text colour shows */
static unsigned char pal_found[48];    /* their colours when DS first changed them (6-bit) */
static unsigned char pal_want[48];     /* DS's colours (8-bit), while it has some */
static int pal_known, pal_wanted, pal_shown;

static void pal_learn(void)
{
    __dpmi_regs r;
    int i;
    for (i = 0; i < 16; i++) {
        memset(&r, 0, sizeof r);
        r.x.ax = 0x1007;               /* which DAC register a text colour uses */
        r.h.bl = (unsigned char)i;
        bios(0x10, &r);
        pal_dac[i] = r.h.bh;
        memset(&r, 0, sizeof r);
        r.x.ax = 0x1015;               /* what colour it holds */
        r.x.bx = pal_dac[i];
        bios(0x10, &r);
        pal_found[3 * i] = r.h.dh;
        pal_found[3 * i + 1] = r.h.ch;
        pal_found[3 * i + 2] = r.h.cl;
    }
    pal_known = 1;
}

static void dac_set(int reg, int red, int green, int blue)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1010;
    r.x.bx = (unsigned short)reg;
    r.h.dh = (unsigned char)red;
    r.h.ch = (unsigned char)green;
    r.h.cl = (unsigned char)blue;
    bios(0x10, &r);
}

/* DS's colours on the screen (on), or the ones it found (off). */
static void pal_show(int on)
{
    int i;
    if (on && pal_wanted) {
        if (!pal_known)
            pal_learn();
        for (i = 0; i < 16; i++)
            dac_set(pal_dac[i], pal_want[3 * i] >> 2, pal_want[3 * i + 1] >> 2, pal_want[3 * i + 2] >> 2);
        pal_shown = 1;
    } else if (pal_shown) {
        for (i = 0; i < 16; i++)
            dac_set(pal_dac[i], pal_found[3 * i], pal_found[3 * i + 1], pal_found[3 * i + 2]);
        pal_shown = 0;
    }
}

void plat_palette(const unsigned char rgb[48])
{
    if (rgb) {
        memcpy(pal_want, rgb, 48);
        pal_wanted = 1;
        pal_show(1);
    } else {
        pal_wanted = 0;
        pal_show(0);
    }
}

/* Keep the DOS screen as it is now, to put back later. */
static void keep_user_screen(void)
{
    int text_mode = _farpeekb(_dos_ds, BIOS_MODE);
    user_rows = ScreenRows();
    user_cols = ScreenCols();
    user_ok = (text_mode <= 3 || text_mode == 7) && user_rows * user_cols <= MAXCELLS;
    if (user_ok)
        ScreenRetrieve(user);
    ScreenGetCursor(&srow, &scol);
}

static void put_user_screen(void)
{
    if (user_ok && user_rows == ScreenRows() && user_cols == ScreenCols())
        ScreenUpdate(user);
    else
        ScreenClear();
    ScreenSetCursor(srow, scol);
}

/* DS's screen, from nothing, when DS starts. */
static void take_screen(void)
{
    rows = ScreenRows();
    cols = ScreenCols();
    free(shown);
    shown = malloc(rows * cols * 2);   /* what DS never draws: the first show writes it all */
    if (shown)
        memset(shown, 0xFF, rows * cols * 2);
    shape = crow = ccol = -1;
    blink(0);
    pal_show(1);
    has_mouse = (mouse_call(0, NULL, NULL, NULL) & 0xFFFF) == 0xFFFF;
    has_wheel = wheel_left = 0;
    if (has_mouse) {
        /* CuteMouse's wheel: function 11h answers 574Dh ("WM") when the
         * driver has it, and CX bit 0 when the mouse has a wheel; from
         * then on function 3 gives the wheel's steps in BH. Other drivers
         * don't answer, and the wheel is never reported. */
        int bx = 0, cx = 0, dx = 0;
        has_wheel = (mouse_call(0x11, &bx, &cx, &dx) & 0xFFFF) == 0x574D && (cx & 1);
        mouse_call(1, NULL, NULL, NULL);
    }
    buttons = 0;
}

/* ---- DOS's critical errors -------------------------------------------------------- */
/* When a drive isn't ready (a floppy drive with no disk in it), DOS calls
 * interrupt 24h, whose usual handler asks "Abort, Retry, Fail?" over DS's
 * screen. While DS has the screen, a handler of its own answers instead:
 * Fail, so the call that met the error just fails (Ignore if DOS doesn't
 * allow Fail for that call). It is real-mode code, in DOS memory:
 *     test ah, 08h ; jnz fail ; test ah, 20h ; jnz ignore
 *     fail: mov al, 3 ; iret
 *     ignore: mov al, 0 ; iret
 * DOS puts back the vector it found when DS ends, in any way. */
static const unsigned char crit_code[16] = {
    0xF6, 0xC4, 0x08, 0x75, 0x05, 0xF6, 0xC4, 0x20, 0x75, 0x03, 0xB0, 0x03, 0xCF, 0xB0, 0x00, 0xCF,
};
static __dpmi_raddr crit_old;
static int crit_seg = -1, crit_on;

static void crit_install(void)
{
    __dpmi_raddr a;
    int sel;
    if (crit_on)
        return;
    if (crit_seg < 0) {
        int seg = __dpmi_allocate_dos_memory(1, &sel);
        if (seg == -1)
            return;
        crit_seg = seg;
        dosmemput(crit_code, sizeof crit_code, (unsigned long)seg * 16);
    }
    if (__dpmi_get_real_mode_interrupt_vector(0x24, &crit_old))
        return;
    a.segment = (unsigned short)crit_seg;
    a.offset16 = 0;
    if (!__dpmi_set_real_mode_interrupt_vector(0x24, &a))
        crit_on = 1;
}

/* DOS's own handler back: when DS ends, and while a program DS starts
 * runs, which should see DOS's usual question. */
static void crit_remove(void)
{
    if (crit_on) {
        __dpmi_set_real_mode_interrupt_vector(0x24, &crit_old);
        crit_on = 0;
    }
}

int plat_init(void)
{
    if (ScreenRows() < 25 || ScreenCols() < 80)
        return 1;
    mode = _farpeekb(_dos_ds, BIOS_MODE);
    keep_user_screen();
    crit_install();
    __djgpp_set_ctrl_c(0);             /* Ctrl+C is a key (Copy), and Ctrl+Break */
    signal(SIGINT, SIG_IGN);           /* ... doesn't end DS */
    take_screen();
    return 0;
}

/* Give the screen back to DOS, as it was. */
static void give_screen(void)
{
    if (has_mouse)
        mouse_call(2, NULL, NULL, NULL);
    blink(1);
    pal_show(0);
    cursor_shape(0x0607);
    put_user_screen();
}

void plat_done(void)
{
    crit_remove();
    give_screen();
    free(shown);
    shown = NULL;
}

int plat_rows(void) { return rows; }
int plat_cols(void) { return cols; }

/* Only the rows that changed are written; the mouse pointer is taken off
 * the screen while they are, as the mouse driver asks. */
void plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    int r, hidden = 0, n = cols * 2;
    for (r = 0; r < rows; r++) {
        const unsigned short *line = cells + r * cols;
        if (shown && !memcmp(shown + r * cols, line, n))
            continue;
        if (has_mouse && !hidden) {
            mouse_call(2, NULL, NULL, NULL);
            hidden = 1;
        }
        ScreenUpdateLine(line, r);
        if (shown)
            memcpy(shown + r * cols, line, n);
    }
    if (hidden)
        mouse_call(1, NULL, NULL, NULL);
    if (cursor != shape) {
        cursor_shape(cursor == 0 ? 0x2000 : cursor == 2 ? 0x0007 : 0x0607);
        shape = cursor;
    }
    if (cursor && (row != crow || col != ccol)) {
        ScreenSetCursor(row, col);
        crow = row;
        ccol = col;
    }
}

/* What INT 16h AH=12h would say about Shift and Ctrl, read straight from
 * the BIOS's memory. */
static int shift_flags(void)
{
    return _farpeekb(_dos_ds, BIOS_SHIFT);
}

static int key_waiting(void)
{
    return _farpeekw(_dos_ds, BIOS_KBD_HEAD) != _farpeekw(_dos_ds, BIOS_KBD_TAIL);
}

long plat_ms(void)
{
    return (long)(_farpeekl(_dos_ds, BIOS_TICKS) * 54.9254);
}

int plat_shift(void)
{
    return (shift_flags() & 3) != 0;
}

/* The Alt key's letters, by scan code. */
static int alt_letter(int scan)
{
    static const char row1[] = "QWERTYUIOP", row2[] = "ASDFGHJKL", row3[] = "ZXCVBNM", digits[] = "1234567890";
    if (scan >= 0x10 && scan <= 0x19) return row1[scan - 0x10];
    if (scan >= 0x1E && scan <= 0x26) return row2[scan - 0x1E];
    if (scan >= 0x2C && scan <= 0x32) return row3[scan - 0x2C];
    if (scan >= 0x78 && scan <= 0x81) return digits[scan - 0x78];
    switch (scan) {
    case 0x27: return ';';
    case 0x28: return '\'';
    case 0x33: return ',';
    case 0x34: return '.';
    case 0x35: return '/';
    case 0x82: return '-';
    case 0x83: return '=';
    }
    return 0;
}

/* A BIOS keystroke (scan code << 8 | character) as one of DS's keys. */
static int translate(int ax)
{
    int scan = (ax >> 8) & 0xFF, ch = ax & 0xFF, f = shift_flags();
    int shift = (f & 3) ? KM_SHIFT : 0;
    if (ch == 0 || (ch == 0xE0 && scan != 0)) {
        int a;
        switch (scan) {
        case 0x48: return DK_UP | shift;
        case 0x50: return DK_DOWN | shift;
        case 0x4B: return DK_LEFT | shift;
        case 0x4D: return DK_RIGHT | shift;
        case 0x47: return DK_HOME | shift;
        case 0x4F: return DK_END | shift;
        case 0x49: return DK_PGUP | shift;
        case 0x51: return DK_PGDN | shift;
        case 0x52: return DK_INS | shift;
        case 0x53: return DK_DEL | shift;
        case 0x8D: return KM_CTRL | DK_UP | shift;
        case 0x91: return KM_CTRL | DK_DOWN | shift;
        case 0x73: return KM_CTRL | DK_LEFT | shift;
        case 0x74: return KM_CTRL | DK_RIGHT | shift;
        case 0x77: return KM_CTRL | DK_HOME | shift;
        case 0x75: return KM_CTRL | DK_END | shift;
        case 0x84: return KM_CTRL | DK_PGUP | shift;
        case 0x76: return KM_CTRL | DK_PGDN | shift;
        case 0x92: return KM_CTRL | DK_INS;
        case 0x93: return KM_CTRL | DK_DEL;
        case 0x98: return KM_ALT | DK_UP;
        case 0xA0: return KM_ALT | DK_DOWN;
        case 0x9B: return KM_ALT | DK_LEFT;
        case 0x9D: return KM_ALT | DK_RIGHT;
        case 0x0F: return KM_SHIFT | DK_TAB;
        case 0x94: return KM_CTRL | DK_TAB;
        case 0x0E: return KM_ALT | DK_BACKSPACE;
        case 0x1C: case 0xA6: return KM_ALT | DK_ENTER;
        case 0x85: return DK_F11;
        case 0x86: return DK_F12;
        case 0x87: return KM_SHIFT | DK_F11;
        case 0x88: return KM_SHIFT | DK_F12;
        case 0x89: return KM_CTRL | DK_F11;
        case 0x8A: return KM_CTRL | DK_F12;
        case 0x8B: return KM_ALT | DK_F11;
        case 0x8C: return KM_ALT | DK_F12;
        }
        if (scan >= 0x3B && scan <= 0x44) return DK_F1 + scan - 0x3B;
        if (scan >= 0x54 && scan <= 0x5D) return KM_SHIFT | (DK_F1 + scan - 0x54);
        if (scan >= 0x5E && scan <= 0x67) return KM_CTRL | (DK_F1 + scan - 0x5E);
        if (scan >= 0x68 && scan <= 0x71) return KM_ALT | (DK_F1 + scan - 0x68);
        a = alt_letter(scan);
        return a ? KM_ALT | a : DK_NONE;
    }
    if (ch == 8 && scan == 0x0E) return DK_BACKSPACE;
    if (ch == 0x7F && scan == 0x0E) return KM_CTRL | DK_BACKSPACE;
    if (ch == 9 && scan == 0x0F) return DK_TAB;
    if (ch == 13 && (scan == 0x1C || scan == 0xE0)) return DK_ENTER;
    if (ch == 10 && (scan == 0x1C || scan == 0xE0)) return KM_CTRL | DK_ENTER;
    if (ch == 27 && scan == 0x01) return DK_ESC;
    if (ch < 32) return KM_CTRL | ('@' + ch) | shift;     /* Ctrl-A is 1 */
    if (ch == ' ' && (f & 4)) return KM_CTRL | ' ';         /* Ctrl-Space */
    return ch;
}

/* Is a key waiting that DS will act on? The main loop draws only when
 * none is, so keys that come faster than the screen can be drawn are all
 * taken first, and holding a key down never runs on after it's let go. */
int plat_pending(void)
{
    unsigned head = _farpeekw(_dos_ds, BIOS_KBD_HEAD), k;
    if (head == _farpeekw(_dos_ds, BIOS_KBD_TAIL))
        return 0;
    k = _farpeekw(_dos_ds, 0x400 + head);
    if ((k & 0xFF) == 0xF0 && (k >> 8))
        k &= 0xFF00;                   /* as INT 16h AH=10h gives it */
    return translate(k) != DK_NONE;
}

int plat_key(void)
{
    for (;;) {
        __dpmi_regs r;
        if (key_waiting()) {
            int k;
            memset(&r, 0, sizeof r);
            r.h.ah = 0x10;             /* read it, extended keys too */
            bios(0x16, &r);
            k = translate(r.x.ax);
            if (k != DK_NONE)
                return k;
            continue;
        }
        if (has_mouse) {
            int b = 0, x = 0, y = 0, row, col;
            mouse_call(3, &b, &x, &y);
            if (has_wheel)
                wheel_left += (signed char)(b >> 8);   /* down is positive */
            b &= 0xFF;
            row = y / 8;
            col = x / 8;
            mouse.wheel = 0;
            if ((b & 1) != (buttons & 1)) {
                buttons = b;
                mrow = row;
                mcol = col;
                mouse.row = row;
                mouse.col = col;
                mouse.event = (b & 1) ? mouse_press(row, col) : M_RELEASE;
                return DK_MOUSE;
            }
            if ((b & 1) && (row != mrow || col != mcol)) {
                mrow = row;
                mcol = col;
                mouse.row = row;
                mouse.col = col;
                mouse.event = M_DRAG;
                return DK_MOUSE;
            }
            if (wheel_left) {          /* one step at a time */
                mouse.row = row;
                mouse.col = col;
                mouse.event = M_WHEEL;
                mouse.wheel = wheel_left > 0 ? 1 : -1;
                wheel_left -= mouse.wheel;
                return DK_MOUSE;
            }
        }
        __dpmi_yield();                /* let DOSBox-X rest while nothing happens */
    }
}

/* ---- running programs ----------------------------------------------------------- */

/* A key, after the ones typed while the program ran (they were for it). */
static void wait_key(void)
{
    __dpmi_regs r;
    while (key_waiting()) {
        memset(&r, 0, sizeof r);
        r.h.ah = 0x10;
        bios(0x16, &r);
    }
    memset(&r, 0, sizeof r);
    r.h.ah = 0x10;
    bios(0x16, &r);
}

/* Leave DS's screen to a program: the screen as DOS had it, with DOS's
 * colours, cursor and blinking, no mouse pointer, and DOS's own
 * critical-error handler. (Character shapes and the number of lines go
 * back here too, once DS changes them.) */
static void leave_screen(void)
{
    crit_remove();
    give_screen();
}

/* Back from a program: DS's text mode if the program changed it, the
 * screen's size read again, DS's colours, mouse and handler. take_screen
 * forgets what was shown, so the next show writes every cell. */
static void come_back(void)
{
    if (_farpeekb(_dos_ds, BIOS_MODE) != mode) {
        __dpmi_regs r;
        memset(&r, 0, sizeof r);
        r.h.al = (unsigned char)mode;  /* AH = 0: set the mode */
        bios(0x10, &r);
    }
    take_screen();
    crit_install();
}

int plat_run(const char *cmd, int flags)
{
    int st;
    if (strlen(cmd) > CMD_MAX)
        return -1;
    leave_screen();
    if (flags & PR_SHELL)
        fputs("\r\nType EXIT to come back to DS.\r\n", stdout);
    fflush(stdout);
    st = system(cmd);
    keep_user_screen();                /* what DOS shows when DS ends: the program's last screen */
    if (flags & PR_PAUSE) {
        fputs("\r\nPress a key to go back to DS.", stdout);
        fflush(stdout);
        wait_key();
    }
    come_back();
    return st;
}

/* The drive is made current first (setdisk), then the folder on it. */
int plat_chdir(const char *path)
{
    int d;
    if (!isalpha((unsigned char)path[0]) || path[1] != ':')
        return -1;
    d = toupper((unsigned char)path[0]) - 'A';
    setdisk(d);
    if (getdisk() != d)
        return -1;
    return chdir(path) ? -1 : 0;
}

int plat_which(const char *program, char *out)
{
    static const char *const exts[] = { ".COM", ".EXE", ".BAT" };
    const char *s = getenv("PATH");
    char d[DS_PATH], name[DS_PATH], p[DS_PATH];
    int i;
    out[0] = 0;
    if (!s)
        return 0;
    while (*s) {
        const char *end = strchr(s, ';');
        int n = end ? (int)(end - s) : (int)strlen(s);
        if (n > 0 && n < DS_PATH - 20) {
            snprintf(d, sizeof d, "%.*s", n, s);
            for (i = 0; i < 3; i++) {
                snprintf(name, sizeof name, "%.200s%s", program, exts[i]);
                fs_join(d, name, p);
                if (!access(p, F_OK)) {
                    snprintf(out, DS_PATH, "%s", p);
                    return 1;
                }
            }
        }
        s += end ? n + 1 : n;
    }
    return 0;
}

/* ---- folders and drives ---------------------------------------------------------- */
/* DJGPP's findfirst and findnext give long names where DOS has them
 * (Windows 9x, DOSLFN, DOSBox-X), and 8.3 names elsewhere; one call each
 * gives an entry's name, size, date and attributes. */
#define DOS_RDONLY 0x01
#define DOS_HIDDEN 0x02
#define DOS_SYSTEM 0x04
#define DOS_DIREC  0x10
#define DOS_ARCH   0x20

/* A DOS date and time as the C library's time. */
static long dos_time(unsigned short d, unsigned short t)
{
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = ((d >> 9) & 0x7F) + 80;
    tm.tm_mon = ((d >> 5) & 15) - 1;
    tm.tm_mday = d & 31;
    tm.tm_hour = t >> 11;
    tm.tm_min = (t >> 5) & 63;
    tm.tm_sec = (t & 31) * 2;
    tm.tm_isdst = -1;
    return (long)mktime(&tm);
}

/* Can the drive be read? Its free space, which DOS can't give for a
 * drive that doesn't exist or isn't ready (AX = FFFFh). */
static int drive_ok(int letter)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x36;
    r.h.dl = (unsigned char)(toupper(letter) - 'A' + 1);
    bios(0x21, &r);
    return r.x.ax != 0xFFFF;
}

/* A search stopped before its end: with long names, DOS keeps a handle
 * open for it until it is closed (AX=71A1h). */
static void find_close(struct ffblk *f)
{
    __dpmi_regs r;
    if (memcmp(f->lfn_magic, "LFN32", 6))
        return;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x71A1;
    r.x.bx = (unsigned short)f->lfn_handle;
    bios(0x21, &r);
}

int plat_dir(const char *dir, int (*each)(const Entry *e, void *ctx), void *ctx)
{
    char pat[DS_PATH];
    struct ffblk f;
    Entry e;
    if (strlen(dir) > DS_PATH - 5)
        return -1;
    fs_join(dir, "*.*", pat);
    /* An empty root has no . and .., so it finds nothing at all; that
     * is no error if the drive itself can be read. */
    if (findfirst(pat, &f, DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC | DOS_ARCH))
        return fs_is_root(dir) && drive_ok(dir[0]) ? 0 : -1;
    do {
        if (!strcmp(f.ff_name, ".") || !strcmp(f.ff_name, ".."))
            continue;
        memset(&e, 0, sizeof e);
        snprintf(e.name, sizeof e.name, "%s", f.ff_name);
        e.size = f.ff_fsize > (unsigned long)LONG_MAX ? LONG_MAX : (long)f.ff_fsize;
        e.mtime = dos_time(f.ff_fdate, f.ff_ftime);
        e.attr = (f.ff_attrib & DOS_DIREC ? FA_DIR : 0) | (f.ff_attrib & DOS_RDONLY ? FA_RDONLY : 0)
                 | (f.ff_attrib & DOS_HIDDEN ? FA_HIDDEN : 0) | (f.ff_attrib & DOS_SYSTEM ? FA_SYSTEM : 0);
        if (f.ff_attrib & DOS_DIREC)
            e.size = 0;
        if (each(&e, ctx)) {
            find_close(&f);
            return 0;
        }
    } while (!findnext(&f));
    return 0;
}

/* The drives DOS has: C: to Z: are those DOS lets DS make current (that
 * doesn't touch the disk); A: likewise, B: only when the BIOS says there
 * are two floppy drives, as on one DOS makes B: a second name for A: and
 * asks for a disk to be swapped. */
int plat_drives(char *letters)
{
    int n = 0, d, cur = getdisk(), eq = _farpeekw(_dos_ds, 0x410);
    int floppies = (eq & 1) ? ((eq >> 6) & 3) + 1 : 0;
    for (d = 0; d < 26; d++) {
        if (d == 1 && floppies < 2)
            continue;
        setdisk(d);
        if (getdisk() == d)
            letters[n++] = (char)('A' + d);
    }
    setdisk(cur);
    letters[n] = 0;
    return n;
}

/* A path as DJGPP's _fixpath makes it ("c:/djgpp/bin"), as DS keeps it
 * ("C:\DJGPP\BIN"). Without the flag, _fixpath gives 8.3 names in small
 * letters; with it, as they are on the disk, as findfirst does. */
static void fixed(const char *in, char *out)
{
    char buf[DS_PATH];                 /* _fixpath writes at most FILENAME_MAX, 260 */
    int keep = _crt0_startup_flags;
    size_t n;
    char *s;
    _crt0_startup_flags |= _CRT0_FLAG_PRESERVE_FILENAME_CASE;
    _fixpath(in, buf);
    _crt0_startup_flags = keep;
    snprintf(out, DS_PATH, "%s", buf);
    for (s = out; *s; s++)
        if (*s == '/')
            *s = '\\';
    if (out[0] && out[1] == ':')
        out[0] = (char)toupper((unsigned char)out[0]);
    n = strlen(out);
    if (n == 2 && out[1] == ':')
        strcat(out, "\\");
    while (n > 3 && out[n - 1] == '\\')
        out[--n] = 0;
}

void plat_cwd(char *out)
{
    fixed(".", out);
}

void plat_drive_dir(int letter, char *out)
{
    char in[4];
    in[0] = (char)letter;
    in[1] = ':';
    in[2] = '.';
    in[3] = 0;
    fixed(in, out);
}

/* ---- the file work's calls ------------------------------------------------------ */
/* One entry by its path: findfirst on the name itself. A root has no
 * entry of its own, so it is a folder if its drive can be read. DOS has
 * no links. */
int plat_stat(const char *path, Entry *e)
{
    struct ffblk f;
    memset(e, 0, sizeof *e);
    if (fs_is_root(path)) {
        e->attr = FA_DIR;
        return drive_ok(path[0]) ? 0 : -1;
    }
    if (strpbrk(path, "*?") || findfirst(path, &f, DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC | DOS_ARCH))
        return -1;
    find_close(&f);
    snprintf(e->name, sizeof e->name, "%s", f.ff_name);
    e->size = f.ff_attrib & DOS_DIREC ? 0 : f.ff_fsize > (unsigned long)LONG_MAX ? LONG_MAX : (long)f.ff_fsize;
    e->mtime = dos_time(f.ff_fdate, f.ff_ftime);
    e->attr = (f.ff_attrib & DOS_DIREC ? FA_DIR : 0) | (f.ff_attrib & DOS_RDONLY ? FA_RDONLY : 0)
              | (f.ff_attrib & DOS_HIDDEN ? FA_HIDDEN : 0) | (f.ff_attrib & DOS_SYSTEM ? FA_SYSTEM : 0);
    return 0;
}

/* DOS's read-only, hidden and system bits; the archive bit (and a
 * folder's) are kept as they are. */
int plat_set_attr(const char *path, int a)
{
    int now = _chmod(path, 0);
    if (now < 0)
        return -1;
    now &= ~(DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC);
    now |= (a & FA_RDONLY ? DOS_RDONLY : 0) | (a & FA_HIDDEN ? DOS_HIDDEN : 0) | (a & FA_SYSTEM ? DOS_SYSTEM : 0);
    return _chmod(path, 1, now) < 0 ? -1 : 0;
}

/* statfs asks DOS (with FAT32's call where there is one). */
long long plat_free(const char *path)
{
    struct statfs s;
    char root[4];
    snprintf(root, sizeof root, "%c:\\", path[0]);
    if (statfs(root, &s) || s.f_bsize <= 0)
        return -1;
    return (long long)s.f_bavail * s.f_bsize;
}

int plat_long_names(const char *path)
{
    return _use_lfn(path) != 0;
}

/* The drive's own name for a path: _truename_sfn follows SUBST and JOIN
 * and gives the short names, so "D:\MY PROJECTS" and "D:\MYPROJ~1" are
 * one. Only a path that exists has one. */
int plat_true_name(const char *path, char *out)
{
    char buf[FILENAME_MAX + 1];
    if (!_truename_sfn(path, buf) || strlen(buf) >= DS_PATH)
        return -1;
    memcpy(out, buf, strlen(buf) + 1);
    return 0;
}
