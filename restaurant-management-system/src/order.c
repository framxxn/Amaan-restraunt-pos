/* order.c - the order engine: creation, modification, confirmation, cancellation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "order.h"
#include "app.h"
#include "auth.h"
#include "customer.h"
#include "inventory.h"
#include "menu.h"
#include "search.h"
#include "table.h"
#include "ui.h"
#include "validation.h"

static char g_reason[200];
const char *order_reason(void) { return g_reason; }
void order_set_reason(const char *s) { str_copy(g_reason, sizeof g_reason, s); }

const char *status_name(OrderStatus s)
{
    static const char *n[ST_COUNT] = { "CREATED", "CONFIRMED", "PREPARING", "READY", "SERVED", "COMPLETED", "CANCELLED" };
    return (s >= 0 && s < ST_COUNT) ? n[s] : "?";
}

const char *order_type_name(OrderType t) { return t == ORD_DINE_IN ? "Dine-in" : "Takeaway"; }

Order *order_find(int id)
{
    for (size_t i = 0; i < app.orders.n; i++)
        if (app.orders.v[i].id == id) return &app.orders.v[i];
    return NULL;
}

void order_free_items(Order *o)
{
    OrderItem *it = o->head;
    while (it) { OrderItem *next = it->next; free(it); it = next; }
    o->head = NULL;
}

int order_is_active(const Order *o) { return o->status != ST_COMPLETED && o->status != ST_CANCELLED; }

Money order_subtotal(const Order *o)
{
    Money s = 0;
    for (const OrderItem *it = o->head; it; it = it->next) s += it->unit_price * it->qty;
    return s;
}

int order_item_count(const Order *o)
{
    int n = 0;
    for (const OrderItem *it = o->head; it; it = it->next) n += it->qty;
    return n;
}

int order_prep_minutes(const Order *o)      /* dishes are cooked in parallel: longest one counts */
{
    int longest = 0;
    for (const OrderItem *it = o->head; it; it = it->next) {
        const MenuItem *m = menu_find(it->item_id);
        if (m && m->prep_min > longest) longest = m->prep_min;
    }
    return longest;
}

Err order_create(OrderType t, int customer_id, int table_id, int guests, int *out_id)
{
    if (customer_id < 0 || (customer_id > 0 && !customer_find(customer_id))) return ERR_NOT_FOUND;
    int id = 1000;
    for (size_t i = 0; i < app.orders.n; i++)
        if (app.orders.v[i].id > id) id = app.orders.v[i].id;
    id++;
    if (t == ORD_DINE_IN) {
        Err e = table_occupy(table_id, guests, id);     /* also prevents double booking */
        if (e != OK) return e;
    } else { table_id = 0; guests = 0; }
    Order o;
    memset(&o, 0, sizeof o);
    o.id = id; o.customer_id = customer_id; o.table_id = table_id; o.guests = guests;
    o.type = t; o.status = ST_CREATED;
    o.created = o.updated = time(NULL);
    VEC_PUSH(app.orders, o);
    if (out_id) *out_id = id;
    return OK;
}

static OrderItem *find_line(Order *o, int item_id)
{
    for (OrderItem *it = o->head; it; it = it->next)
        if (it->item_id == item_id) return it;
    return NULL;
}

static void unlink_line(Order *o, OrderItem *line)
{
    OrderItem **pp = &o->head;
    while (*pp && *pp != line) pp = &(*pp)->next;
    if (*pp) { *pp = line->next; free(line); }
}

/* Sets the quantity of one line (0 removes it) and keeps stock in step when the order
   has already been confirmed. */
static Err adjust_line(Order *o, int item_id, int new_qty)
{
    g_reason[0] = '\0';
    if (o->paid || (o->status != ST_CREATED && o->status != ST_CONFIRMED)) {
        order_set_reason("Items can only be changed before the kitchen starts preparing.");
        return ERR_STATE;
    }
    if (new_qty < 0 || new_qty > MAX_QTY) { order_set_reason("Quantity must be between 1 and 99."); return ERR_INVALID; }
    OrderItem *line = find_line(o, item_id);
    int old = line ? line->qty : 0, delta = new_qty - old;
    if (delta == 0) return OK;
    if (delta > 0) {
        if (o->status == ST_CREATED) {
            Err e = inventory_check(&item_id, &new_qty, 1, g_reason, sizeof g_reason);
            if (e != OK) return e;
        } else {
            Err e = inventory_check(&item_id, &delta, 1, g_reason, sizeof g_reason);
            if (e != OK) return e;
            inventory_consume(item_id, delta, o->id);
        }
    } else if (o->stock_deducted) {
        inventory_restore(item_id, -delta, o->id);
    }
    if (new_qty == 0) { unlink_line(o, line); }
    else if (line) { line->qty = new_qty; }
    else {
        const MenuItem *m = menu_find(item_id);
        OrderItem *n = calloc(1, sizeof *n);
        if (!n) return ERR_MEM;
        n->item_id = item_id; n->qty = new_qty; n->unit_price = m->price;
        str_copy(n->name, sizeof n->name, m->name);
        OrderItem **pp = &o->head;
        while (*pp) pp = &(*pp)->next;
        *pp = n;
    }
    o->billed = 0;
    o->updated = time(NULL);
    return OK;
}

