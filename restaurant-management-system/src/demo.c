/* demo.c - fictional demo data and scripted scenarios A-G (always works in data_demo/, never in data/) */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo.h"
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "billing.h"
#include "customer.h"
#include "discount.h"
#include "inventory.h"
#include "kitchen.h"
#include "menu.h"
#include "order.h"
#include "reports.h"
#include "storage.h"
#include "table.h"
#include "ui.h"
#include "validation.h"

typedef struct { const char *name, *unit; long long qty, min; Money cost; const char *supplier; int expiry_days; } IngSeed;
typedef struct { const char *name; Category cat; int rupees, veg, prep; const char *desc; } MenuSeed;
typedef struct { int item, ing; long long qty; } RecipeSeed;

static const IngSeed ings[] = {
    { "Rice", "g", 50000, 8000, 9, "Gupta Traders", 0 },
    { "Paneer", "g", 20000, 3000, 40, "Fresh Dairy Co", 7 },
    { "Flour", "g", 40000, 6000, 5, "Gupta Traders", 0 },
    { "Tomatoes", "g", 15000, 3000, 4, "City Veg Market", 5 },
    { "Onions", "g", 20000, 4000, 3, "City Veg Market", 14 },
    { "Cooking Oil", "ml", 25000, 4000, 12, "Gupta Traders", 0 },
    { "Milk", "ml", 30000, 5000, 6, "Fresh Dairy Co", 3 },
    { "Spice Mix", "g", 8000, 1000, 30, "Masala House", 0 },
    { "Chicken", "g", 20000, 3000, 22, "Fresh Meats", 3 },
    { "Potatoes", "g", 20000, 3000, 3, "City Veg Market", 20 },
    { "Butter", "g", 6000, 1000, 50, "Fresh Dairy Co", 30 },
    { "Cream", "ml", 6000, 1000, 25, "Fresh Dairy Co", 6 },
    { "Sugar", "g", 10000, 2000, 5, "Gupta Traders", 0 },
    { "Tea Leaves", "g", 2000, 300, 40, "Masala House", 0 },
    { "Coffee Powder", "g", 2000, 300, 100, "Masala House", 0 },
    { "Lentils", "g", 15000, 2500, 12, "Gupta Traders", 0 },
    { "Curd", "g", 10000, 1500, 7, "Fresh Dairy Co", 5 },
};

static const MenuSeed dishes[] = {
    { "Paneer Tikka", CAT_STARTER, 200, 1, 15, "Char-grilled cottage cheese cubes" },
    { "Veg Spring Rolls", CAT_STARTER, 140, 1, 12, "Crispy rolls with vegetable filling" },
    { "Chicken 65", CAT_STARTER, 260, 0, 15, "Spicy fried chicken bites" },
    { "Paneer Butter Masala", CAT_MAIN, 260, 1, 18, "Paneer in creamy tomato gravy" },
    { "Dal Tadka", CAT_MAIN, 180, 1, 15, "Yellow lentils with tempering" },
    { "Butter Chicken", CAT_MAIN, 320, 0, 20, "Chicken in buttery tomato gravy" },
    { "Aloo Jeera", CAT_MAIN, 160, 1, 12, "Potatoes tossed with cumin" },
    { "Butter Naan", CAT_BREAD, 40, 1, 8, "Tandoor-baked bread with butter" },
    { "Tandoori Roti", CAT_BREAD, 25, 1, 6, "Whole wheat tandoori bread" },
    { "Garlic Naan", CAT_BREAD, 50, 1, 8, "Naan topped with garlic" },
    { "Veg Biryani", CAT_RICE, 220, 1, 25, "Fragrant rice with vegetables" },
    { "Chicken Biryani", CAT_RICE, 300, 0, 30, "Dum biryani with chicken" },
    { "Jeera Rice", CAT_RICE, 120, 1, 12, "Basmati rice with cumin" },
    { "Masala Chai", CAT_BEVERAGE, 30, 1, 5, "Spiced milk tea" },
    { "Cold Coffee", CAT_BEVERAGE, 90, 1, 6, "Chilled coffee with milk" },
    { "Sweet Lassi", CAT_BEVERAGE, 70, 1, 4, "Sweet curd drink" },
    { "Gulab Jamun", CAT_DESSERT, 80, 1, 8, "Milk dumplings in sugar syrup" },
    { "Kheer", CAT_DESSERT, 90, 1, 10, "Rice pudding" },
    { "Veg Thali Combo", CAT_COMBO, 350, 1, 25, "Dal, paneer, aloo, rice, bread" },
    { "Biryani and Beverage Combo", CAT_COMBO, 280, 1, 25, "Veg biryani with masala chai" },
};

