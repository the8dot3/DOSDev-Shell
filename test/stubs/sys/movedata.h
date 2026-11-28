/* Test stand-in: from DJGPP's <sys/movedata.h>. */
#include <stddef.h>
void dosmemput(const void *_buffer, size_t _length, unsigned long _offset);
void dosmemget(unsigned long _offset, size_t _length, void *_buffer);
