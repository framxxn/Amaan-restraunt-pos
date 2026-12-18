/* reports.c - TXT and CSV exports built from real records */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reports.h"
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "billing.h"
#include "customer.h"
#include "inventory.h"
#include "menu.h"
#include "order.h"
#include "search.h"
#include "ui.h"
#include "validation.h"

char g_report_dir[128] = "reports";

const char *report_names[REPORT_COUNT] = {
    "Daily sales", "Weekly sales", "Monthly sales", "Order history", "Customer purchase history",
    "Most popular food items", "Inventory consumption", "Low-stock items", "Payment summary", "Discount summary"
};
static const char *file_names[REPORT_COUNT] = {
    "daily_sales", "weekly_sales", "monthly_sales", "order_history", "customer_history",
    "popular_items", "inventory_consumption", "low_stock", "payment_summary", "discount_summary"
};

typedef struct { FILE *f; int csv; int n; int w[10]; } Rep;

static void csv_cell(FILE *f, const char *s)
{
    int quote = strpbrk(s, ",\"\n") != NULL;
    if (s[0] == '=' || s[0] == '+' || s[0] == '@') fputc('\'', f);    /* stop spreadsheet formula injection */
    if (quote) fputc('"', f);
    for (; *s; s++) { if (*s == '"') fputc('"', f); fputc(*s, f); }
    if (quote) fputc('"', f);
}

static void rep_row(Rep *r, const char **cells)
{
    for (int i = 0; i < r->n; i++) {
        if (r->csv) { if (i) fputc(',', r->f); csv_cell(r->f, cells[i]); }
        else fprintf(r->f, "%-*.*s ", r->w[i], r->w[i], cells[i]);
    }
    fputc('\n', r->f);
}

static void rep_begin(Rep *r, FILE *f, int csv, const char *title, int n, const char **heads, const int *w)
{
    r->f = f; r->csv = csv; r->n = n;
    for (int i = 0; i < n; i++) r->w[i] = w[i];
    if (!csv) {
        char t[24];
        fmt_datetime(time(NULL), t, sizeof t);
        fprintf(f, "%s - %s\nGenerated: %s\n\n", app.settings.restaurant, title, t);
    }
    rep_row(r, heads);
    if (!csv) { for (int i = 0; i < n; i++) for (int k = 0; k <= w[i]; k++) fputc('-', f); fputc('\n', f); }
}

static void money_cell(const Rep *r, Money m, char *buf, size_t cap)
{
    if (r->csv) fmt_money_plain(m, buf, cap); else fmt_money(m, buf, cap);
}

static void sales_by_day(FILE *f, int csv, const char *title, time_t first_day, int days)
{
    const char *h[] = { "Date", "Paid orders", "Gross", "Discounts", "GST", "Total collected" };
    int w[] = { 11, 11, 14, 14, 12, 16 };
    Rep r;
    rep_begin(&r, f, csv, title, 6, h, w);
    Money tg = 0, td = 0, tt = 0, tc = 0;
    int to = 0;
    for (int d = 0; d < days; d++) {
        time_t a = day_add(first_day, d), b = day_add(a, 1);
        Money g = 0, di = 0, t = 0, c = 0;
        int cnt = 0;
        for (size_t i = 0; i < app.payments.n; i++) {
            const Payment *p = &app.payments.v[i];
            if (p->status != PAYST_PAID || p->time < a || p->time >= b) continue;
            g += p->subtotal; di += p->discount; t += p->tax; c += p->amount; cnt++;
        }
        char c0[16], c1[16], c2[32], c3[32], c4[32], c5[32];
        fmt_date(a, c0, sizeof c0); snprintf(c1, sizeof c1, "%d", cnt);
        money_cell(&r, g, c2, sizeof c2); money_cell(&r, di, c3, sizeof c3);
        money_cell(&r, t, c4, sizeof c4); money_cell(&r, c, c5, sizeof c5);
        const char *cells[] = { c0, c1, c2, c3, c4, c5 };
        rep_row(&r, cells);
        tg += g; td += di; tt += t; tc += c; to += cnt;
    }
    char c1[16], c2[32], c3[32], c4[32], c5[32];
    snprintf(c1, sizeof c1, "%d", to);
    money_cell(&r, tg, c2, sizeof c2); money_cell(&r, td, c3, sizeof c3);
    money_cell(&r, tt, c4, sizeof c4); money_cell(&r, tc, c5, sizeof c5);
    const char *tot[] = { "TOTAL", c1, c2, c3, c4, c5 };
    rep_row(&r, tot);
}

