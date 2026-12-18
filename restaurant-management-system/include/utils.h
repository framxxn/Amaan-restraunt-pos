/* utils.h - strings, money, time and file helpers */
#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <time.h>
#include "types.h"

extern int g_plain;   /* 1 = no ANSI colours, ASCII only */

void fatal(const char *msg);
void str_copy(char *dst, size_t cap, const char *src);
void str_trim(char *s);
void str_upper(char *s);
int  str_icmp(const char *a, const char *b);
int  str_icontains(const char *hay, const char *needle);
int  disp_width(const char *s);

const char *cur_symbol(void);
void fmt_money(Money m, char *buf, size_t cap);        /* Rs.1,234.50 */
void fmt_money_plain(Money m, char *buf, size_t cap);  /* 1234.50 (CSV) */
Money pct_of(Money amount, int pct);                   /* rounded half up */
Money bp_of(Money amount, int bp);                     /* basis points */

void fmt_datetime(time_t t, char *buf, size_t cap);
void fmt_date(time_t t, char *buf, size_t cap);
time_t day_start(time_t t);
time_t day_add(time_t day, int n);

int  make_dir(const char *path);
int  file_exists(const char *path);
unsigned long hash_string(const char *s);
const char *err_text(Err e);

#endif
