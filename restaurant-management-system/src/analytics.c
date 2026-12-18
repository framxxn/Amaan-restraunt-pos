/* analytics.c - statistics and ASCII charts built from the real records */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "inventory.h"
#include "menu.h"
#include "search.h"
#include "ui.h"
#include "validation.h"

void analytics_summary(Summary *s)
{
    memset(s, 0, sizeof *s);
    s->total_orders = (int)app.orders.n;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->status == ST_COMPLETED) s->completed++;
        else if (o->status == ST_CANCELLED) s->cancelled++;
        else s->pending++;
    }
    for (size_t i = 0; i < app.payments.n; i++) {
        const Payment *p = &app.payments.v[i];
        if (p->status != PAYST_PAID) continue;
        s->paid_count++;
        s->revenue += p->amount; s->gross += p->subtotal; s->discounts += p->discount; s->tax += p->tax;
        if (p->method == PAY_CASH) s->cash += p->amount;
        else if (p->method == PAY_UPI) s->upi += p->amount;
        else s->card += p->amount;
    }
    s->net = s->gross - s->discounts;
    s->customers = app.customers.n;
}

Money analytics_revenue(time_t from, time_t to)
{
    Money r = 0;
    for (size_t i = 0; i < app.payments.n; i++) {
        const Payment *p = &app.payments.v[i];
        if (p->status == PAYST_PAID && p->time >= from && p->time < to) r += p->amount;
    }
    return r;
}

int analytics_orders_between(time_t from, time_t to)
{
    int n = 0;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->status != ST_CANCELLED && o->created >= from && o->created < to) n++;
    }
    return n;
}

size_t analytics_item_sales(SalesRow **rows)
{
    size_t n = 0, cap = app.menu.n + 16;
    SalesRow *r = calloc(cap, sizeof *r);
    if (!r) fatal("out of memory");
    for (size_t i = 0; i < app.menu.n; i++) {      /* every active dish appears, even with zero sales */
        if (!app.menu.v[i].active) continue;
        r[n].id = app.menu.v[i].id;
        str_copy(r[n].name, sizeof r[n].name, app.menu.v[i].name);
        r[n].category = app.menu.v[i].category;
        n++;
    }
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->status == ST_CANCELLED) continue;
        for (const OrderItem *it = o->head; it; it = it->next) {
            size_t k = 0;
            while (k < n && r[k].id != it->item_id) k++;
            if (k == n) {                          /* dish removed from the menu but present in history */
                if (n == cap) { cap *= 2; r = realloc(r, cap * sizeof *r); if (!r) fatal("out of memory"); }
                memset(&r[n], 0, sizeof r[n]);
                r[n].id = it->item_id;
                str_copy(r[n].name, sizeof r[n].name, it->name);
                const MenuItem *m = menu_find(it->item_id);
                r[n].category = m ? m->category : CAT_MAIN;
                n++;
            }
            r[k].qty += it->qty;
            r[k].revenue += it->unit_price * it->qty;
        }
    }
    *rows = r;
    return n;
}

void analytics_category_sales(long long out[CAT_COUNT])
{
    SalesRow *rows;
    size_t n = analytics_item_sales(&rows);
    for (int i = 0; i < CAT_COUNT; i++) out[i] = 0;
    for (size_t i = 0; i < n; i++) out[rows[i].category] += rows[i].qty;
    free(rows);
}

void analytics_hour_histogram(int out[24])
{
    for (int i = 0; i < 24; i++) out[i] = 0;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->status == ST_CANCELLED) continue;
        struct tm *t = localtime(&o->created);
        if (t) out[t->tm_hour]++;
    }
}

static int bar_len(long long v, long long max, int width)
{
    if (max <= 0 || v <= 0) return 0;
    int n = (int)(v * width / max);
    return n < 1 ? 1 : n;
}

static void money_line(const char *label, Money m)
{
    ui_pad(label, 26);
    ui_money_col(m, 14);
    putchar('\n');
}

void analytics_print_overview(void)
{
    Summary s;
    analytics_summary(&s);
    ui_heading("RESTAURANT OVERVIEW");
    printf("Total orders       : %d\nCompleted orders   : %d\nCancelled orders   : %d\nPending orders     : %d\n",
           s.total_orders, s.completed, s.cancelled, s.pending);
    money_line("Total revenue", s.revenue);
    money_line("Average order value", s.paid_count ? s.revenue / s.paid_count : 0);
    printf("Customers          : %zu\n", s.customers);
}

void analytics_print_top_items(int top)
{
    SalesRow *rows;
    size_t n = analytics_item_sales(&rows);
    void **p = malloc((n + 1) * sizeof *p);
    if (!p) fatal("out of memory");
    for (size_t i = 0; i < n; i++) p[i] = &rows[i];
    bubble_sort(p, n, cmp_sales_qty_desc);
    long long mx = n ? ((SalesRow *)p[0])->qty : 0;
    printf("\n%sTOP SELLING ITEMS%s\n", col(CL_BOLD), col(CL_RESET));
    for (size_t i = 0; i < n && i < (size_t)top; i++) {
        const SalesRow *r = p[i];
        if (r->qty == 0) break;
        ui_pad(r->name, 27);
        ui_bar(bar_len(r->qty, mx, 24));
        printf(" %lld\n", r->qty);
    }
    printf("\n%sLOWEST SELLING ITEMS%s\n", col(CL_BOLD), col(CL_RESET));
    for (size_t i = 0; i < n && i < (size_t)top; i++) {
        const SalesRow *r = p[n - 1 - i];
        ui_pad(r->name, 27);
        ui_bar(bar_len(r->qty, mx, 24));
        printf(" %lld\n", r->qty);
    }
    free(p);
    free(rows);
}

