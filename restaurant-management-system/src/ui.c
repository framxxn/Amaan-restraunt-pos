/* ui.c - colours, headings, tables and pagination */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "utils.h"
#include "validation.h"

#define WIDTH 50

const char *col(Colour c)
{
    static const char *codes[] = {
        "\033[0m", "\033[1m", "\033[31m", "\033[32m", "\033[33m",
        "\033[34m", "\033[35m", "\033[36m", "\033[2m"
    };
    return g_plain ? "" : codes[c];
}

void ui_rule(char ch)
{
    for (int i = 0; i < WIDTH; i++) putchar(ch);
    putchar('\n');
}

static void centered(const char *text)
{
    int w = disp_width(text), pad = (WIDTH - w) / 2;
    if (pad < 0) pad = 0;
    printf("%*s%s\n", pad, "", text);
}

void ui_title(const char *title)
{
    printf("\n%s", col(CL_CYAN));
    ui_rule('=');
    printf("%s", col(CL_BOLD));
    centered(title);
    printf("%s%s", col(CL_RESET), col(CL_CYAN));
    ui_rule('=');
    printf("%s", col(CL_RESET));
}

void ui_heading(const char *text)
{
    printf("\n%s", col(CL_BOLD));
    ui_rule('-');
    centered(text);
    ui_rule('-');
    printf("%s", col(CL_RESET));
}

static void tagged(const char *colour, const char *tag, const char *fmt, va_list ap)
{
    printf("%s[%s]%s ", colour, tag, col(CL_RESET));
    vprintf(fmt, ap);
    putchar('\n');
}

void ui_ok(const char *fmt, ...)   { va_list ap; va_start(ap, fmt); tagged(col(CL_GREEN),  " OK  ", fmt, ap); va_end(ap); }
void ui_err(const char *fmt, ...)  { va_list ap; va_start(ap, fmt); tagged(col(CL_RED),    "ERROR", fmt, ap); va_end(ap); }
void ui_warn(const char *fmt, ...) { va_list ap; va_start(ap, fmt); tagged(col(CL_YELLOW), "WARN ", fmt, ap); va_end(ap); }
void ui_info(const char *fmt, ...) { va_list ap; va_start(ap, fmt); tagged(col(CL_BLUE),   "INFO ", fmt, ap); va_end(ap); }

void ui_pad(const char *s, int width)
{
    int w = disp_width(s);
    fputs(s, stdout);
    for (; w < width; w++) putchar(' ');
}

void ui_money_col(Money m, int width)
{
    char buf[48];
    fmt_money(m, buf, sizeof buf);
    for (int w = disp_width(buf); w < width; w++) putchar(' ');
    fputs(buf, stdout);
}

void ui_bar(int len)
{
    for (int i = 0; i < len; i++) fputs(g_plain ? "#" : "\xE2\x96\x88", stdout);
}

void ui_pause(void)
{
    char tmp[16];
    read_line("\nPress Enter to continue...", tmp, sizeof tmp);
}

void ui_paginate(size_t total, size_t page_size, PageRender render, void *ctx)
{
    size_t pages = total ? (total + page_size - 1) / page_size : 1, page = 0;
    for (;;) {
        size_t from = page * page_size, to = from + page_size;
        if (to > total) to = total;
        render(from, to, ctx);
        if (pages <= 1) return;
        printf("%sPage %zu of %zu  (%zu records)%s\n", col(CL_DIM), page + 1, pages, total, col(CL_RESET));
        char in[16];
        read_line("[n]ext  [p]revious  [q]uit list: ", in, sizeof in);
        if (in[0] == 'n' || in[0] == 'N') { if (page + 1 < pages) page++; else ui_warn("Already on the last page."); }
        else if (in[0] == 'p' || in[0] == 'P') { if (page > 0) page--; else ui_warn("Already on the first page."); }
        else return;
    }
}

Colour status_colour(OrderStatus s)
{
    switch (s) {
    case ST_CREATED:   return CL_DIM;
    case ST_CONFIRMED: return CL_BLUE;
    case ST_PREPARING: return CL_YELLOW;
    case ST_READY:     return CL_MAGENTA;
    case ST_SERVED:    return CL_CYAN;
    case ST_COMPLETED: return CL_GREEN;
    case ST_CANCELLED: return CL_RED;
    default:           return CL_RESET;
    }
}