Err order_add_item(int order_id, int item_id, int qty)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    if (!validate_qty(qty)) { order_set_reason("Quantity must be between 1 and 99."); return ERR_INVALID; }
    const OrderItem *line = find_line(o, item_id);
    int total = qty + (line ? line->qty : 0);
    if (total > MAX_QTY) { order_set_reason("Maximum 99 of one item per order."); return ERR_LIMIT; }
    return adjust_line(o, item_id, total);
}

Err order_set_qty(int order_id, int item_id, int qty)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    if (!find_line(o, item_id)) return ERR_NOT_FOUND;
    return adjust_line(o, item_id, qty);
}

static void release_table(const Order *o)
{
    if (!o->table_id) return;
    const Table *t = table_find(o->table_id);
    if (t && t->order_id == o->id) table_force_free(o->table_id);
}

Err order_confirm(int order_id)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    g_reason[0] = '\0';
    if (o->status != ST_CREATED) { order_set_reason("Only a newly created order can be confirmed."); return ERR_STATE; }
    if (!o->head) { order_set_reason("The order has no items."); return ERR_INVALID; }
    size_t n = 0;
    for (const OrderItem *it = o->head; it; it = it->next) n++;
    int *ids = malloc(n * sizeof *ids), *qs = malloc(n * sizeof *qs);
    if (!ids || !qs) { free(ids); free(qs); return ERR_MEM; }
    size_t k = 0;
    for (const OrderItem *it = o->head; it; it = it->next) { ids[k] = it->item_id; qs[k] = it->qty; k++; }
    Err e = inventory_check(ids, qs, n, g_reason, sizeof g_reason);   /* all-or-nothing */
    if (e == OK) {
        for (size_t i = 0; i < n; i++) inventory_consume(ids[i], qs[i], o->id);
        o->stock_deducted = 1;
        o->status = ST_CONFIRMED;
        o->confirmed_at = o->updated = time(NULL);
    }
    free(ids); free(qs);
    return e;
}

Err order_cancel(int order_id)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    g_reason[0] = '\0';
    if (o->paid) { order_set_reason("Paid orders must be refunded, not cancelled."); return ERR_STATE; }
    if (o->status > ST_PREPARING) { order_set_reason("Food is already ready - the order cannot be cancelled."); return ERR_STATE; }
    if (o->status == ST_CONFIRMED && o->stock_deducted) {     /* nothing cooked yet: give stock back */
        for (const OrderItem *it = o->head; it; it = it->next) inventory_restore(it->item_id, it->qty, o->id);
        o->stock_deducted = 0;
    }
    o->status = ST_CANCELLED;
    o->updated = time(NULL);
    release_table(o);
    return OK;
}

Err order_finish(Order *o)
{
    o->status = ST_COMPLETED;
    o->updated = time(NULL);
    release_table(o);
    return OK;
}

void order_print(const Order *o)
{
    char t[24], sub[32];
    fmt_datetime(o->created, t, sizeof t);
    printf("Order ORD%d  %s[%s]%s\n", o->id, col(status_colour(o->status)), status_name(o->status), col(CL_RESET));
    printf("Type: %s", order_type_name(o->type));
    if (o->table_id) printf(" | Table %02d (%d guests)", o->table_id, o->guests);
    const Customer *c = o->customer_id ? customer_find(o->customer_id) : NULL;
    printf(" | Customer: %s | %s\n", c ? c->name : "Walk-in", t);
    printf("%s%-4s %-24s %4s %12s %12s%s\n", col(CL_BOLD), "No", "Item", "Qty", "Price", "Amount", col(CL_RESET));
    int n = 1;
    for (const OrderItem *it = o->head; it; it = it->next, n++) {
        printf("%-4d %-24.24s %4d ", n, it->name, it->qty);
        ui_money_col(it->unit_price, 12);
        putchar(' ');
        ui_money_col(it->unit_price * it->qty, 12);
        putchar('\n');
    }
    fmt_money(order_subtotal(o), sub, sizeof sub);
    printf("Subtotal: %s", sub);
    if (o->billed) { char tot[32]; fmt_money(o->total, tot, sizeof tot); printf(" | Billed total: %s%s", tot, o->paid ? " (PAID)" : ""); }
    printf("\n");
}