static const RecipeSeed recipes[] = {
    {1,2,150},{1,17,30},{1,8,10},{1,6,10},
    {2,3,60},{2,5,40},{2,6,25},{2,8,5},
    {3,9,150},{3,17,30},{3,8,10},{3,6,30},
    {4,2,150},{4,4,100},{4,5,50},{4,6,20},{4,11,15},{4,12,20},{4,8,8},
    {5,16,80},{5,5,30},{5,4,40},{5,6,15},{5,8,6},
    {6,9,180},{6,4,100},{6,11,20},{6,12,30},{6,8,8},{6,5,40},
    {7,10,200},{7,6,15},{7,8,5},{7,5,30},
    {8,3,90},{8,11,10},{8,7,20},
    {9,3,60},
    {10,3,90},{10,11,10},{10,8,3},
    {11,1,150},{11,5,40},{11,8,10},{11,6,20},{11,10,40},
    {12,1,150},{12,9,150},{12,5,50},{12,8,12},{12,6,25},{12,17,30},
    {13,1,150},{13,6,10},{13,8,3},
    {14,7,120},{14,14,5},{14,13,10},
    {15,7,200},{15,15,8},{15,13,15},
    {16,17,200},{16,13,20},{16,7,50},
    {17,7,100},{17,3,20},{17,13,40},{17,6,15},
    {18,7,200},{18,1,30},{18,13,30},
    {19,16,60},{19,3,90},{19,1,100},{19,2,60},{19,10,60},{19,6,20},{19,8,6},
    {20,1,150},{20,5,40},{20,8,10},{20,6,20},{20,7,120},{20,14,5},{20,13,10},
};

static const char *cust_names[10] = {
    "Aarav Sharma", "Diya Patel", "Rohan Mehta", "Ananya Iyer", "Vikram Singh",
    "Neha Gupta", "Arjun Nair", "Isha Reddy", "Karan Malhotra", "Sneha Joshi"
};

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

int demo_active(void) { return strcmp(g_data_dir, DEMO_DIR) == 0; }

static void add_coupon(const char *code, DiscType t, long long v, Money min, Money max, time_t exp, int limit, int used)
{
    Coupon c;
    memset(&c, 0, sizeof c);
    str_copy(c.code, sizeof c.code, code);
    c.type = t; c.value = v; c.min_order = min; c.max_discount = max; c.expiry = exp; c.limit = limit; c.used = used; c.active = 1;
    coupon_add(&c);
}

