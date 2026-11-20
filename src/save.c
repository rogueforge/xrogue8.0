/*
 * save game and restore routines
 */

#include <curses.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include "rogue.h"
#include "mach_dep.h"
#ifdef PC7300
#include <sys/window.h>
extern struct uwdata wdata;
#endif

#if u370 || uts || i386
#define ENCREAD(b,n,fd) read(fd,b,n)
#define ENCWRITE(b,n,fd) write(fd,b,n)
#endif
#ifndef ENCREAD
#define ENCREAD encread
#define ENCWRITE encwrite
#endif

typedef struct stat STAT;

extern char version[], *strerror();
extern unsigned char encstr[];
/* extern bool _endwin; */

char *sbrk();

static STAT sbuf;

/*
 * ask where to save the game, and save it
 */
bool
save_it()
{
    register int savefd;
    register int c;
    char buf[LINELEN];

    /*
     * get file name
     */
    mpos = 0;
    if (file_name[0] != '\0')
    {
        msg("Save file (%s)? ", file_name);
        do
        {
            c = readchar(cw);
            if (c == ESC)
            {
                msg("");
                return(0);
            }
        } while (c != 'n' && c != 'N' && c != 'y' && c != 'Y');
        mpos = 0;
        if (c == 'y' || c == 'Y')
        {
            msg("File name: %s", file_name);
            goto gotfile;
        }
    }

    do
    {
        msg("File name: ");
        mpos = 0;
        buf[0] = '\0';
        if (get_str(buf, msgw) == QUIT)
        {
            msg("");
            return FALSE;
        }
        if (buf[0] == '~' && strlen(home) + strlen(buf) < LINELEN)
        {
            strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
            strcpy(buf, home);          /* a file in the home directory */
            strcat(buf, prbuf);
        }
        strcpy(file_name, buf);
gotfile:
        if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
            unlink(file_name);
        if ((savefd = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400)) < 0)
            msg(strerror(errno));    /* fake perror() */
    } while (savefd < 0);

    /*
     * write out encrpyted file (after a stat)
     */
    if (save_file(savefd) == FALSE) {
        msg("Cannot create save file.");
        unlink(file_name);
        return(FALSE);
    }
    else return(TRUE);
}

/*
 * end the game on a hangup or a terminate.  Only S saves a game.
 */

void
auto_save()
{
    register int savefd;
    register int i;

    for (i = 0; i < NSIG; i++)
        signal(i, SIG_IGN);
    if (rg_playing())           /* a file being played back is cut short */
        rg_refuse("Sorry, saved game was not played back.");
#ifdef notdef                   /* a hangup saved the game */
    if (file_name[0] != '\0'    && 
        pstats.s_hpt > 0        &&
#ifdef BSD
        (savefd = creat(file_name, 0600)) >= 0)
#else
        (savefd = open(file_name, O_WRONLY|O_CREAT|O_TRUNC, 0600)) >= 0)
#endif
        save_file(savefd);
#endif
    endwin();
#ifdef PC7300
    endhardwin();
#endif
    exit(1);
}

/*
 * write the saved game on the file
 */

bool
save_file(savefd)
register int savefd;
{
#ifdef notdef
    register unsigned long num_to_write, num_written;
#else
    register bool ok;
#endif

    wmove(cw, lines-1, 0);
    draw(cw);
    lseek(savefd, 0L, 0);
#ifdef notdef
    fstat(savefd, &sbuf);
    num_to_write = sbrk(0L) - version;
    num_written = ENCWRITE((char *)((long)version), num_to_write, savefd);
    close(savefd);
    if (num_to_write == num_written) return(TRUE);
    else return(FALSE);
#else
    ok = rg_save(savefd);
    return (close(savefd) == 0 && ok);
#endif
}

restore(file, envp)
register char *file;
char **envp;
{
    register int inf;
    extern char **environ;
    char buf[LINELEN];
#ifdef notdef
    char *newterm;                   /* For new terminal type */
    int oldcol, oldline;        /* Old number of columns and lines */
    char *brk();
#endif
    STAT sbuf2;

    if (strcmp(file, "-r") == 0)
        file = file_name;
    if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0 || fstat(inf, &sbuf2) < 0)
    {
        perror(file);
        return FALSE;
    }

    fflush(stdout);
    lseek(inf, 0L, 0);
    if (ENCREAD(buf, (long)(strlen(version) + 1), inf) != strlen(version) + 1
        || strcmp(buf, version) != 0)
    {
        printf("Sorry, saved game is out of date.\n");
        return FALSE;
    }

    fflush(stdout);
    lseek(inf, 0L, 0);
    if (!rg_load(inf, (long) sbuf2.st_size))
        return FALSE;
