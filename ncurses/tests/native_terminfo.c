/* Native lookup and formatting witness, no actual terminal drawing/input. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <curses.h>
#include <term.h>
#include <termcap.h>

#define TERM_NAME "dunit-pb-fixture"
#define OWN_SINK "/tmp/ncurses-native-private-sink"
static char captured[64];
static size_t used;
static int fail(const char *msg) {
    fprintf(stderr,"[NCURSES-NATIVE] FAIL %s errno=%d\n",msg,errno); return 0;
}
static int equal_string(const char *value,const char *expected) {
    return value && value!=(char *)-1 && !strcmp(value,expected);
}
static int capture_char(int ch) {
    if(used+1>=sizeof(captured) || ch<32 || ch>126) return ERR;
    captured[used++]=(char)ch; captured[used]=0; return ch;
}
static int ordinary(int fd) {
    int status=0;
    char *cup,*fg;
    TERMINAL *term=NULL;
    /* This fixture is the only compiled-in upstream fallback; no TERM/TERMINFO
       environment override, file database, terminal size ioctl or real TTY. */
    use_env(FALSE); use_tioctl(FALSE);
    if(setupterm(TERM_NAME,fd,&status)!=OK || status!=1 || !cur_term) return fail("setupterm private entry");
    term=cur_term;
    if(tigetflag("am")!=1 || tigetnum("cols")!=79 || tigetnum("lines")!=21 || tigetnum("colors")!=8 || tigetnum("pairs")!=64 || !equal_string(tigetstr("clear"),"clear-token") || !equal_string(tigetstr("bold"),"bold-token")) { fail("terminfo exact fields"); goto bad; }
    cup=tigetstr("cup"); fg=tigetstr("setaf");
    if(!equal_string(cup,"R%i%p1%02dC%p2%02d") || !equal_string(fg,"F%p1%d") ||
       !equal_string(tparm(cup,3L,6L,0L,0L,0L,0L,0L,0L,0L),"R04C07") ||
       !equal_string(tparm(fg,5L,0L,0L,0L,0L,0L,0L,0L,0L),"F5")) { fail("terminfo formatting"); goto bad; }
    used=0; captured[0]=0;
    if(tputs(tparm(cup,3L,6L,0L,0L,0L,0L,0L,0L,0L),1,capture_char)!=OK || strcmp(captured,"R04C07") || used!=6) { fail("tputs callback capture"); goto bad; }
    if(del_curterm(term)!=OK) return fail("release terminfo handle");
    printf("[NCURSES-NATIVE] terminfo am=1 cols=79 lines=21 colors=8 pairs=64 plain tokens and tparm/tputs R04C07/F5 exact PASS\n");
    return 1;
bad:
    del_curterm(term); return 0;
}
static int compat(void) {
    char entry[2048], area[128], *next=area;
    memset(entry,0,sizeof(entry));
    use_env(FALSE); use_tioctl(FALSE);
    if(tgetent(entry,TERM_NAME)!=1 || !cur_term) return fail("termcap API lookup private built-in entry");
    TERMINAL *term=cur_term;
    if(tgetflag("am")!=1 || tgetnum("co")!=79 || tgetnum("li")!=21) { fail("termcap exact fields"); goto bad; }
    char *clear=tgetstr("cl",&next), *move=tgetstr("cm",&next);
    if(!equal_string(clear,"clear-token") || !equal_string(move,"R%i%p1%02dC%p2%02d") ||
       !equal_string(tgoto(move,6,3),"R04C07")) { fail("termcap formatting"); goto bad; }
    if(next!=area+strlen(clear)+1+strlen(move)+1) { fail("termcap caller area advance"); goto bad; }
    if(del_curterm(term)!=OK) return fail("release termcap handle");
    printf("[NCURSES-NATIVE] termcap API am/co/li/cl/cm/tgoto R04C07 and caller area exact PASS\n");
    return 1;
bad:
    del_curterm(term); return 0;
}
int main(void) {
    const char *version=curses_version();
    if(strcmp(NCURSES_VERSION,"6.6") || !version || !strstr(version,"6.6")) { fail("version"); return 1; }
    printf("[NCURSES-NATIVE] version=%s\n",version);
    int fd=open(OWN_SINK,O_CREAT|O_EXCL|O_RDWR,0600);
    if(fd<0) { fail("exclusive own sink"); return 1; }
    int ok=ordinary(fd) && compat();
    struct stat st;
    if(fstat(fd,&st)!=0 || st.st_size!=0) ok=fail("own sink remains empty");
    if(close(fd)!=0) ok=fail("close sink");
    if(unlink(OWN_SINK)!=0) ok=fail("remove sink");
    if(!ok) return 1;
    printf("[NCURSES-NATIVE] ordinary generated lookup/format witness PASS; private sink empty, no terminal output\n");
    return 0;
}
