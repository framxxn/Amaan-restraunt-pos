/* validation.c - safe input reading and data validation */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "validation.h"
#include "ui.h"
#include "utils.h"

void (*g_eof_hook)(void) = NULL;

/* Reads one line, removes control characters and replaces '|' (our file separator). */
int read_line(const char *prompt, char *buf, size_t cap)
{
    char tmp[512];
    if (prompt) { fputs(prompt, stdout); fflush(stdout); }
    if (!fgets(tmp, sizeof tmp, stdin)) {
        printf("\nInput closed - saving and exiting.\n");
        if (g_eof_hook) g_eof_hook();
        exit(0);
    }
    size_t n = strlen(tmp);
    if (n > 0 && tmp[n - 1] != '\n' && !feof(stdin)) {   /* line too long: discard the rest */
        int c;
        while ((c = getchar()) != '\n' && c != EOF) { }
    }
    for (size_t i = 0; tmp[i]; i++) {
        if (tmp[i] == '|') tmp[i] = '/';
        else if ((unsigned char)tmp[i] < 32) tmp[i] = ' ';
    }
    str_trim(tmp);
    str_copy(buf, cap, tmp);
    return 1;
}

int parse_ll(const char *s, long long *out)
{
    char *end;
    if (!s || !*s) return 0;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (errno != 0 || *end != '\0') return 0;
    *out = v;
    return 1;
}

int read_int(const char *prompt, int lo, int hi)
{
    char buf[64];
    for (;;) {
        read_line(prompt, buf, sizeof buf);
        long long v;
        if (parse_ll(buf, &v) && v >= lo && v <= hi) return (int)v;
        ui_err("Please enter a whole number between %d and %d.", lo, hi);
    }
}

int parse_money(const char *s, Money *out)
{
    long long rupees = 0, paise = 0;
    int digits = 0, frac = 0, seen_dot = 0;
    if (!s || !*s) return 0;
    for (; *s; s++) {
        if (isdigit((unsigned char)*s)) {
            if (seen_dot) {
                if (++frac > 2) return 0;
                paise = paise * 10 + (*s - '0');
            } else {
                if (++digits > 9) return 0;
                rupees = rupees * 10 + (*s - '0');
            }
        } else if (*s == '.' && !seen_dot) seen_dot = 1;
        else return 0;
    }
    if (digits == 0) return 0;
    if (frac == 1) paise *= 10;
    *out = rupees * 100 + paise;
    return 1;
}

Money read_money(const char *prompt, Money lo, Money hi)
{
    char buf[64];
    for (;;) {
        read_line(prompt, buf, sizeof buf);
        Money v;
        if (parse_money(buf, &v) && v >= lo && v <= hi) return v;
        char a[32], b[32];
        fmt_money_plain(lo, a, sizeof a);
        fmt_money_plain(hi, b, sizeof b);
        ui_err("Enter an amount in rupees (e.g. 120 or 99.50) between %s and %s.", a, b);
    }
}

int confirm(const char *prompt)
{
    char buf[16];
    for (;;) {
        printf("%s", prompt);
        read_line(" (y/n): ", buf, sizeof buf);
        if (buf[0] == 'y' || buf[0] == 'Y') return 1;
        if (buf[0] == 'n' || buf[0] == 'N') return 0;
        ui_err("Please answer y or n.");
    }
}

int is_safe_text(const char *s)
{
    for (; *s; s++)
        if ((unsigned char)*s < 32 || *s == '|') return 0;
    return 1;
}

int validate_name(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n >= NAME_LEN) return 0;
    return is_safe_text(s);
}

int validate_phone(const char *s)
{
    if (strlen(s) != 10) return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

int validate_qty(int q) { return q >= 1 && q <= MAX_QTY; }

/* Parses YYYY-MM-DD into the start of that day; rejects impossible dates (e.g. 2026-02-30). */
int parse_date_ymd(const char *s, time_t *out)
{
    int y, m, d;
    char extra;
    if (sscanf(s, "%d-%d-%d%c", &y, &m, &d, &extra) != 3) return 0;
    if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    struct tm t = {0};
    t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_isdst = -1;
    time_t r = mktime(&t);
    if (r == (time_t)-1 || t.tm_mday != d || t.tm_mon != m - 1) return 0;
    *out = r;
    return 1;
}