Err demo_seed_starter(void)
{
    if (app.menu.n != 0) return ERR_STATE;
    time_t now = time(NULL);
    for (size_t i = 0; i < ARRAY_LEN(ings); i++) {
        const IngSeed *s = &ings[i];
        ing_add(s->name, s->unit, s->qty, s->min, s->cost, s->supplier, s->expiry_days ? now + (time_t)s->expiry_days * 86400 : 0, NULL);
    }
    for (size_t i = 0; i < ARRAY_LEN(dishes); i++) {
        const MenuSeed *s = &dishes[i];
        menu_add(s->name, s->cat, s->desc, (Money)s->rupees * 100, 100, s->prep, s->veg, NULL);
    }
    for (size_t i = 0; i < ARRAY_LEN(recipes); i++) recipe_set(recipes[i].item, recipes[i].ing, recipes[i].qty);
    add_coupon("WELCOME10", DISC_PERCENT, 10, 30000, 10000, now + 365 * 86400L, 100, 0);
    add_coupon("FLAT100", DISC_FIXED, 10000, 80000, 0, now + 365 * 86400L, 50, 0);
    add_coupon("FEAST20", DISC_PERCENT, 20, 150000, 40000, now + 365 * 86400L, 20, 0);
    add_coupon("EXPIRED5", DISC_PERCENT, 5, 0, 0, now - 30 * 86400L, 10, 0);
    add_coupon("ONCE50", DISC_FIXED, 5000, 20000, 0, now + 365 * 86400L, 1, 1);
    return OK;
}

