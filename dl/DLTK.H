/* DLTK.H: the Learner in a program made with TK, the text toolkit.
 *
 * One call. dl_tk_learner(folder) puts the Learner over the program:
 * the lesson of `folder` if it has one, else the list of everything
 * there is to read (the folder's README and notes, and DOSDev's shelf
 * of tutorials, guides and manuals, found through DOSDEV_LEARN). It
 * returns when the reader leaves, with Esc or Alt+L. What was showing
 * is remembered: the next call opens where this one was left.
 *
 * To use it: compile DL.C and DLTK.C in with the program, and call
 * dl_tk_learner from a key (Alt+L, in DOSDev's programs) and from the
 * Help menu. The program must have called tk_init.
 *
 * zlib licence: see LICENSE. */
#ifndef DLTK_H
#define DLTK_H

/* `folder` is where the work is: the project's folder. NULL or "":
 * the shelf alone. */
void dl_tk_learner(const char *folder);

/* Lets go of what the Learner keeps (at the program's end; optional). */
void dl_tk_done(void);

#endif
