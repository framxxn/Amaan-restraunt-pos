/* menu.c - menu items: logic and terminal screens */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "search.h"
#include "ui.h"
#include "validation.h"

const char *category_name(Category c)
{
    static const char *n[CAT_COUNT] = {
        "Starters", "Main Course", "Indian Breads", "Rice and Biryani",
        "Beverages", "Desserts", "Combos"
    };
    return (c >= 0 && c < CAT_COUNT) ? n[c] : "?";
}

MenuItem *menu_find(int id)
{
    int i = binary_search_menu_id(app.menu.v, app.menu.n, id);
    return i < 0 ? NULL : &app.menu.v[i];
}

MenuItem *menu_find_name(const char *name)
{
    for (size_t i = 0; i < app.menu.n; i++)
        if (app.menu.v[i].active && str_icmp(app.menu.v[i].name, name) == 0) return &app.menu.v[i];
    return NULL;
}

Err menu_add(const char *name, Category c, const char *desc, Money price,
             int qty, int prep, int veg, int *out_id)
{
    if (!validate_name(name) || !is_safe_text(desc) || strlen(desc) >= DESC_LEN) return ERR_INVALID;
    if (c < 0 || c >= CAT_COUNT || price <= 0 || price > 10000000 ||
        qty < 0 || qty > 9999 || prep < 1 || prep > 180) return ERR_INVALID;
    if (menu_find_name(name)) return ERR_DUPLICATE;
    MenuItem m;
    memset(&m, 0, sizeof m);
    m.id = 1;
    for (size_t i = 0; i < app.menu.n; i++)
        if (app.menu.v[i].id >= m.id) m.id = app.menu.v[i].id + 1;
    str_copy(m.name, sizeof m.name, name);
    m.category = c;
    str_copy(m.desc, sizeof m.desc, desc);
    m.price = price; m.qty = qty; m.prep_min = prep;
    m.available = 1; m.veg = veg ? 1 : 0; m.active = 1;
    VEC_PUSH(app.menu, m);
    if (out_id) *out_id = m.id;
    return OK;
}

Err menu_update(int id, const char *name, const char *desc, Money price, int qty, int prep)
{
    MenuItem *m = menu_find(id);
    if (!m || !m->active) return ERR_NOT_FOUND;
    if (!validate_name(name) || !is_safe_text(desc) || strlen(desc) >= DESC_LEN ||
        price <= 0 || price > 10000000 || qty < 0 || qty > 9999 || prep < 1 || prep > 180) return ERR_INVALID;
    MenuItem *dup = menu_find_name(name);
    if (dup && dup->id != id) return ERR_DUPLICATE;
    str_copy(m->name, sizeof m->name, name);
    str_copy(m->desc, sizeof m->desc, desc);
    m->price = price; m->qty = qty; m->prep_min = prep;
    return OK;
}

Err menu_set_available(int id, int on)
{
    MenuItem *m = menu_find(id);
    if (!m || !m->active) return ERR_NOT_FOUND;
    m->available = on ? 1 : 0;
    return OK;
}

Err menu_deactivate(int id)
{
    MenuItem *m = menu_find(id);
    if (!m || !m->active) return ERR_NOT_FOUND;
    m->active = 0;
    m->available = 0;
    return OK;
}

long long menu_sold_qty(int id)
{
    long long total = 0;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->status == ST_CANCELLED) continue;
        for (const OrderItem *it = o->head; it; it = it->next)
            if (it->item_id == id) total += it->qty;
    }
    return total;
}

void menu_sort_by_id(void)      /* insertion sort directly on the array of records */
{
    for (size_t i = 1; i < app.menu.n; i++) {
        MenuItem key = app.menu.v[i];
        size_t j = i;
        while (j > 0 && app.menu.v[j - 1].id > key.id) { app.menu.v[j] = app.menu.v[j - 1]; j--; }
        app.menu.v[j] = key;
    }
}