static void rpt_daily(FILE *f, int csv)
{
    const char *h[] = { "Time", "Receipt", "Order", "Method", "Subtotal", "Discount", "GST", "Total", "Status" };
    int w[] = { 6, 18, 8, 7, 12, 12, 10, 12, 9 };
    Rep r;
    rep_begin(&r, f, csv, "Daily sales report", 9, h, w);
    time_t today = day_start(time(NULL)), tomorrow = day_add(today, 1);
    Money total = 0;
    for (size_t i = 0; i < app.payments.n; i++) {
        const Payment *p = &app.payments.v[i];
        if (p->time < today || p->time >= tomorrow) continue;
        char t[24], o[16], s[32], d[32], g[32], a[32];
        struct tm *tmv = localtime(&p->time);
        if (!tmv || strftime(t, sizeof t, "%H:%M", tmv) == 0) str_copy(t, sizeof t, "-");
        snprintf(o, sizeof o, "ORD%d", p->order_id);
        money_cell(&r, p->subtotal, s, sizeof s); money_cell(&r, p->discount, d, sizeof d);
        money_cell(&r, p->tax, g, sizeof g); money_cell(&r, p->amount, a, sizeof a);
        const char *cells[] = { t, p->receipt_id, o, method_name(p->method), s, d, g, a, p->status == PAYST_PAID ? "PAID" : "REFUNDED" };
        rep_row(&r, cells);
        if (p->status == PAYST_PAID) total += p->amount;
    }
    char tt[32];
    money_cell(&r, total, tt, sizeof tt);
    const char *cells[] = { "TOTAL", "", "", "", "", "", "", tt, "" };
    rep_row(&r, cells);
}

static void rpt_orders(FILE *f, int csv, const Customer *only)
{
    const char *h[] = { "Order", "Date", "Type", "Table", "Customer", "Items", "Total", "Status", "Paid" };
    int w[] = { 8, 16, 9, 6, 16, 6, 12, 10, 5 };
    Rep r;
    rep_begin(&r, f, csv, only ? "Customer purchase history" : "Order history", 9, h, w);
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (only && o->customer_id != only->id) continue;
        char id[16], dt[24], tb[8], it[8], tot[32];
        snprintf(id, sizeof id, "ORD%d", o->id);
        fmt_datetime(o->created, dt, sizeof dt);
        if (o->table_id) snprintf(tb, sizeof tb, "%d", o->table_id); else str_copy(tb, sizeof tb, "-");
        snprintf(it, sizeof it, "%d", order_item_count(o));
        money_cell(&r, o->billed ? o->total : order_subtotal(o), tot, sizeof tot);
        const Customer *c = o->customer_id ? customer_find(o->customer_id) : NULL;
        const char *cells[] = { id, dt, order_type_name(o->type), tb, c ? c->name : "Walk-in", it, tot,
                                status_name(o->status), o->paid ? "Yes" : "No" };
        rep_row(&r, cells);
    }
}

static void rpt_popular(FILE *f, int csv)
{
    const char *h[] = { "Rank", "Item", "Category", "Units sold", "Revenue" };
    int w[] = { 5, 24, 18, 11, 14 };
    Rep r;
    rep_begin(&r, f, csv, "Most popular food items", 5, h, w);
    SalesRow *rows;
    size_t n = analytics_item_sales(&rows);
    void **p = malloc((n + 1) * sizeof *p);
    if (!p) fatal("out of memory");
    for (size_t i = 0; i < n; i++) p[i] = &rows[i];
    insertion_sort(p, n, cmp_sales_qty_desc);
    for (size_t i = 0; i < n; i++) {
        const SalesRow *s = p[i];
        char rk[32], q[32], rv[32];
        snprintf(rk, sizeof rk, "%zu", i + 1); snprintf(q, sizeof q, "%lld", s->qty);
        money_cell(&r, s->revenue, rv, sizeof rv);
        const char *cells[] = { rk, s->name, category_name(s->category), q, rv };
        rep_row(&r, cells);
    }
    free(p); free(rows);
}

