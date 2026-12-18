/* inventory.c - ingredient stock, recipes, deduction and restoration */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "inventory.h"
#include "app.h"
#include "auth.h"
#include "menu.h"
#include "ui.h"
#include "validation.h"

Ingredient *ing_find(int id)
{
    for (size_t i = 0; i < app.ingredients.n; i++)
        if (app.ingredients.v[i].id == id) return &app.ingredients.v[i];
    return NULL;
}

static int ing_index(int id)
{
    for (size_t i = 0; i < app.ingredients.n; i++)
        if (app.ingredients.v[i].id == id) return (int)i;
    return -1;
}

Err ing_add(const char *name, const char *unit, long long qty, long long min_level,
            Money cost, const char *supplier, time_t expiry, int *out_id)
{
    if (!validate_name(name) || !is_safe_text(unit) || strlen(unit) == 0 || strlen(unit) >= 8 ||
        !is_safe_text(supplier) || strlen(supplier) >= NAME_LEN ||
        qty < 0 || min_level < 0 || cost < 0) return ERR_INVALID;
    for (size_t i = 0; i < app.ingredients.n; i++)
        if (str_icmp(app.ingredients.v[i].name, name) == 0) return ERR_DUPLICATE;
    Ingredient g;
    memset(&g, 0, sizeof g);
    g.id = 1;
    for (size_t i = 0; i < app.ingredients.n; i++)
        if (app.ingredients.v[i].id >= g.id) g.id = app.ingredients.v[i].id + 1;
    str_copy(g.name, sizeof g.name, name);
    str_copy(g.unit, sizeof g.unit, unit);
    g.qty = qty; g.min_level = min_level; g.cost = cost; g.expiry = expiry;
    str_copy(g.supplier, sizeof g.supplier, supplier);
    VEC_PUSH(app.ingredients, g);
    if (out_id) *out_id = g.id;
    return OK;
}

/* qty 0 removes the recipe line. */
Err recipe_set(int item_id, int ing_id, long long qty)
{
    if (!menu_find(item_id) || !ing_find(ing_id)) return ERR_NOT_FOUND;
    if (qty < 0 || qty > 100000) return ERR_INVALID;
    for (size_t i = 0; i < app.recipes.n; i++) {
        Recipe *r = &app.recipes.v[i];
        if (r->item_id == item_id && r->ing_id == ing_id) {
            if (qty == 0) { app.recipes.v[i] = app.recipes.v[--app.recipes.n]; }
            else r->qty = qty;
            return OK;
        }
    }
    if (qty == 0) return OK;
    Recipe r = { item_id, ing_id, qty };
    VEC_PUSH(app.recipes, r);
    return OK;
}

void inventory_log(int ing_id, long long delta, int order_id, const char *reason, time_t when)
{
    StockMove m;
    memset(&m, 0, sizeof m);
    m.id = app.moves.n ? app.moves.v[app.moves.n - 1].id + 1 : 1;
    m.ing_id = ing_id; m.delta = delta; m.order_id = order_id; m.time = when;
    str_copy(m.reason, sizeof m.reason, reason);
    VEC_PUSH(app.moves, m);
}

/* Validates a whole list of (item, quantity) pairs at once, adding up the
   ingredients that different dishes share, so nothing can go negative. */
Err inventory_check(const int *item_ids, const int *qtys, size_t n, char *why, size_t cap)
{
    long long *need = calloc(app.ingredients.n + 1, sizeof *need);
    if (!need) return ERR_MEM;
    Err result = OK;
    why[0] = '\0';
    for (size_t i = 0; i < n && result == OK; i++) {
        const MenuItem *m = menu_find(item_ids[i]);
        if (!m || !m->active) { snprintf(why, cap, "Item %d does not exist.", item_ids[i]); result = ERR_NOT_FOUND; break; }
        if (qtys[i] < 1) { snprintf(why, cap, "Invalid quantity for %s.", m->name); result = ERR_INVALID; break; }
        if (!m->available) { snprintf(why, cap, "%s is currently unavailable.", m->name); result = ERR_STATE; break; }
        if (m->qty < qtys[i]) {
            snprintf(why, cap, "Only %d portion(s) of %s left.", m->qty, m->name);
            result = ERR_STOCK; break;
        }
        for (size_t r = 0; r < app.recipes.n; r++) {
            const Recipe *rc = &app.recipes.v[r];
            int idx;
            if (rc->item_id == item_ids[i] && (idx = ing_index(rc->ing_id)) >= 0)
                need[idx] += rc->qty * qtys[i];
        }
    }
    for (size_t g = 0; g < app.ingredients.n && result == OK; g++) {
        if (need[g] > app.ingredients.v[g].qty) {
            snprintf(why, cap, "Not enough %s: need %lld %s, only %lld %s in stock.",
                     app.ingredients.v[g].name, need[g], app.ingredients.v[g].unit,
                     app.ingredients.v[g].qty, app.ingredients.v[g].unit);
            result = ERR_STOCK;
        }
    }
    free(need);
    return result;
}