#ifdef notdef
    brk(version + sbuf2.st_size);
    /*
     * Added the following #ifdef to re-initialize the screen
     * on i386 system for playing saved games 10/30/90.
     */
#ifdef i386
    initscr();
    typeahead(-1);
#endif

    lseek(inf, 0L, 0);
    ENCREAD((char *)((long)version), (long)sbuf2.st_size, inf);

    /*
     * Get the lines and columns from the previous game
     */
    oldcol = cols;
    oldline = lines;

    /*
     * Set the new terminal and make sure we aren't going to a smaller screen.
     */
#if !USG5_2
    /* Set columns and lines to 0 so that setterm() will reset the values */
    COLS = 0;
    LINES = 0;

    if ((newterm = getenv("TERM")) == NULL ||
        setterm(newterm) == ERR) {
        printf("Bad or missing terminal type.\n");
        return FALSE;
    }
#endif
/* 
 * this code should work but does not because of curses bug 
 * curses fails to turn echo off
 */
#if 0  /* this is effectively commented out. */
    if ((newterm = getenv("TERM")) == NULL) {
        printf("Bad or missing terminal type.\n");
        return FALSE;
    }
    restartterm(newterm, 1, 0);
#endif
    if (COLS < oldcol || LINES < oldline) {
        printf("Cannot restart the game on a smaller screen.\n");
        return FALSE;
    }
/*
    cols = COLS;
    lines = LINES;
    if (cols > 85) cols = 85;
    if (lines > 24) lines = 24;
*/

    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */
    if (!wizard) {
        if (sbuf2.st_ino != sbuf.st_ino) {
            printf("Sorry, saved game is not in the same file.\n");
#ifdef i386
	endwin();  /* added because of initscr() above */
#endif
            return FALSE;
        }
#ifndef NOCHECKACCESS
        else if (sbuf2.st_ctime - sbuf.st_ctime > FUDGE_TIME) {
            printf("Sorry, file has been touched.\n");
#ifdef i386
	endwin();  /* added because of initscr() above */
#endif
            return FALSE;
        }
#endif
    }
#endif

    /*
     * defeat multiple restarting from the same place
     */
    if (!wizard && !rg_checking()) {
        if (sbuf2.st_nlink != 1 || (lstat(file, &sbuf) >= 0 &&
            (sbuf.st_mode & S_IFMT) == S_IFLNK)) {
            printf("Cannot restore from a linked file\n");
            return FALSE;
        }
#ifdef notdef
        else if (unlink(file) < 0) {
            printf("Cannot unlink file\n");
#ifdef i386
	endwin();  /* added because of initscr() above */
#endif
            return FALSE;
        }
#endif
    }

    environ = envp;
    if (file != file_name) {
        strncpy(file_name, file, MAXPATH - 1);
        file_name[MAXPATH - 1] = '\0';
    }
#ifdef notdef
    mpos = 0;
    setup();
    clearok(curscr, TRUE);
    touchwin(cw);
    msg("Welcome back!  --More-- ");
    wait_for(' ');
    playit();
    /*NOTREACHED*/
#else
    if (!rg_play(file_name, inf, sbuf2.st_mtime))
        return FALSE;
    if (super_wizard)           /* SUPER as the game started */
        setenv("SUPER", "YES", 1);
    else
        unsetenv("SUPER");
    return TRUE;
#endif
}

#define ENCWBSIZ        1024

/*
 * perform an encrypted write
 */

long
encwrite(start, size, outf)
register char *start;
register unsigned long size;
register int outf;
{
    register unsigned char *ep;
    register int i = 0;
    unsigned long num_written = 0;
    char buf[ENCWBSIZ];

    ep = encstr;

    while (size--)
    {
        buf[i++] = *start++ ^ *ep++;
        if (*ep == '\0')
           ep = encstr;

        if (i == ENCWBSIZ || size == 0) {
            if (write(outf, buf, (unsigned)i) < i) 
                 return(num_written);
            else {
                num_written += i;
                i = 0;
            }
        }
    }
    return(num_written);
}

#define ENCRBSIZ        (2^15)

/*
 * perform an encrypted read
 */

long
encread(start, size, inf)
register char *start;
register unsigned long size;
int inf;
{
    register unsigned char *ep;
    register int rd_siz;
    register long total_read;

    total_read = 0;
    while (total_read < size) {
        rd_siz = size-total_read > ENCRBSIZ ? ENCRBSIZ : size-total_read;
        if((rd_siz=read(inf,&start[total_read],rd_siz))==-1)
                return -1;              /* not the same as an empty file */
        if (rd_siz==0)
                break;
        total_read += rd_siz;
    }
    ep = encstr;

    size = total_read;
    while (size--)
    {
        *start++ ^= *ep++;
        if (*ep == '\0')
            ep = encstr;
    }
    return total_read;
}