/* Small deterministic generator so the demo data is identical on every machine. */
static unsigned long rng_state;
static unsigned rnd(unsigned n)
{
    rng_state = (rng_state * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
    return (unsigned)((rng_state >> 8) % n);
}

static void fill_detail(PayDetail *d, PayMethod m, Money total)
{
    memset(d, 0, sizeof *d);
    if (m == PAY_CASH) d->cash.tendered = ((total + 9999) / 10000) * 10000;
    else if (m == PAY_UPI) str_copy(d->upi.upi_id, sizeof d->upi.upi_id, "guest@upi");
    else str_copy(d->card.last4, sizeof d->card.last4, "4242");
}

static void log_consumption(const Order *o, time_t when)
{
    for (const OrderItem *it = o->head; it; it = it->next)
        for (size_t r = 0; r < app.recipes.n; r++)
            if (app.recipes.v[r].item_id == it->item_id)
                inventory_log(app.recipes.v[r].ing_id, -(app.recipes.v[r].qty * it->qty), o->id, "ORDER", when);
}

static void make_history(void)
{
    time_t now = time(NULL);
    rng_state = 20260101UL;
    for (int i = 0; i < 30; i++) {
        int days_ago = 14 - i / 2;
        time_t t;
        if (days_ago == 0) t = now - (time_t)(1 + rnd(3)) * 3600;
        else t = day_add(day_start(now), -days_ago) + (time_t)(12 + rnd(10)) * 3600 + (time_t)rnd(60) * 60;
        int cust = rnd(10) < 6 ? 1 + (int)rnd(9) : 0;           /* customer 10 stays brand new for scenario C */
        OrderType type = rnd(10) < 3 ? ORD_TAKEAWAY : ORD_DINE_IN;
        int table = type == ORD_DINE_IN ? 1 + (int)rnd(10) : 0, oid;
        if (order_create(type, cust, table, 1 + (int)rnd(table ? 2 : 1), &oid) != OK) continue;
        int lines = 1 + (int)rnd(4);
        for (int k = 0; k < lines; k++) order_add_item(oid, 1 + (int)rnd(20), 1 + (int)rnd(3));
        Order *o = order_find(oid);
        o->created = t; o->updated = t;
        if (!o->head || i == 7 || i == 19) { order_cancel(oid); order_find(oid)->updated = t; continue; }
        if (cust && order_subtotal(o) >= 30000 && rnd(5) == 0) billing_set_coupon(oid, "WELCOME10");
        o->status = ST_SERVED; o->confirmed_at = t + 60; o->stock_deducted = 1;
        log_consumption(o, t + 60);
        Bill b;
        billing_compute(o, &b);
        PayMethod m = (PayMethod)rnd(3);
        PayDetail d;
        fill_detail(&d, m, b.total);
        billing_pay_at(oid, m, &d, t + 45 * 60, NULL);
    }
}

Err demo_reset(void)
{
    if (!demo_active()) return ERR_DENIED;        /* never touch real data */
    Session keep = app.session;
    app_free();
    app_init();
    app.session = keep;
    auth_seed_defaults();
    table_create_defaults(10);
    demo_seed_starter();
    for (int i = 0; i < 10; i++) {
        char phone[16];
        snprintf(phone, sizeof phone, "98765000%02d", i + 1);
        customer_register(cust_names[i], phone, NULL);
    }
    make_history();
    return storage_save_all() == 0 ? OK : ERR_IO;
}

/* ------------------------------ scenarios ------------------------------ */

static int s_pause = 0;

static void banner(char id, const char *title)
{
    char t[96];
    snprintf(t, sizeof t, "SCENARIO %c: %s", id, title);
    ui_title(t);
}

static void step(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("%s>>%s ", col(CL_CYAN), col(CL_RESET));
    vprintf(fmt, ap);
    putchar('\n');
    va_end(ap);
}

static void gap(void) { if (s_pause) ui_pause(); }

static int add(int oid, int item, int qty)
{
    Err e = order_add_item(oid, item, qty);
    const MenuItem *m = menu_find(item);
    if (e == OK) step("Added %d x %s", qty, m ? m->name : "?");
    else ui_err("%s", order_reason()[0] ? order_reason() : err_text(e));
    return e == OK;
}

static void advance_to(int oid, OrderStatus target)
{
    while (order_find(oid)->status < target) {
        Err e = kitchen_advance(oid);
        if (e != OK) { ui_err("%s", order_reason()[0] ? order_reason() : err_text(e)); return; }
        step("Kitchen: ORD%d -> %s", oid, status_name(order_find(oid)->status));
    }
}

static void show_bill(int oid)
{
    Bill b;
    if (billing_generate(oid, &b) == OK) { printf("\n"); billing_print_bill(order_find(oid), &b, stdout); }
}

static int pay_and_receipt(int oid, PayMethod m)
{
    Bill b;
    billing_compute(order_find(oid), &b);
    PayDetail d;
    fill_detail(&d, m, b.total);
    int pid;
    Err e = billing_pay(oid, m, &d, &pid);
    if (e != OK) { ui_err("Payment failed: %s", err_text(e)); return 0; }
    const Payment *p = payment_find(pid);
    step("Paid by %s. Receipt %s", method_name(m), p->receipt_id);
    printf("\n");
    billing_print_receipt(order_find(oid), p, stdout);
    char path[260];
    if (billing_save_receipt(p, path, sizeof path) == OK) step("Receipt file saved: %s", path);
    return 1;
}

static int quick_order(OrderType t, int cust, int table, int guests, const int *items, const int *qtys, int n, PayMethod m)
{
    int oid;
    if (order_create(t, cust, table, guests, &oid) != OK) return 0;
    for (int i = 0; i < n; i++) order_add_item(oid, items[i], qtys[i]);
    if (order_confirm(oid) != OK) return 0;
    while (order_find(oid)->status < ST_SERVED) kitchen_advance(oid);
    Bill b;
    billing_compute(order_find(oid), &b);
    PayDetail d;
    fill_detail(&d, m, b.total);
    billing_pay(oid, m, &d, NULL);
    return oid;
}

static void scenario_a(void)
{
    banner('A', "NORMAL DINE-IN");
    step("Table 5 is %s.", table_status_name(table_find(5)->status));
    int oid;
    order_create(ORD_DINE_IN, 0, 5, 4, &oid);
    step("Order ORD%d created for table 5 (4 guests). Table is now %s.", oid, table_status_name(table_find(5)->status));
    add(oid, 1, 2); add(oid, 8, 4); add(oid, 11, 1);
    order_print(order_find(oid));
    long long paneer = ing_find(2)->qty;
    Err e = order_confirm(oid);
    step("Confirm: %s. Paneer stock %lld g -> %lld g.", err_text(e), paneer, ing_find(2)->qty);
    advance_to(oid, ST_SERVED);
    show_bill(oid);
    pay_and_receipt(oid, PAY_CASH);
    step("Order is %s and table 5 is %s.", status_name(order_find(oid)->status), table_status_name(table_find(5)->status));
}

static void scenario_b(void)
{
    banner('B', "TAKEAWAY");
    int oid;
    order_create(ORD_TAKEAWAY, 0, 0, 0, &oid);
    step("Takeaway order ORD%d created (no table needed).", oid);
    add(oid, 14, 2); add(oid, 2, 1); add(oid, 17, 2);
    order_confirm(oid);
    advance_to(oid, ST_READY);
    show_bill(oid);
    pay_and_receipt(oid, PAY_UPI);
}

static void scenario_c(void)
{
    banner('C', "PROMOTIONAL DISCOUNT");
    const Customer *c = customer_find(10);
    step("Customer %s is new (%d visits): the first-order offer applies automatically.", c->name, c->visits);
    int oid;
    order_create(ORD_TAKEAWAY, 10, 0, 0, &oid);
    add(oid, 6, 1); add(oid, 10, 2);
    order_confirm(oid);
    advance_to(oid, ST_SERVED);
    Err e = billing_set_coupon(oid, "EXPIRED5");
    step("Trying coupon EXPIRED5: %s.", coupon_err_text(e));
    e = billing_set_coupon(oid, "WELCOME10");
    step("Trying coupon WELCOME10: %s.", coupon_err_text(e));
    show_bill(oid);
    pay_and_receipt(oid, PAY_CARD);
    e = billing_set_coupon(order_find(oid)->id, "WELCOME10");
    step("Changing the coupon on the paid order: %s (bill is locked).", err_text(e));
}

static void scenario_d(void)
{
    banner('D', "INVENTORY SHORTAGE");
    ing_find(2)->qty = 200;
    step("Paneer stock reduced to 200 g (a Paneer Butter Masala needs 150 g).");
    menu_set_available(18, 0);
    step("Kheer has been switched off by the manager.");
    int oid;
    order_create(ORD_TAKEAWAY, 0, 0, 0, &oid);
    step("Attempt 1: two Paneer Butter Masala (needs 300 g).");
    add(oid, 4, 2);
    step("Attempt 2: Kheer (unavailable).");
    add(oid, 18, 1);
    step("Attempt 3: quantity 0 and quantity 100.");
    Err e1 = order_add_item(oid, 4, 0), e2 = order_add_item(oid, 4, 100);
    step("Results: %s / %s.", err_text(e1), err_text(e2));
    step("Attempt 4: one Paneer Butter Masala (allowed).");
    add(oid, 4, 1);
    order_confirm(oid);
    step("After confirming, paneer left: %lld g.", ing_find(2)->qty);
    ui_heading("LOW-STOCK ALERTS");
    inventory_print_low_alerts();
}

static void scenario_e(void)
{
    banner('E', "HIGH-VALUE ORDER");
    int oid;
    order_create(ORD_DINE_IN, 5, 8, 8, &oid);
    step("Party of 8 at table 8 (capacity %d).", table_find(8)->capacity);
    add(oid, 12, 6); add(oid, 6, 4); add(oid, 8, 12); add(oid, 16, 8); add(oid, 17, 6);
    Err e = order_confirm(oid);
    step("Confirm: %s.", err_text(e));
    advance_to(oid, ST_SERVED);
    show_bill(oid);
    pay_and_receipt(oid, PAY_CARD);
}

static void scenario_f(void)
{
    banner('F', "ORDER CANCELLATION");
    int oid;
    order_create(ORD_DINE_IN, 0, 3, 2, &oid);
    add(oid, 1, 3); add(oid, 5, 2);
    long long p0 = ing_find(2)->qty;
    order_confirm(oid);
    long long p1 = ing_find(2)->qty;
    step("Paneer: %lld g before, %lld g after confirmation.", p0, p1);
    Err e = order_cancel(oid);
    step("Cancel: %s. Paneer restored to %lld g.", err_text(e), ing_find(2)->qty);
    step("Order kept in history with status %s; table 3 is %s.", status_name(order_find(oid)->status),
         table_status_name(table_find(3)->status));
    void *row[1] = { order_find(oid) };
    order_print_rows(row, 1);
    step("Stock movement log now shows ORDER and RESTORE entries for ORD%d.", oid);
}

static void scenario_g(void)
{
    banner('G', "ANALYTICS");
    time_t today = day_start(time(NULL));
    Money before = analytics_revenue(today, day_add(today, 1));
    char b1[32], b2[32];
    fmt_money(before, b1, sizeof b1);
    step("Today's revenue before: %s", b1);
    int i1[] = { 1, 8 }, q1[] = { 4, 8 };
    int i2[] = { 12, 16 }, q2[] = { 3, 3 };
    int i3[] = { 19, 14 }, q3[] = { 2, 4 };
    quick_order(ORD_DINE_IN, 0, 1, 2, i1, q1, 2, PAY_CASH);
    quick_order(ORD_TAKEAWAY, 2, 0, 0, i2, q2, 2, PAY_UPI);
    quick_order(ORD_DINE_IN, 3, 4, 4, i3, q3, 2, PAY_CARD);
    step("Three more orders created, served and paid.");
    fmt_money(analytics_revenue(today, day_add(today, 1)), b2, sizeof b2);
    step("Today's revenue after: %s", b2);
    analytics_print_overview();
    analytics_print_top_items(5);
    char path[300];
    if (report_generate(0, 0, 0, path, sizeof path) == OK) step("Daily sales report written to %s", path);
    if (report_generate(5, 1, 0, path, sizeof path) == OK) step("Popular items CSV written to %s", path);
}

void demo_run_scenario(char which)
{
    if (!demo_active()) { ui_err("Scenarios only run in demo mode (start with --demo)."); return; }
    if (which < 'A' || which > 'G') return;
    demo_reset();
    switch (which) {
    case 'A': scenario_a(); break;
    case 'B': scenario_b(); break;
    case 'C': scenario_c(); break;
    case 'D': scenario_d(); break;
    case 'E': scenario_e(); break;
    case 'F': scenario_f(); break;
    default:  scenario_g(); break;
    }
    storage_save_all();
    gap();
}

void demo_run_all(void)
{
    for (char c = 'A'; c <= 'G'; c++) demo_run_scenario(c);
}

void demo_ui(void)
{
    if (!auth_allowed(PERM_SETTINGS)) return;
    if (!demo_active()) {
        ui_info("Demo mode uses a separate folder (%s/); your real data in %s/ is not touched.", DEMO_DIR, g_data_dir);
        if (!confirm("Switch to demo data now?")) return;
        if (storage_switch_dir(DEMO_DIR) < 0) { ui_err("Could not save current data; staying in live mode."); return; }
        if (app.menu.n == 0) demo_reset();
        ui_ok("Demo mode active. Use this menu to return to live data.");
    }
    s_pause = 1;
    for (;;) {
        ui_heading("DEMO MODE (fictional data)");
        printf("1. Reset demo data\nA-G scenarios: 2.A Dine-in 3.B Takeaway 4.C Coupon 5.D Shortage\n"
               "               6.E High-value 7.F Cancellation 8.G Analytics\n9. Run all scenarios\n"
               "10. Return to live data\n0. Back (stay in demo mode)\n");
        int c = read_int("Enter your choice: ", 0, 10);
        if (c == 0) break;
        if (c == 1) { if (confirm("Rebuild the demo data? Only demo files are replaced")) { demo_reset(); ui_ok("Demo data reset."); } }
        else if (c >= 2 && c <= 8) demo_run_scenario((char)('A' + c - 2));
        else if (c == 9) demo_run_all();
        else {
            if (storage_switch_dir("data") < 0) ui_err("Could not switch.");
            else ui_ok("Back to live data.");
            break;
        }
    }
    s_pause = 0;
}