Err inventory_consume(int item_id, int qty, int order_id)
{
    char why[160];
    Err e = inventory_check(&item_id, &qty, 1, why, sizeof why);
    if (e != OK) return e;
    MenuItem *m = menu_find(item_id);
    time_t now = time(NULL);
    m->qty -= qty;
    for (size_t r = 0; r < app.recipes.n; r++) {
        const Recipe *rc = &app.recipes.v[r];
        Ingredient *g = rc->item_id == item_id ? ing_find(rc->ing_id) : NULL;
        if (!g) continue;
        g->qty -= rc->qty * qty;
        inventory_log(g->id, -(rc->qty * qty), order_id, "ORDER", now);
    }
    return OK;
}

Err inventory_restore(int item_id, int qty, int order_id)
{
    MenuItem *m = menu_find(item_id);
    if (!m || qty < 1) return ERR_INVALID;
    time_t now = time(NULL);
    m->qty += qty;
    for (size_t r = 0; r < app.recipes.n; r++) {
        const Recipe *rc = &app.recipes.v[r];
        Ingredient *g = rc->item_id == item_id ? ing_find(rc->ing_id) : NULL;
        if (!g) continue;
        g->qty += rc->qty * qty;
        inventory_log(g->id, rc->qty * qty, order_id, "RESTORE", now);
    }
    return OK;
}

Err inventory_purchase(int ing_id, long long qty)
{
    Ingredient *g = ing_find(ing_id);
    if (!g) return ERR_NOT_FOUND;
    if (qty < 1 || qty > 10000000) return ERR_INVALID;
    g->qty += qty;
    inventory_log(g->id, qty, 0, "PURCHASE", time(NULL));
    return OK;
}

int inventory_is_low(const Ingredient *g) { return g->qty <= g->min_level; }

size_t inventory_low_count(void)
{
    size_t n = 0;
    for (size_t i = 0; i < app.ingredients.n; i++)
        if (inventory_is_low(&app.ingredients.v[i])) n++;
    return n;
}

Money inventory_value(void)
{
    Money v = 0;
    for (size_t i = 0; i < app.ingredients.n; i++) v += app.ingredients.v[i].qty * app.ingredients.v[i].cost;
    return v;
}

void inventory_print_low_alerts(void)
{
    time_t now = time(NULL);
    int shown = 0;
    for (size_t i = 0; i < app.ingredients.n; i++) {
        const Ingredient *g = &app.ingredients.v[i];
        if (inventory_is_low(g)) {
            ui_warn("LOW STOCK: %s - %lld %s left (minimum %lld %s)", g->name, g->qty, g->unit, g->min_level, g->unit);
            shown++;
        }
        if (g->expiry && g->expiry < now) { ui_err("EXPIRED: %s", g->name); shown++; }
        else if (g->expiry && g->expiry < day_add(now, 3)) { ui_warn("EXPIRES SOON: %s", g->name); shown++; }
    }
    if (!shown) ui_ok("All ingredients are above their minimum level.");
}

static void render_stock(size_t from, size_t to, void *ctx)
{
    (void)ctx;
    printf("%s%-4s %-20s %10s %-4s %9s %-14s %s%s\n", col(CL_BOLD), "ID", "Ingredient", "In stock", "Unit",
           "Min", "Supplier", "Expiry", col(CL_RESET));
    for (size_t i = from; i < to; i++) {
        const Ingredient *g = &app.ingredients.v[i];
        char ex[16] = "-";
        if (g->expiry) fmt_date(g->expiry, ex, sizeof ex);
        printf("%-4d %-20.20s %10lld %-4s %9lld %-14.14s %s %s%s%s\n", g->id, g->name, g->qty, g->unit,
               g->min_level, g->supplier, ex, col(CL_RED), inventory_is_low(g) ? "LOW" : "", col(CL_RESET));
    }
}

