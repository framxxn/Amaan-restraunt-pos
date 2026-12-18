/* kitchen.c - kitchen ticket display and status workflow */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kitchen.h"
#include "app.h"
#include "auth.h"
#include "menu.h"
#include "order.h"
#include "search.h"
#include "ui.h"
#include "validation.h"

static int matches(const Order *o, KitchenFilter f)
{
    switch (f) {
    case KF_ALL:       return order_is_active(o);
    case KF_PENDING:   return o->status == ST_CREATED || o->status == ST_CONFIRMED;
    case KF_PREPARING: return o->status == ST_PREPARING;
    case KF_READY:     return o->status == ST_READY;
    case KF_COMPLETED: return o->status == ST_COMPLETED;
    }
    return 0;
}

/* Returns pointers to matching orders, oldest first (insertion sort is stable). */
void **kitchen_collect(KitchenFilter f, size_t *n)
{
    void **list = malloc((app.orders.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    *n = 0;
    for (size_t i = 0; i < app.orders.n; i++)
        if (matches(&app.orders.v[i], f)) list[(*n)++] = &app.orders.v[i];
    insertion_sort(list, *n, cmp_order_date);
    return list;
}

/* CREATED -> CONFIRMED -> PREPARING -> READY -> SERVED -> COMPLETED */
Err kitchen_advance(int order_id)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    order_set_reason("");
    switch (o->status) {
    case ST_CREATED:   return order_confirm(order_id);
    case ST_CONFIRMED: o->status = ST_PREPARING; break;
    case ST_PREPARING: o->status = ST_READY; break;
    case ST_READY:     o->status = ST_SERVED; break;
    case ST_SERVED:
        if (!o->paid) { order_set_reason("Settle the bill before completing the order."); return ERR_STATE; }
        return order_finish(o);
    default: order_set_reason("This order is already closed."); return ERR_STATE;
    }
    o->updated = time(NULL);
    return OK;
}

static void print_ticket(const Order *o)
{
    char t[24];
    fmt_datetime(o->created, t, sizeof t);
    printf("%sORD%d%s | ", col(CL_BOLD), o->id, col(CL_RESET));
    if (o->table_id) printf("Table %02d", o->table_id); else printf("TAKEAWAY");
    printf(" | %s%s%s | received %s\n", col(status_colour(o->status)), status_name(o->status), col(CL_RESET), t);
    for (const OrderItem *it = o->head; it; it = it->next) {
        const MenuItem *m = menu_find(it->item_id);
        printf("    %2d x %-24.24s (%d min)\n", it->qty, it->name, m ? m->prep_min : 0);
    }
    int est = order_prep_minutes(o);
    if (o->status == ST_CONFIRMED || o->status == ST_PREPARING) {
        long elapsed = (long)((time(NULL) - o->confirmed_at) / 60);
        printf("    Timer: %ld min elapsed of ~%d min%s\n", elapsed, est,
               elapsed > est ? "  (running late)" : "");
    } else printf("    Estimated preparation time: %d min\n", est);
}

static void show(KitchenFilter f, const char *title)
{
    size_t n;
    void **list = kitchen_collect(f, &n);
    ui_heading(title);
    if (!n) ui_info("No orders in this view.");
    for (size_t i = 0; i < n; i++) { print_ticket(list[i]); putchar('\n'); }
    free(list);
}

void kitchen_ui(void)
{
    if (!auth_allowed(PERM_KITCHEN)) return;
    for (;;) {
        ui_heading("KITCHEN DASHBOARD");
        printf("1. All active orders\n2. Pending orders\n3. Preparing orders\n4. Ready orders\n"
               "5. Completed orders\n6. Update an order's status\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 6);
        if (c == 0) return;
        if (c >= 1 && c <= 5) {
            static const char *titles[] = { "ACTIVE ORDERS", "PENDING ORDERS", "PREPARING ORDERS", "READY ORDERS", "COMPLETED ORDERS" };
            show((KitchenFilter)(c - 1), titles[c - 1]);
        } else {
            Order *o = order_find(read_int("Order number: ", 1, 99999999));
            if (!o) { ui_err("Order not found."); continue; }
            printf("ORD%d is %s.\n", o->id, status_name(o->status));
            if (!confirm("Move it to the next stage?")) continue;
            Err e = kitchen_advance(o->id);
            if (e == OK) ui_ok("ORD%d is now %s.", o->id, status_name(order_find(o->id)->status));
            else if (order_reason()[0]) ui_err("%s", order_reason());
            else ui_err("%s.", err_text(e));
        }
    }
}
