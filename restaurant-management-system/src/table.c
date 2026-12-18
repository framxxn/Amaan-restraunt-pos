/* table.c - table status, reservations and seating */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "table.h"
#include "app.h"
#include "auth.h"
#include "order.h"
#include "ui.h"
#include "validation.h"

Table *table_find(int id)
{
    for (size_t i = 0; i < app.tables.n; i++)
        if (app.tables.v[i].id == id) return &app.tables.v[i];
    return NULL;
}

const char *table_status_name(TableStatus s)
{
    static const char *n[] = { "Available", "Occupied", "Reserved" };
    return (s >= 0 && s <= TBL_RESERVED) ? n[s] : "?";
}

Err table_add(int capacity, int *out_id)
{
    if (capacity < 1 || capacity > 20) return ERR_INVALID;
    Table t;
    memset(&t, 0, sizeof t);
    t.id = 1;
    for (size_t i = 0; i < app.tables.n; i++)
        if (app.tables.v[i].id >= t.id) t.id = app.tables.v[i].id + 1;
    t.capacity = capacity;
    t.status = TBL_AVAILABLE;
    VEC_PUSH(app.tables, t);
    if (out_id) *out_id = t.id;
    return OK;
}

void table_create_defaults(int count)
{
    static const int caps[] = { 2, 2, 4, 4, 4, 6, 6, 8, 4, 2 };
    for (int i = 0; i < count; i++) table_add(caps[i % 10], NULL);
}

Err table_reserve(int id, const char *name)
{
    Table *t = table_find(id);
    if (!t) return ERR_NOT_FOUND;
    if (!validate_name(name)) return ERR_INVALID;
    if (t->status != TBL_AVAILABLE) return ERR_STATE;      /* prevents double booking */
    t->status = TBL_RESERVED;
    str_copy(t->reserved_for, sizeof t->reserved_for, name);
    return OK;
}

/* Seats guests. A seated table without an order (order_id 0) can later receive one. */
Err table_occupy(int id, int guests, int order_id)
{
    Table *t = table_find(id);
    if (!t) return ERR_NOT_FOUND;
    if (t->status == TBL_OCCUPIED && t->order_id != 0) return ERR_STATE;
    if (t->status == TBL_OCCUPIED && order_id == 0) return ERR_STATE;
    if (guests < 1) return ERR_INVALID;
    if (guests > t->capacity) return ERR_LIMIT;
    t->status = TBL_OCCUPIED;
    t->guests = guests;
    t->order_id = order_id;
    t->reserved_for[0] = '\0';
    return OK;
}

void table_force_free(int id)
{
    Table *t = table_find(id);
    if (!t) return;
    t->status = TBL_AVAILABLE;
    t->order_id = 0;
    t->guests = 0;
    t->reserved_for[0] = '\0';
}

Err table_release(int id)
{
    Table *t = table_find(id);
    if (!t) return ERR_NOT_FOUND;
    if (t->order_id != 0) {
        const Order *o = order_find(t->order_id);
        if (o && order_is_active(o)) return ERR_STATE;
    }
    table_force_free(id);
    return OK;
}

int table_count_status(TableStatus s)
{
    int n = 0;
    for (size_t i = 0; i < app.tables.n; i++)
        if (app.tables.v[i].status == s) n++;
    return n;
}

typedef struct { int unused; } TblCtx;

static void render_tables(size_t from, size_t to, void *ctx)
{
    (void)ctx;
    printf("%s%-6s %-9s %-11s %-7s %-9s %s%s\n", col(CL_BOLD), "Table", "Capacity", "Status",
           "Guests", "Order", "Reserved for", col(CL_RESET));
    for (size_t i = from; i < to; i++) {
        const Table *t = &app.tables.v[i];
        Colour c = t->status == TBL_AVAILABLE ? CL_GREEN : t->status == TBL_OCCUPIED ? CL_RED : CL_YELLOW;
        char ord[16] = "-";
        if (t->order_id) snprintf(ord, sizeof ord, "ORD%d", t->order_id);
        printf("%-6d %-9d %s%-11s%s %-7d %-9s %s\n", t->id, t->capacity, col(c),
               table_status_name(t->status), col(CL_RESET), t->guests, ord, t->reserved_for);
    }
}

void table_print_all(void)
{
    TblCtx c = { 0 };
    ui_heading("RESTAURANT TABLES");
    ui_paginate(app.tables.n, PAGE_SIZE, render_tables, &c);
    printf("Available: %d   Occupied: %d   Reserved: %d\n", table_count_status(TBL_AVAILABLE),
           table_count_status(TBL_OCCUPIED), table_count_status(TBL_RESERVED));
}

static void view_table_orders(void)
{
    int id = read_int("Table number: ", 1, 9999);
    if (!table_find(id)) { ui_err("Table not found."); return; }
    size_t n = 0;
    void **list = malloc((app.orders.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    for (size_t i = 0; i < app.orders.n; i++)
        if (app.orders.v[i].table_id == id) list[n++] = &app.orders.v[i];
    ui_heading("ORDERS FOR TABLE");
    if (n == 0) ui_warn("No orders for this table yet.");
    else order_print_rows(list, n);
    free(list);
}

void table_ui(void)
{
    for (;;) {
        ui_heading("TABLE MANAGEMENT");
        printf("1. Display all tables\n2. Reserve a table\n3. Seat guests (mark occupied)\n"
               "4. Mark table available\n5. View table orders\n6. Add a new table\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 6);
        if (c == 0) return;
        if (c == 1) { table_print_all(); continue; }
        if (c == 5) { view_table_orders(); continue; }
        if (c == 4 || c == 6) { if (!auth_allowed(PERM_TABLE_MANAGE)) continue; }
        if (c == 6) {
            int id;
            Err e = table_add(read_int("Seating capacity (1-20): ", 1, 20), &id);
            if (e == OK) ui_ok("Table %d added.", id); else ui_err("%s.", err_text(e));
            continue;
        }
        int id = read_int("Table number: ", 1, 9999);
        Err e;
        if (c == 2) {
            char name[NAME_LEN + 8];
            read_line("Reserve for (name): ", name, sizeof name);
            e = table_reserve(id, name);
            if (e == OK) ui_ok("Table %d reserved.", id);
            else if (e == ERR_STATE) ui_err("Table %d is not free - double booking prevented.", id);
            else ui_err("%s.", err_text(e));
        } else if (c == 3) {
            e = table_occupy(id, read_int("Number of guests: ", 1, 20), 0);
            if (e == OK) ui_ok("Table %d is now occupied.", id);
            else if (e == ERR_STATE) ui_err("Table %d is already occupied.", id);
            else if (e == ERR_LIMIT) ui_err("Too many guests for this table.");
            else ui_err("%s.", err_text(e));
        } else {
            e = table_release(id);
            if (e == OK) ui_ok("Table %d is available again.", id);
            else if (e == ERR_STATE) ui_err("Table %d still has an active order.", id);
            else ui_err("%s.", err_text(e));
        }
    }
}