void menu_print_table(void **items, size_t n)
{
    printf("%s%-4s %-24s %-16s %10s %4s %5s %s%s\n", col(CL_BOLD), "ID", "Item", "Category",
           "Price", "Qty", "Prep", "Type  Status", col(CL_RESET));
    for (size_t i = 0; i < n; i++) {
        const MenuItem *m = items[i];
        printf("%-4d %-24.24s %-16s ", m->id, m->name, category_name(m->category));
        ui_money_col(m->price, 10);
        printf(" %4d %3dm  %s%s%s ", m->qty, m->prep_min,
               m->veg ? col(CL_GREEN) : col(CL_RED), m->veg ? "VEG " : "NON ", col(CL_RESET));
        if (!m->available) printf("%sOff%s", col(CL_YELLOW), col(CL_RESET));
        else if (m->qty == 0) printf("%sSold out%s", col(CL_RED), col(CL_RESET));
        else printf("%sOn%s", col(CL_GREEN), col(CL_RESET));
        putchar('\n');
    }
}

typedef struct { void **items; } MenuCtx;

static void render_menu(size_t from, size_t to, void *ctx)
{
    MenuCtx *c = ctx;
    menu_print_table(c->items + from, to - from);
}

static void show_list(const char *title, void **items, size_t n)
{
    ui_heading(title);
    if (n == 0) { ui_warn("No items found."); return; }
    MenuCtx c = { items };
    ui_paginate(n, PAGE_SIZE, render_menu, &c);
}

static void **all_active(size_t *n)
{
    void **a = malloc((app.menu.n + 1) * sizeof *a);
    if (!a) fatal("out of memory");
    *n = 0;
    for (size_t i = 0; i < app.menu.n; i++)
        if (app.menu.v[i].active) a[(*n)++] = &app.menu.v[i];
    return a;
}

void menu_show_active(void)
{
    size_t n;
    void **items = all_active(&n);
    show_list("MENU", items, n);
    free(items);
}

static Category pick_category(void)
{
    for (int i = 0; i < CAT_COUNT; i++) printf("  %d. %s\n", i + 1, category_name((Category)i));
    return (Category)(read_int("Category: ", 1, CAT_COUNT) - 1);
}

static void ui_add(void)
{
    char name[NAME_LEN + 8], desc[DESC_LEN + 8];
    read_line("Item name: ", name, sizeof name);
    Category c = pick_category();
    read_line("Description: ", desc, sizeof desc);
    Money price = read_money("Price (Rs.): ", 100, 10000000);
    int qty = read_int("Portions available (0-9999): ", 0, 9999);
    int prep = read_int("Preparation time in minutes (1-180): ", 1, 180);
    int veg = confirm("Vegetarian?");
    int id;
    Err e = menu_add(name, c, desc, price, qty, prep, veg, &id);
    if (e == OK) ui_ok("Item added with ID %d.", id); else ui_err("%s.", err_text(e));
}

static void ui_edit(void)
{
    MenuItem *m = menu_find(read_int("Item ID to edit: ", 1, 999999));
    if (!m || !m->active) { ui_err("Item not found."); return; }
    char name[NAME_LEN + 8], desc[DESC_LEN + 8], buf[32];
    printf("Press Enter to keep the current value.\n");
    printf("Name [%s]: ", m->name);
    read_line("", name, sizeof name);
    printf("Description [%s]: ", m->desc);
    read_line("", desc, sizeof desc);
    Money price = m->price; int qty = m->qty, prep = m->prep_min;
    char pb[32]; fmt_money(m->price, pb, sizeof pb);
    printf("Price [%s]: ", pb);
    read_line("", buf, sizeof buf);
    if (buf[0] && !parse_money(buf, &price)) { ui_err("Invalid price."); return; }
    printf("Portions [%d]: ", m->qty);
    read_line("", buf, sizeof buf);
    long long v;
    if (buf[0]) { if (!parse_ll(buf, &v)) { ui_err("Invalid quantity."); return; } qty = (int)v; }
    printf("Prep minutes [%d]: ", m->prep_min);
    read_line("", buf, sizeof buf);
    if (buf[0]) { if (!parse_ll(buf, &v)) { ui_err("Invalid time."); return; } prep = (int)v; }
    Err e = menu_update(m->id, name[0] ? name : m->name, desc[0] ? desc : m->desc, price, qty, prep);
    if (e == OK) ui_ok("Item updated."); else ui_err("%s.", err_text(e));
}

