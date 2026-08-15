#define _GNU_SOURCE

#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

#define DIM "\033[2;90m"
#define RST "\033[0m"
#define CLR_PROMPT "\033[A\033[2K\r"
#define CLR_LINE "\033[2K\033[A\r\033[2K"

static char *txt;
static size_t tlen, tcap;

static char *cur;
static size_t clen, ccap;

static struct termios old_tio;

static void die(const char *m)
{
    fprintf(stderr, "ww: %s\n", m);
    exit(1);
}

static void tty_cook(void)
{
    tcsetattr(0, TCSAFLUSH, &old_tio);
}

static void tty_raw(void)
{
    struct termios t;

    tcgetattr(0, &old_tio);
    t = old_tio;
    t.c_lflag &= ~(ICANON | ECHO | ISIG);
    t.c_iflag &= ~(IXON | IXOFF | ICRNL);
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    tcsetattr(0, TCSAFLUSH, &t);
    atexit(tty_cook);
}

static void out(const void *p, size_t n)
{
    const char *s = p;

    while (n) {
        size_t w = fwrite(s, 1, n, stdout);

        if (!w)
            die("write error");

        s += w;
        n -= w;
    }
}

static int ttyout(void)
{
    return isatty(1);
}

static int want_col(void)
{
    char *t;

    if (getenv("NO_COLOR"))
        return 0;

    t = getenv("TERM");
    if (t && !strcmp(t, "dumb"))
        return 0;

    return ttyout();
}

static void putnum(size_t n)
{
    if (want_col())
        printf(DIM "%6zu" RST "  ", n);
    else
        printf("%6zu  ", n);
}

static void tadd(const void *p, size_t n)
{
    if (tlen + n > tcap) {
        size_t nc = tcap ? tcap : 256;

        while (tlen + n > nc)
            nc *= 2;

        txt = realloc(txt, nc);
        if (!txt)
            die("out of memory");

        tcap = nc;
    }

    memcpy(txt + tlen, p, n);
    tlen += n;
}

static void cadd(const void *p, size_t n)
{
    if (clen + n > ccap) {
        size_t nc = ccap ? ccap : 64;

        while (clen + n > nc)
            nc *= 2;

        cur = realloc(cur, nc);
        if (!cur)
            die("out of memory");

        ccap = nc;
    }

    memcpy(cur + clen, p, n);
    clen += n;
}

static void copy_plain(FILE *f)
{
    char b[8192];
    size_t n;

    while ((n = fread(b, 1, sizeof b, f)) > 0)
        out(b, n);
}

static void copy_num(FILE *f)
{
    char *l1 = NULL, *l2 = NULL;
    size_t s1 = 0, s2 = 0, i;
    ssize_t a, b;

    a = getline(&l1, &s1, f);
    if (a < 0) {
        free(l1);
        return;
    }

    b = getline(&l2, &s2, f);
    if (b < 0) {
        out(l1, a);
        free(l1);
        free(l2);
        return;
    }

    putnum(1);
    out(l1, a);
    putnum(2);
    out(l2, b);

    i = 3;
    while ((b = getline(&l2, &s2, f)) >= 0) {
        putnum(i++);
        out(l2, b);
    }

    free(l1);
    free(l2);
}

static int show(const char *path, int force)
{
    FILE *f;
    int own = 0;

    if (!strcmp(path, "-")) {
        f = stdin;
    } else {
        f = fopen(path, "r");
        if (!f) {
            fprintf(stderr, "ww: %s: %s\n", path, strerror(errno));
            return -1;
        }
        own = 1;
    }

    if (force || ttyout())
        copy_num(f);
    else
        copy_plain(f);

    fflush(stdout);

    if (own && fclose(f)) {
        fprintf(stderr, "ww: %s: %s\n", path, strerror(errno));
        return -1;
    }

    return 0;
}

static size_t load(const char *path)
{
    FILE *f;
    char b[8192];
    size_t n, i, lines = 0;

    f = fopen(path, "rb");
    if (!f)
        return 0;

    while ((n = fread(b, 1, sizeof b, f)) > 0) {
        tadd(b, n);

        for (i = 0; i < n; i++)
            if (b[i] == '\n')
                lines++;
    }

    fclose(f);

    if (tlen && txt[tlen - 1] != '\n')
        lines++;

    return lines;
}