static void rpt_consumption(FILE *f, int csv)
{
    const char *h[] = { "Ingredient", "Unit", "Consumed", "Restored", "Net used", "In stock" };
    int w[] = { 22, 5, 11, 11, 11, 11 };
    Rep r;
    rep_begin(&r, f, csv, "Inventory consumption", 6, h, w);
    for (size_t g = 0; g < app.ingredients.n; g++) {
        const Ingredient *ing = &app.ingredients.v[g];
        long long used = 0, back = 0;
        for (size_t m = 0; m < app.moves.n; m++) {
            const StockMove *mv = &app.moves.v[m];
            if (mv->ing_id != ing->id) continue;
            if (strcmp(mv->reason, "ORDER") == 0) used += -mv->delta;
            else if (strcmp(mv->reason, "RESTORE") == 0) back += mv->delta;
        }
        char a[24], b[24], c[24], d[24];
        snprintf(a, sizeof a, "%lld", used); snprintf(b, sizeof b, "%lld", back);
        snprintf(c, sizeof c, "%lld", used - back); snprintf(d, sizeof d, "%lld", ing->qty);
        const char *cells[] = { ing->name, ing->unit, a, b, c, d };
        rep_row(&r, cells);
    }
}

static void rpt_low(FILE *f, int csv)
{
    const char *h[] = { "Ingredient", "Unit", "In stock", "Minimum", "Shortfall", "Supplier" };
    int w[] = { 22, 5, 10, 10, 10, 20 };
    Rep r;
    rep_begin(&r, f, csv, "Low-stock items", 6, h, w);
    for (size_t g = 0; g < app.ingredients.n; g++) {
        const Ingredient *ing = &app.ingredients.v[g];
        if (!inventory_is_low(ing)) continue;
        char a[24], b[24], c[24];
        snprintf(a, sizeof a, "%lld", ing->qty); snprintf(b, sizeof b, "%lld", ing->min_level);
        snprintf(c, sizeof c, "%lld", ing->min_level - ing->qty);
        const char *cells[] = { ing->name, ing->unit, a, b, c, ing->supplier };
        rep_row(&r, cells);
    }
}

static void rpt_payments(FILE *f, int csv)
{
    const char *h[] = { "Method", "Paid count", "Paid amount", "Refunded count", "Refunded amount" };
    int w[] = { 8, 11, 16, 15, 16 };
    Rep r;
    rep_begin(&r, f, csv, "Payment summary", 5, h, w);
    Money tp = 0, tr = 0;
    int cp = 0, cr = 0;
    for (int m = PAY_CASH; m <= PAY_CARD; m++) {
        Money pa = 0, ra = 0;
        int pc = 0, rc = 0;
        for (size_t i = 0; i < app.payments.n; i++) {
            const Payment *p = &app.payments.v[i];
            if ((int)p->method != m) continue;
            if (p->status == PAYST_PAID) { pa += p->amount; pc++; } else { ra += p->amount; rc++; }
        }
        char a[16], b[32], c[16], d[32];
        snprintf(a, sizeof a, "%d", pc); money_cell(&r, pa, b, sizeof b);
        snprintf(c, sizeof c, "%d", rc); money_cell(&r, ra, d, sizeof d);
        const char *cells[] = { method_name((PayMethod)m), a, b, c, d };
        rep_row(&r, cells);
        tp += pa; tr += ra; cp += pc; cr += rc;
    }
    char a[16], b[32], c[16], d[32];
    snprintf(a, sizeof a, "%d", cp); money_cell(&r, tp, b, sizeof b);
    snprintf(c, sizeof c, "%d", cr); money_cell(&r, tr, d, sizeof d);
    const char *cells[] = { "TOTAL", a, b, c, d };
    rep_row(&r, cells);
}

