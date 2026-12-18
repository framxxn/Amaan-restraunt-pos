/* validation.h - safe keyboard input and data validation */
#ifndef VALIDATION_H
#define VALIDATION_H

#include <stddef.h>
#include <time.h>
#include "types.h"

extern void (*g_eof_hook)(void);

int  read_line(const char *prompt, char *buf, size_t cap);
int  read_int(const char *prompt, int lo, int hi);
Money read_money(const char *prompt, Money lo, Money hi);
int  confirm(const char *prompt);

int  is_safe_text(const char *s);
int  validate_name(const char *s);
int  validate_phone(const char *s);
int  validate_qty(int q);
int  parse_ll(const char *s, long long *out);
int  parse_money(const char *s, Money *out);
int  parse_date_ymd(const char *s, time_t *day_start_out);

#endif