static void show_txt(void)
{
    size_t i, st = 0, ln = 1;

    for (i = 0; i < tlen; i++) {
        if (txt[i] == '\n') {
            putnum(ln++);
            out(txt + st, i - st + 1);
            st = i + 1;
        }
    }

    if (st < tlen) {
        putnum(ln);
        out(txt + st, tlen - st);
    }
}

static int pop_line(int *nl)
{
    size_t end, st;

    if (!tlen)
        return -1;

    *nl = txt[tlen - 1] == '\n';
    end = *nl ? tlen - 1 : tlen;
    st = end;

    while (st && txt[st - 1] != '\n')
        st--;

    clen = 0;
    cadd(txt + st, end - st);
    tlen = st;

    return 0;
}

static int save(const char *path, int cur_nl)
{
    FILE *f = fopen(path, "wb");

    if (!f) {
        fprintf(stderr, "ww: %s: %s\n", path, strerror(errno));
        return -1;
    }

    if (tlen)
        fwrite(txt, 1, tlen, f);

    if (clen) {
        if (tlen && txt[tlen - 1] != '\n')
            fputc('\n', f);

        fwrite(cur, 1, clen, f);

        if (cur_nl)
            fputc('\n', f);
    }

    if (fflush(f) || ferror(f) || fclose(f)) {
        fprintf(stderr, "ww: %s: %s\n", path, strerror(errno));
        return -1;
    }

    return 0;
}

static int getkey(void)
{
    unsigned char c;

    if (read(0, &c, 1) != 1)
        return -1;

    return c;
}

static int edit(const char *path)
{
    size_t next, lines;
    int c, mod = 0, cur_nl = 0, on = 0, prompt = isatty(2);

    if (!ttyout() || !isatty(0)) {
        fprintf(stderr, "ww: need a terminal\n");
        return -1;
    }

    lines = load(path);

    show_txt();
    fflush(stdout);

    if (tlen && txt[tlen - 1] != '\n') {
        out("\n", 1);
        fflush(stdout);
    }

    fprintf(stderr, "ctrl+w write, ctrl+s save, ctrl+q quit\n");

    tty_raw();
    next = lines + 1;

    for (;;) {
        c = getkey();
        if (c < 0)
            break;

        if (!on) {
            if (c == 0x17) {
                on = 1;

                if (prompt) {
                    out(CLR_PROMPT, sizeof(CLR_PROMPT) - 1);
                    prompt = 0;
                }

                putnum(next);
                fflush(stdout);
            } else if (c == 0x11 || c == 0x03) {
                break;
            }

            continue;
        }

        if (c == 0x13) {
            if (mod || clen)
                return save(path, cur_nl);
            return 0;
        }

        if (c == 0x11 || c == 0x03)
            break;

        if (c == '\r' || c == '\n') {
            if (tlen && txt[tlen - 1] != '\n')
                tadd("\n", 1);

            tadd(cur, clen);
            tadd("\n", 1);

            clen = 0;
            cur_nl = 0;
            mod = 1;
            next++;

            out("\n", 1);
            putnum(next);
            fflush(stdout);
            continue;
        }

        if (c == 127 || c == 8) {
            if (clen) {
                clen--;
                out("\b \b", 3);
                fflush(stdout);
                continue;
            }

            if (!tlen)
                continue;

            pop_line(&cur_nl);
            next--;
            mod = 1;

            out(CLR_LINE, sizeof(CLR_LINE) - 1);
            putnum(next);
            out(cur, clen);
            fflush(stdout);
            continue;
        }

        if (c >= 32 || c == '\t') {
            char ch = c;

            cadd(&ch, 1);
            out(&ch, 1);
            fflush(stdout);
        }
    }

    return 0;
}

int main(int argc, char **argv)
{
    int o, force = 0, wm = 0, st = 0;

    while ((o = getopt(argc, argv, "ewh")) != -1) {
        if (o == 'e')
            force = 1;
        else if (o == 'w')
            wm = 1;
        else if (o == 'h') {
            printf("usage: ww [-e] [-w] [file...]\n"
                   "  -e  number lines even when redirected\n"
                   "  -w  append/edit mode\n");
            return 0;
        } else {
            return 1;
        }
    }

    if (wm) {
        if (argc - optind != 1 || !strcmp(argv[optind], "-")) {
            fprintf(stderr, "ww: -w needs one file\n");
            return 1;
        }

        return edit(argv[optind]) ? 1 : 0;
    }

    if (optind == argc)
        return show("-", force) ? 1 : 0;

    for (; optind < argc; optind++)
        if (show(argv[optind], force))
            st = 1;

    return st;
}