static void sales_section(void)
{
    time_t now = time(NULL), today = day_start(now);
    analytics_print_overview();
    ui_heading("SALES ANALYTICS");
    Money week = analytics_revenue(day_add(today, -6), day_add(today, 1));
    struct tm tmv = *localtime(&today);
    tmv.tm_mday = 1; tmv.tm_isdst = -1;
    time_t month_start = mktime(&tmv);
    Money month = analytics_revenue(month_start, day_add(today, 1));
    money_line("Today's revenue", analytics_revenue(today, day_add(today, 1)));
    money_line("Last 7 days", week);
    money_line("This month", month);

    Money day_rev[7], mx = 0;
    printf("\n%sDAILY REVENUE (last 7 days)%s\n", col(CL_BOLD), col(CL_RESET));
    for (int i = 0; i < 7; i++) {
        time_t d = day_add(today, i - 6);
        day_rev[i] = analytics_revenue(d, day_add(d, 1));
        if (day_rev[i] > mx) mx = day_rev[i];
    }
    for (int i = 0; i < 7; i++) {
        char ds[16];
        fmt_date(day_add(today, i - 6), ds, sizeof ds);
        printf("%s ", ds);
        ui_bar(bar_len(day_rev[i], mx, 22));
        putchar(' ');
        ui_money_col(day_rev[i], 0);
        putchar('\n');
    }
    analytics_print_top_items(5);

    long long cats[CAT_COUNT], cmax = 0;
    analytics_category_sales(cats);
    for (int i = 0; i < CAT_COUNT; i++) if (cats[i] > cmax) cmax = cats[i];
    printf("\n%sMOST POPULAR CATEGORIES%s\n", col(CL_BOLD), col(CL_RESET));
    for (int i = 0; i < CAT_COUNT; i++) {
        ui_pad(category_name((Category)i), 18);
        ui_bar(bar_len(cats[i], cmax, 24));
        printf(" %lld\n", cats[i]);
    }
    int hist[24], hmax = 0, peak = 0;
    analytics_hour_histogram(hist);
    for (int h = 0; h < 24; h++) if (hist[h] > hmax) { hmax = hist[h]; peak = h; }
    printf("\n%sPEAK ORDERING PERIODS%s\n", col(CL_BOLD), col(CL_RESET));
    for (int h = 0; h < 24; h++) {
        if (!hist[h]) continue;
        printf("%02d:00-%02d:59 ", h, h);
        ui_bar(bar_len(hist[h], hmax, 24));
        printf(" %d\n", hist[h]);
    }
    if (hmax) printf("Busiest hour: %02d:00 (%d orders)\n", peak, hmax);
}

static void financial_section(void)
{
    Summary s;
    analytics_summary(&s);
    ui_heading("FINANCIAL ANALYTICS");
    money_line("Gross sales", s.gross);
    money_line("Discounts given", s.discounts);
    money_line("Net sales (before tax)", s.net);
    money_line("Tax collected (GST)", s.tax);
    money_line("Total collected", s.revenue);
    money_line("Cash payments", s.cash);
    money_line("UPI payments", s.upi);
    money_line("Card payments", s.card);
    Money mx = s.cash > s.upi ? s.cash : s.upi;
    if (s.card > mx) mx = s.card;
    printf("\n");
    ui_pad("Cash", 6); ui_bar(bar_len(s.cash, mx, 30)); putchar('\n');
    ui_pad("UPI", 6);  ui_bar(bar_len(s.upi, mx, 30));  putchar('\n');
    ui_pad("Card", 6); ui_bar(bar_len(s.card, mx, 30)); putchar('\n');
}

static void inventory_section(void)
{
    ui_heading("INVENTORY ANALYTICS");
    printf("Total ingredients  : %zu\nLow-stock items    : %zu\n", app.ingredients.n, inventory_low_count());
    money_line("Estimated stock value", inventory_value());
    long long *used = calloc(app.ingredients.n + 1, sizeof *used);
    if (!used) fatal("out of memory");
    for (size_t m = 0; m < app.moves.n; m++) {
        const StockMove *mv = &app.moves.v[m];
        if (strcmp(mv->reason, "ORDER") != 0 && strcmp(mv->reason, "RESTORE") != 0) continue;
        for (size_t g = 0; g < app.ingredients.n; g++)
            if (app.ingredients.v[g].id == mv->ing_id) used[g] -= mv->delta;
    }
    long long mx = 0;
    for (size_t g = 0; g < app.ingredients.n; g++) if (used[g] > mx) mx = used[g];
    printf("\n%sINGREDIENT CONSUMPTION%s\n", col(CL_BOLD), col(CL_RESET));
    for (size_t g = 0; g < app.ingredients.n; g++) {
        if (used[g] <= 0) continue;
        ui_pad(app.ingredients.v[g].name, 18);
        ui_bar(bar_len(used[g], mx, 24));
        printf(" %lld %s\n", used[g], app.ingredients.v[g].unit);
    }
    free(used);
}

void analytics_ui(void)
{
    if (!auth_allowed(PERM_ANALYTICS)) return;
    for (;;) {
        ui_heading("SALES ANALYTICS DASHBOARD");
        printf("1. Restaurant overview\n2. Sales analytics\n3. Financial analytics\n"
               "4. Inventory analytics\n5. Full dashboard\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 5);
        if (c == 0) return;
        if (c == 1 || c == 5) analytics_print_overview();
        if (c == 2 || c == 5) sales_section();
        if (c == 3 || c == 5) financial_section();
        if (c == 4 || c == 5) inventory_section();
    }
}
