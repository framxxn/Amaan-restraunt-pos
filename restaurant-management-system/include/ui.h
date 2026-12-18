/* ui.h - terminal presentation helpers (colours, headings, tables, paging) */
#ifndef UI_H
#define UI_H

#include <stddef.h>
#include "types.h"

typedef enum { CL_RESET, CL_BOLD, CL_RED, CL_GREEN, CL_YELLOW, CL_BLUE, CL_MAGENTA, CL_CYAN, CL_DIM } Colour;
typedef void (*PageRender)(size_t from, size_t to, void *ctx);

const char *col(Colour c);
void ui_rule(char ch);
void ui_title(const char *title);
void ui_heading(const char *text);
void ui_ok(const char *fmt, ...);
void ui_err(const char *fmt, ...);
void ui_warn(const char *fmt, ...);
void ui_info(const char *fmt, ...);
void ui_pad(const char *s, int width);          /* left aligned */
void ui_money_col(Money m, int width);          /* right aligned */
void ui_bar(int len);
void ui_pause(void);
void ui_paginate(size_t total, size_t page_size, PageRender render, void *ctx);
Colour status_colour(OrderStatus s);

#endif