static void show_recipe(int item_id)
{
    const MenuItem *m = menu_find(item_id);
    if (!m) { ui_err("Item not found."); return; }
    printf("Recipe for %s:\n", m->name);
    int any = 0;
    for (size_t r = 0; r < app.recipes.n; r++) {
        const Recipe *rc = &app.recipes.v[r];
        const Ingredient *g = rc->item_id == item_id ? ing_find(rc->ing_id) : NULL;
        if (g) { printf("  [%d] %-18s %lld %s\n", g->id, g->name, rc->qty, g->unit); any = 1; }
    }
    if (!any) ui_warn("No recipe defined (no ingredients are deducted for this item).");
}

static void show_moves(void)
{
    ui_heading("STOCK MOVEMENTS (latest 20)");
    printf("%-16s %-18s %9s %-9s %s\n", "Time", "Ingredient", "Change", "Reason", "Order");
    size_t start = app.moves.n > 20 ? app.moves.n - 20 : 0;
    for (size_t i = start; i < app.moves.n; i++) {
        const StockMove *m = &app.moves.v[i];
        const Ingredient *g = ing_find(m->ing_id);
        char t[20];
        fmt_datetime(m->time, t, sizeof t);
        printf("%-16s %-18.18s %+9lld %-9s ", t, g ? g->name : "?", m->delta, m->reason);
        if (m->order_id) printf("ORD%d", m->order_id); else printf("-");
        putchar('\n');
    }
}

void inventory_ui(void)
{
    if (!auth_allowed(PERM_INVENTORY)) return;
    for (;;) {
        ui_heading("INVENTORY MANAGEMENT");
        printf("1. View stock\n2. Low-stock alerts\n3. Add ingredient\n4. Purchase / restock\n"
               "5. View recipe of a dish\n6. Edit recipe\n7. Stock movement history\n"
               "8. Inventory summary\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 8);
        char buf[NAME_LEN + 8];
        if (c == 0) return;
        if (c == 1) ui_paginate(app.ingredients.n, PAGE_SIZE, render_stock, NULL);
        else if (c == 2) { ui_heading("STOCK ALERTS"); inventory_print_low_alerts(); }
        else if (c == 3) {
            char unit[16], sup[NAME_LEN + 8], date[32];
            read_line("Ingredient name: ", buf, sizeof buf);
            read_line("Unit (g, ml, pcs): ", unit, sizeof unit);
            int qty = read_int("Opening quantity: ", 0, 10000000);
            int min = read_int("Minimum stock level: ", 0, 10000000);
            Money cost = read_money("Cost per single unit (Rs., e.g. 0.40): ", 0, 100000);
            read_line("Supplier: ", sup, sizeof sup);
            read_line("Expiry date YYYY-MM-DD (Enter = none): ", date, sizeof date);
            time_t ex = 0;
            if (date[0] && !parse_date_ymd(date, &ex)) { ui_err("Invalid date."); continue; }
            int id;
            Err e = ing_add(buf, unit, qty, min, cost, sup, ex, &id);
            if (e == OK) ui_ok("Ingredient added with ID %d.", id); else ui_err("%s.", err_text(e));
        } else if (c == 4) {
            int id = read_int("Ingredient ID: ", 1, 99999);
            int q = read_int("Quantity purchased: ", 1, 10000000);
            Err e = inventory_purchase(id, q);
            if (e == OK) ui_ok("Stock updated."); else ui_err("%s.", err_text(e));
        } else if (c == 5) show_recipe(read_int("Menu item ID: ", 1, 999999));
        else if (c == 6) {
            int item = read_int("Menu item ID: ", 1, 999999);
            show_recipe(item);
            int ing = read_int("Ingredient ID to set: ", 1, 99999);
            int q = read_int("Quantity per portion (0 = remove): ", 0, 100000);
            Err e = recipe_set(item, ing, q);
            if (e == OK) ui_ok("Recipe updated."); else ui_err("%s.", err_text(e));
        } else if (c == 7) show_moves();
        else {
            char v[32];
            fmt_money(inventory_value(), v, sizeof v);
            printf("Ingredients: %zu | Low stock: %zu | Estimated value: %s\n",
                   app.ingredients.n, inventory_low_count(), v);
        }
    }
}