void order_print_rows(void **list, size_t n)
{
    printf("%s%-8s %-16s %-10s %-14s %5s %12s %s%s\n", col(CL_BOLD), "Order", "Date", "Where", "Customer", "Items",
           "Amount", "Status", col(CL_RESET));
    for (size_t i = 0; i < n; i++) {
        const Order *o = list[i];
        char t[24], where[16], id[16];
        fmt_datetime(o->created, t, sizeof t);
        if (o->table_id) snprintf(where, sizeof where, "Table %02d", o->table_id); else str_copy(where, sizeof where, "Takeaway");
        snprintf(id, sizeof id, "ORD%d", o->id);
        const Customer *c = o->customer_id ? customer_find(o->customer_id) : NULL;
        printf("%-8s %-16s %-10s %-14.14s %5d ", id, t, where, c ? c->name : "Walk-in", order_item_count(o));
        ui_money_col(o->billed ? o->total : order_subtotal(o), 12);
        printf(" %s%s%s\n", col(status_colour(o->status)), status_name(o->status), col(CL_RESET));
    }
}

typedef struct { void **list; } OrdCtx;

static void render_orders(size_t from, size_t to, void *ctx)
{
    OrdCtx *c = ctx;
    order_print_rows(c->list + from, to - from);
}

static void show_orders(const char *title, void **list, size_t n)
{
    ui_heading(title);
    if (n == 0) { ui_warn("No orders found."); return; }
    OrdCtx c = { list };
    ui_paginate(n, PAGE_SIZE, render_orders, &c);
}

static void report_error(Err e)
{
    if ((e == ERR_STOCK || e == ERR_STATE || e == ERR_INVALID || e == ERR_LIMIT) && order_reason()[0])
        ui_err("%s", order_reason());
    else ui_err("%s.", err_text(e));
}

static void item_loop(int order_id)
{
    for (;;) {
        char in[32];
        read_line("Item ID (m = show menu, 0 = finish): ", in, sizeof in);
        if (strcmp(in, "0") == 0) return;
        if (in[0] == 'm' || in[0] == 'M') { menu_show_active(); continue; }
        long long id;
        if (!parse_ll(in, &id) || id < 1 || id > 999999) { ui_err("Enter a menu item number."); continue; }
        const MenuItem *m = menu_find((int)id);
        if (!m || !m->active) { ui_err("No such menu item."); continue; }
        int q = read_int("Quantity (1-99): ", 1, MAX_QTY);
        Err e = order_add_item(order_id, (int)id, q);
        if (e == OK) {
            char s[32];
            fmt_money(order_subtotal(order_find(order_id)), s, sizeof s);
            ui_ok("Added %d x %s. Subtotal now %s.", q, m->name, s);
        } else report_error(e);
    }
}

static void ui_create(void)
{
    ui_info("1 = Dine-in, 2 = Takeaway");
    OrderType t = read_int("Order type: ", 1, 2) == 1 ? ORD_DINE_IN : ORD_TAKEAWAY;
    int cust = customer_pick();
    if (cust < 0) return;
    int table = 0, guests = 0;
    if (t == ORD_DINE_IN) {
        table_print_all();
        table = read_int("Table number: ", 1, 9999);
        guests = read_int("Number of guests: ", 1, 20);
    }
    int id;
    Err e = order_create(t, cust, table, guests, &id);
    if (e == ERR_STATE) { ui_err("Table %d already has an order or is occupied.", table); return; }
    if (e == ERR_LIMIT) { ui_err("That table is too small for %d guests.", guests); return; }
    if (e != OK) { ui_err("%s.", err_text(e)); return; }
    ui_ok("Order ORD%d created.", id);
    item_loop(id);
    Order *o = order_find(id);
    if (o && o->head) {
        order_print(o);
        if (confirm("Confirm the order and send it to the kitchen now?")) {
            e = order_confirm(id);
            if (e == OK) ui_ok("Order confirmed; ingredients reserved."); else report_error(e);
        }
    } else ui_info("The order is empty - add items later from the Order menu.");
}

