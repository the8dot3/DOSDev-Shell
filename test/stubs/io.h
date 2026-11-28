/* Test stand-in: the parts of DJGPP's <io.h> (and <fcntl.h>'s _use_lfn) DS uses. */
int _chmod(const char *_path, int _func, ...);
char _use_lfn(const char *_path);
