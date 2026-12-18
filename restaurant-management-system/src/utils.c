/* utils.c - string, money, date and file helpers */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#include <sys/types.h>
#define MKDIR(p) mkdir((p), 0755)
#endif

int g_plain = 0;

void fatal(const char *msg)
{
    fprintf(stderr, "Fatal error: %s\n", msg);
    exit(EXIT_FAILURE);
}

void str_copy(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

void str_trim(char *s)
{
    size_t len = strlen(s), start = 0;
    while (len > 0 && isspace((unsigned char)s[len - 1])) len--;
    while (start < len && isspace((unsigned char)s[start])) start++;
    memmove(s, s + start, len - start);
    s[len - start] = '\0';
}

void str_upper(char *s)
{
    for (; *s; s++) *s = (char)toupper((unsigned char)*s);
}

int str_icmp(const char *a, const char *b)
{
    while (*a && *b) {
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

int str_icontains(const char *hay, const char *needle)
{
    size_t nl = strlen(needle);
    if (nl == 0) return 1;
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < nl && hay[i] &&
               tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nl) return 1;
    }
    return 0;
}

/* Display width: UTF-8 continuation bytes do not take a screen column. */
int disp_width(const char *s)
{
    int w = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80) w++;
    return w;
}

const char *cur_symbol(void) { return g_plain ? "Rs." : "\xE2\x82\xB9"; }

static void group_digits(long long v, char *out, size_t cap)
{
    char tmp[32];
    int len = snprintf(tmp, sizeof tmp, "%lld", v);
    size_t o = 0;
    for (int i = 0; i < len && o + 2 < cap; i++) {
        if (i > 0 && (len - i) % 3 == 0) out[o++] = ',';
        out[o++] = tmp[i];
    }
    out[o] = '\0';
}

void fmt_money(Money m, char *buf, size_t cap)
{
    const char *neg = m < 0 ? "-" : "";
    long long a = m < 0 ? -m : m;
    char rupees[40];
    group_digits(a / 100, rupees, sizeof rupees);
    if (a % 100 == 0) snprintf(buf, cap, "%s%s%s", neg, cur_symbol(), rupees);
    else snprintf(buf, cap, "%s%s%s.%02lld", neg, cur_symbol(), rupees, a % 100);
}

void fmt_money_plain(Money m, char *buf, size_t cap)
{
    long long a = m < 0 ? -m : m;
    snprintf(buf, cap, "%s%lld.%02lld", m < 0 ? "-" : "", a / 100, a % 100);
}

Money pct_of(Money amount, int pct) { return (amount * pct + 50) / 100; }
Money bp_of(Money amount, int bp)   { return (amount * bp + 5000) / 10000; }

void fmt_datetime(time_t t, char *buf, size_t cap)
{
    struct tm *tmv = localtime(&t);
    if (!tmv || strftime(buf, cap, "%Y-%m-%d %H:%M", tmv) == 0) str_copy(buf, cap, "-");
}

void fmt_date(time_t t, char *buf, size_t cap)
{
    struct tm *tmv = localtime(&t);
    if (!tmv || strftime(buf, cap, "%Y-%m-%d", tmv) == 0) str_copy(buf, cap, "-");
}

time_t day_start(time_t t)
{
    struct tm tmv = *localtime(&t);
    tmv.tm_hour = tmv.tm_min = tmv.tm_sec = 0;
    tmv.tm_isdst = -1;
    return mktime(&tmv);
}

time_t day_add(time_t day, int n)
{
    struct tm tmv = *localtime(&day);
    tmv.tm_mday += n;
    tmv.tm_isdst = -1;
    return mktime(&tmv);
}

int make_dir(const char *path)
{
    if (MKDIR(path) == 0 || errno == EEXIST) return 0;
    return -1;
}

int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* djb2 hash, kept to 32 bits so it is the same on every platform. */
unsigned long hash_string(const char *s)
{
    unsigned long h = 5381UL;
    for (; *s; s++) h = ((h << 5) + h + (unsigned char)*s) & 0xFFFFFFFFUL;
    return h;
}

const char *err_text(Err e)
{
    switch (e) {
    case OK:            return "OK";
    case ERR_INVALID:   return "Invalid value or input";
    case ERR_NOT_FOUND: return "Record not found";
    case ERR_DUPLICATE: return "Duplicate record";
    case ERR_STOCK:     return "Insufficient stock";
    case ERR_STATE:     return "Not allowed in the current state";
    case ERR_DENIED:    return "Access denied for your role";
    case ERR_IO:        return "File error";
    case ERR_LIMIT:     return "Limit reached";
    case ERR_MEM:       return "Out of memory";
    case ERR_EXPIRED:   return "Expired or inactive";
    }
    return "Unknown error";
}