static Order *ask_order(void)
{
    Order *o = order_find(read_int("Order number (e.g. 1001): ", 1, 99999999));
    if (!o) ui_err("Order not found.");
    return o;
}

static void ui_search(void)
{
    ui_info("1=Order number 2=Customer name/phone 3=Status 4=Date (YYYY-MM-DD)");
    int by = read_int("Search by: ", 1, 4);
    char in[64];
    void **list = malloc((app.orders.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    size_t n = 0;
    if (by == 1) {
        Order *o = ask_order();
        if (o) list[n++] = o;
    } else if (by == 2) {
        read_line("Name or phone: ", in, sizeof in);
        for (size_t i = 0; i < app.orders.n; i++) {
            const Customer *c = app.orders.v[i].customer_id ? customer_find(app.orders.v[i].customer_id) : NULL;
            if (c && (str_icontains(c->name, in) || strstr(c->phone, in))) list[n++] = &app.orders.v[i];
        }
    } else if (by == 3) {
        for (int s = 0; s < ST_COUNT; s++) printf("  %d. %s\n", s + 1, status_name((OrderStatus)s));
        OrderStatus st = (OrderStatus)(read_int("Status: ", 1, ST_COUNT) - 1);
        for (size_t i = 0; i < app.orders.n; i++)
            if (app.orders.v[i].status == st) list[n++] = &app.orders.v[i];
    } else {
        read_line("Date: ", in, sizeof in);
        time_t d;
        if (!parse_date_ymd(in, &d)) ui_err("Invalid date.");
        else for (size_t i = 0; i < app.orders.n; i++)
            if (app.orders.v[i].created >= d && app.orders.v[i].created < day_add(d, 1)) list[n++] = &app.orders.v[i];
    }
    if (n) { insertion_sort(list, n, cmp_order_date); show_orders("SEARCH RESULTS", list, n); }
    else if (by != 1) ui_warn("Nothing found.");
    free(list);
}

void order_ui(void)
{
    for (;;) {
        ui_heading("ORDER MANAGEMENT");
        printf("1. Create new order\n2. Add items to an order\n3. Change quantity / remove item\n"
               "4. Confirm order\n5. Cancel order\n6. View order details\n7. Search orders\n"
               "8. Active orders\n9. Previous orders (history)\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 9);
        if (c == 0) return;
        Order *o;
        size_t n;
        void **list;
        switch (c) {
        case 1: ui_create(); break;
        case 2: if ((o = ask_order())) { int id = o->id; item_loop(id); } break;
        case 3:
            if ((o = ask_order())) {
                order_print(o);
                int item = read_int("Menu item ID in the order: ", 1, 999999);
                int q = read_int("New quantity (0 = remove): ", 0, MAX_QTY);
                Err e = order_set_qty(o->id, item, q);
                if (e == OK) ui_ok("Order updated."); else if (e == ERR_NOT_FOUND) ui_err("That item is not in the order."); else report_error(e);
            }
            break;
        case 4:
            if ((o = ask_order())) {
                Err e = order_confirm(o->id);
                if (e == OK) ui_ok("Order ORD%d confirmed.", o->id); else report_error(e);
            }
            break;
        case 5:
            if (auth_allowed(PERM_ORDER_CANCEL) && (o = ask_order())) {
                order_print(o);
                if (confirm("Cancel this order?")) {
                    Err e = order_cancel(o->id);
                    if (e == OK) ui_ok("Order cancelled; history kept and eligible stock restored."); else report_error(e);
                }
            }
            break;
        case 6: if ((o = ask_order())) order_print(o); break;
        case 7: ui_search(); break;
        case 8: case 9:
            list = malloc((app.orders.n + 1) * sizeof *list);
            if (!list) fatal("out of memory");
            n = 0;
            for (size_t i = 0; i < app.orders.n; i++)
                if (c == 9 || order_is_active(&app.orders.v[i])) list[n++] = &app.orders.v[i];
            if (c == 8) insertion_sort(list, n, cmp_order_date);
            else {
                int by_value = confirm("Sort by value (highest first)? (n = newest first)");
                if (by_value) selection_sort(list, n, cmp_order_total_desc);
                else {
                    insertion_sort(list, n, cmp_order_date);
                    for (size_t i = 0; i < n / 2; i++) { void *t = list[i]; list[i] = list[n - 1 - i]; list[n - 1 - i] = t; }
                }
            }
            show_orders(c == 8 ? "ACTIVE ORDERS" : "ORDER HISTORY", list, n);
            free(list);
            break;
        }
    }
}
