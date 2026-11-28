/* Test stand-in: the parts of DJGPP's <dir.h> DS uses. */
struct ffblk {
  char lfn_magic[6];
  short lfn_handle;
  unsigned short lfn_ctime, lfn_cdate, lfn_atime, lfn_adate;
  char _ff_reserved[5];
  unsigned char ff_attrib;
  unsigned short ff_ftime;
  unsigned short ff_fdate;
  unsigned long ff_fsize;
  char ff_name[260];
} __attribute__((packed));
#define FA_RDONLY 1
#define FA_HIDDEN 2
#define FA_SYSTEM 4
#define FA_LABEL  8
#define FA_DIREC  16
#define FA_ARCH   32
int findfirst(const char *_pathname, struct ffblk *_ffblk, int _attrib);
int findnext(struct ffblk *_ffblk);
int getdisk(void);
int setdisk(int _drive);