static void ui_popular(void)
{
    SalesRow *rows;
    size_t n = analytics_item_sales(&rows);
    void **p = malloc((n + 1) * sizeof *p);
    if (!p) fatal("out of memory");
    for (size_t i = 0; i < n; i++) p[i] = &rows[i];
    insertion_sort(p, n, cmp_sales_qty_desc);
    ui_heading("MOST POPULAR ITEMS");
    long long top = n ? ((SalesRow *)p[0])->qty : 1;
    for (size_t i = 0; i < n && i < 10; i++) {
        const SalesRow *r = p[i];
        printf("%2zu. ", i + 1);
        ui_pad(r->name, 22);
        ui_bar((int)(r->qty * 20 / (top ? top : 1)));
        printf(" %lld\n", r->qty);
    }
    if (n == 0) ui_warn("No sales yet.");
    free(p);
    free(rows);
}

void menu_ui(void)
{
    for (;;) {
        ui_heading("MENU MANAGEMENT");
        printf("1. Display complete menu\n2. Search by name\n3. Search by category\n"
               "4. Sort by price (bubble sort)\n5. Sort alphabetically (insertion sort)\n"
               "6. Add menu item\n7. Edit menu item\n8. Delete (deactivate) item\n"
               "9. Enable / disable availability\n10. Most popular items\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 10);
        size_t n;
        void **items;
        switch (c) {
        case 0: return;
        case 1: items = all_active(&n); show_list("COMPLETE MENU", items, n); free(items); break;
        case 2: {
            char t[NAME_LEN + 8];
            read_line("Search text: ", t, sizeof t);
            items = malloc((app.menu.n + 1) * sizeof *items);
            if (!items) fatal("out of memory");
            n = linear_search_menu_text(t, items, app.menu.n);
            show_list("SEARCH RESULTS", items, n);
            free(items);
            break;
        }
        case 3: {
            Category cat = pick_category();
            items = malloc((app.menu.n + 1) * sizeof *items);
            if (!items) fatal("out of memory");
            n = linear_search_menu_category(cat, items, app.menu.n);
            show_list(category_name(cat), items, n);
            free(items);
            break;
        }
        case 4: case 5:
            items = all_active(&n);
            if (c == 4) {
                int desc = confirm("Highest price first?");
                bubble_sort(items, n, cmp_menu_price);
                if (desc)
                    for (size_t i = 0; i < n / 2; i++) { void *t = items[i]; items[i] = items[n - 1 - i]; items[n - 1 - i] = t; }
            } else insertion_sort(items, n, cmp_menu_name);
            show_list(c == 4 ? "MENU SORTED BY PRICE" : "MENU A-Z", items, n);
            free(items);
            break;
        case 6: if (auth_allowed(PERM_MENU_EDIT)) ui_add(); break;
        case 7: if (auth_allowed(PERM_MENU_EDIT)) ui_edit(); break;
        case 8:
            if (auth_allowed(PERM_MENU_EDIT)) {
                int id = read_int("Item ID to delete: ", 1, 999999);
                if (confirm("Deactivate this item? Old orders keep their history")) {
                    Err e = menu_deactivate(id);
                    if (e == OK) ui_ok("Item removed from the menu."); else ui_err("%s.", err_text(e));
                }
            }
            break;
        case 9:
            if (auth_allowed(PERM_MENU_AVAIL)) {
                int id = read_int("Item ID: ", 1, 999999);
                int on = confirm("Make it available? (n = disable)");
                Err e = menu_set_available(id, on);
                if (e == OK) ui_ok("Availability updated."); else ui_err("%s.", err_text(e));
            }
            break;
        case 10: ui_popular(); break;
        }
    }
}