static void rpt_discounts(FILE *f, int csv)
{
    const char *h[] = { "Receipt", "Order", "Coupon", "Subtotal", "Discount", "Percent" };
    int w[] = { 18, 8, 12, 14, 14, 8 };
    Rep r;
    rep_begin(&r, f, csv, "Discount summary", 6, h, w);
    Money td = 0;
    for (size_t i = 0; i < app.payments.n; i++) {
        const Payment *p = &app.payments.v[i];
        if (p->status != PAYST_PAID || p->discount == 0) continue;
        const Order *o = order_find(p->order_id);
        char oid[16], s[32], d[32], pc[16];
        snprintf(oid, sizeof oid, "ORD%d", p->order_id);
        money_cell(&r, p->subtotal, s, sizeof s); money_cell(&r, p->discount, d, sizeof d);
        snprintf(pc, sizeof pc, "%lld%%", p->subtotal ? (p->discount * 100 + p->subtotal / 2) / p->subtotal : 0);
        const char *cells[] = { p->receipt_id, oid, o && o->coupon[0] ? o->coupon : "-", s, d, pc };
        rep_row(&r, cells);
        td += p->discount;
    }
    char d[32];
    money_cell(&r, td, d, sizeof d);
    const char *cells[] = { "TOTAL", "", "", "", d, "" };
    rep_row(&r, cells);
}

Err report_generate(int index, int csv, int arg, char *path, size_t cap)
{
    if (index < 0 || index >= REPORT_COUNT) return ERR_INVALID;
    const Customer *cust = NULL;
    if (index == 4 && !(cust = customer_find(arg))) return ERR_NOT_FOUND;
    if (make_dir(g_report_dir) != 0) return ERR_IO;
    char stamp[24] = "";
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    if (tmv) strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", tmv);
    if (index == 4) snprintf(path, cap, "%s/%s_%d_%s.%s", g_report_dir, file_names[index], arg, stamp, csv ? "csv" : "txt");
    else snprintf(path, cap, "%s/%s_%s.%s", g_report_dir, file_names[index], stamp, csv ? "csv" : "txt");
    FILE *f = fopen(path, "w");
    if (!f) return ERR_IO;
    int old = g_plain;
    g_plain = 1;                 /* files use "Rs." rather than the rupee sign */
    time_t today = day_start(now);
    struct tm mt = *localtime(&today);
    mt.tm_mday = 1; mt.tm_isdst = -1;
    time_t month_start = mktime(&mt);
    int month_days = (int)((day_add(today, 1) - month_start) / 86400 + 0.5);
    switch (index) {
    case 0: rpt_daily(f, csv); break;
    case 1: sales_by_day(f, csv, "Weekly sales report (last 7 days)", day_add(today, -6), 7); break;
    case 2: sales_by_day(f, csv, "Monthly sales report (month to date)", month_start, month_days); break;
    case 3: rpt_orders(f, csv, NULL); break;
    case 4: rpt_orders(f, csv, cust); break;
    case 5: rpt_popular(f, csv); break;
    case 6: rpt_consumption(f, csv); break;
    case 7: rpt_low(f, csv); break;
    case 8: rpt_payments(f, csv); break;
    default: rpt_discounts(f, csv); break;
    }
    g_plain = old;
    if (ferror(f)) { fclose(f); return ERR_IO; }
    if (fclose(f) != 0) return ERR_IO;
    return OK;
}

static void show_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[512];
    printf("\n");
    while (fgets(line, sizeof line, f)) fputs(line, stdout);
    fclose(f);
}

void reports_ui(void)
{
    if (!auth_allowed(PERM_REPORTS)) return;
    for (;;) {
        ui_heading("REPORTS AND EXPORTS");
        for (int i = 0; i < REPORT_COUNT; i++) printf("%2d. %s\n", i + 1, report_names[i]);
        printf(" 0. Back\n");
        int c = read_int("Choose a report: ", 0, REPORT_COUNT);
        if (c == 0) return;
        int arg = 0;
        if (c == 5) {
            char ph[32];
            read_line("Customer phone number: ", ph, sizeof ph);
            const Customer *cu = customer_find_phone(ph);
            if (!cu) { ui_err("Customer not found."); continue; }
            arg = cu->id;
        }
        int csv = read_int("Format: 1 = CSV, 2 = TXT: ", 1, 2) == 1;
        char path[300];
        Err e = report_generate(c - 1, csv, arg, path, sizeof path);
        if (e != OK) { ui_err("Could not create the report: %s.", err_text(e)); continue; }
        ui_ok("Report saved to %s", path);
        if (!csv && confirm("Show it on screen now?")) show_file(path);
    }
}
