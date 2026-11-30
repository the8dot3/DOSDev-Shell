/* DS - SCRSIZE, for the smoke test in real DOS (from TK's tests/dos). */
/* SCRSIZE - prints the text screen's size, "screen 80x25", as the BIOS
 * says it: the real-DOS smoke test (dostest.sh) runs it after the
 * program, to see that DOS has its own screen back. */
#include <pc.h>
#include <stdio.h>

int main(void)
{
    printf("screen %dx%d\n", ScreenCols(), ScreenRows());
    return 0;
}
