/* customer.c - customer records, loyalty points, history */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "customer.h"
#include "app.h"
#include "order.h"
#include "search.h"
#include "ui.h"
#include "validation.h"

Customer *customer_find(int id)
{
    for (size_t i = 0; i < app.customers.n; i++)
        if (app.customers.v[i].id == id) return &app.customers.v[i];
    return NULL;
}

Customer *customer_find_phone(const char *phone)
{
    for (size_t i = 0; i < app.customers.n; i++)
        if (strcmp(app.customers.v[i].phone, phone) == 0) return &app.customers.v[i];
    return NULL;
}

Err customer_register(const char *name, const char *phone, int *out_id)
{
    if (!validate_name(name) || !validate_phone(phone)) return ERR_INVALID;
    if (customer_find_phone(phone)) return ERR_DUPLICATE;
    Customer c;
    memset(&c, 0, sizeof c);
    c.id = 1;
    for (size_t i = 0; i < app.customers.n; i++)
        if (app.customers.v[i].id >= c.id) c.id = app.customers.v[i].id + 1;
    str_copy(c.name, sizeof c.name, name);
    str_copy(c.phone, sizeof c.phone, phone);
    VEC_PUSH(app.customers, c);
    if (out_id) *out_id = c.id;
    return OK;
}

/* One loyalty point for every spend_per_point paise (default: Rs.100). */
int customer_points_for(Money amount)
{
    if (app.settings.spend_per_point <= 0 || amount <= 0) return 0;
    return (int)(amount / app.settings.spend_per_point);
}

void customer_record_payment(int id, Money amount, int earned, int redeemed)
{
    Customer *c = customer_find(id);
    if (!c) return;
    c->visits++;
    c->spent += amount;
    c->points += earned - redeemed;
    if (c->points < 0) c->points = 0;
}

void customer_reverse_payment(int id, Money amount, int earned, int redeemed)
{
    Customer *c = customer_find(id);
    if (!c) return;
    if (c->visits > 0) c->visits--;
    c->spent -= amount;
    if (c->spent < 0) c->spent = 0;
    c->points = c->points - earned + redeemed;
    if (c->points < 0) c->points = 0;
}

int customer_pick(void)
{
    char phone[32];
    for (;;) {
        read_line("Customer phone (Enter = walk-in, 0 = cancel): ", phone, sizeof phone);
        if (phone[0] == '\0') return 0;
        if (strcmp(phone, "0") == 0) return -1;
        if (!validate_phone(phone)) { ui_err("A phone number has exactly 10 digits."); continue; }
        Customer *c = customer_find_phone(phone);
        if (c) { ui_ok("Customer: %s (%d points)", c->name, c->points); return c->id; }
        ui_info("New customer.");
        char name[NAME_LEN + 8];
        read_line("Customer name (Enter = walk-in): ", name, sizeof name);
        if (!name[0]) return 0;
        int id;
        Err e = customer_register(name, phone, &id);
        if (e == OK) { ui_ok("Registered %s.", name); return id; }
        ui_err("%s.", err_text(e));
    }
}

static int cmp_visits_desc(const void *a, const void *b)
{
    const Customer *x = a, *y = b;
    if (x->visits != y->visits) return y->visits - x->visits;
    return cmp_customer_spent_desc(a, b);
}

static void print_customers(void **list, size_t n)
{
    printf("%s%-4s %-22s %-11s %6s %12s %7s%s\n", col(CL_BOLD), "ID", "Name", "Phone",
           "Visits", "Spent", "Points", col(CL_RESET));
    for (size_t i = 0; i < n; i++) {
        const Customer *c = list[i];
        printf("%-4d %-22.22s %-11s %6d ", c->id, c->name, c->phone, c->visits);
        ui_money_col(c->spent, 12);
        printf(" %7d\n", c->points);
    }
}

typedef struct { void **list; } CustCtx;

static void render_customers(size_t from, size_t to, void *ctx)
{
    CustCtx *c = ctx;
    print_customers(c->list + from, to - from);
}

static void **customer_ptrs(size_t *n)
{
    void **l = malloc((app.customers.n + 1) * sizeof *l);
    if (!l) fatal("out of memory");
    for (size_t i = 0; i < app.customers.n; i++) l[i] = &app.customers.v[i];
    *n = app.customers.n;
    return l;
}

static void show_history(const Customer *c)
{
    ui_heading("CUSTOMER HISTORY");
    printf("%s (ID %d) | Phone %s | Visits %d | Points %d\n", c->name, c->id, c->phone, c->visits, c->points);
    void **list = malloc((app.orders.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    size_t n = 0;
    for (size_t i = 0; i < app.orders.n; i++)
        if (app.orders.v[i].customer_id == c->id) list[n++] = &app.orders.v[i];
    if (n == 0) ui_warn("No orders yet.");
    else { insertion_sort(list, n, cmp_order_date); order_print_rows(list, n); }
    free(list);
}

void customer_ui(void)
{
    for (;;) {
        ui_heading("CUSTOMER MANAGEMENT");
        printf("1. Register customer\n2. Search customer\n3. View customer history\n"
               "4. Frequent customers (by visits)\n5. Top spenders\n6. List all customers\n0. Back\n");
        int ch = read_int("Enter your choice: ", 0, 6);
        if (ch == 0) return;
        char buf[NAME_LEN + 8];
        if (ch == 1) {
            char phone[32];
            read_line("Name: ", buf, sizeof buf);
            read_line("Phone (10 digits): ", phone, sizeof phone);
            int id;
            Err e = customer_register(buf, phone, &id);
            if (e == OK) ui_ok("Customer registered with ID %d.", id);
            else if (e == ERR_DUPLICATE) ui_err("That phone number is already registered.");
            else ui_err("Invalid name or phone number.");
        } else if (ch == 2 || ch == 3) {
            read_line("Name or phone to find: ", buf, sizeof buf);
            size_t n = 0;
            void **l = malloc((app.customers.n + 1) * sizeof *l);
            if (!l) fatal("out of memory");
            for (size_t i = 0; i < app.customers.n; i++)
                if (str_icontains(app.customers.v[i].name, buf) || strstr(app.customers.v[i].phone, buf))
                    l[n++] = &app.customers.v[i];
            if (n == 0) ui_warn("No matching customer.");
            else if (ch == 2) print_customers(l, n);
            else if (n == 1) show_history(l[0]);
            else { print_customers(l, n); ui_info("Several matches - search again with the full phone number."); }
            free(l);
        } else if (ch == 6 || ch == 4 || ch == 5) {
            size_t n;
            void **l = customer_ptrs(&n);
            if (ch == 4) selection_sort(l, n, cmp_visits_desc);
            if (ch == 5) selection_sort(l, n, cmp_customer_spent_desc);
            CustCtx c = { l };
            ui_paginate(n, PAGE_SIZE, render_customers, &c);
            free(l);
        }
    }
}
