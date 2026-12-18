/* test_main.c - automated tests. Build and run with:  make test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "billing.h"
#include "customer.h"
#include "demo.h"
#include "discount.h"
#include "inventory.h"
#include "kitchen.h"
#include "menu.h"
#include "order.h"
#include "reports.h"
#include "search.h"
#include "storage.h"
#include "table.h"
#include "validation.h"

static int g_checks = 0, g_failed = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failed++; printf("    FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { long long a_ = (long long)(a), b_ = (long long)(b); g_checks++; \
    if (a_ != b_) { g_failed++; printf("    FAIL line %d: %s == %s (got %lld, expected %lld)\n", __LINE__, #a, #b, a_, b_); } } while (0)

/* ---- helpers ---- */
static void fresh(void)
{
    str_copy(g_data_dir, sizeof g_data_dir, "tests/tmp_data");
    str_copy(g_report_dir, sizeof g_report_dir, "tests/tmp_reports");
    g_storage_quiet = 1;
    g_plain = 1;
    make_dir("tests/tmp_data");
    app_free();
    app_init();
    auth_seed_defaults();
    table_create_defaults(10);
    demo_seed_starter();
    customer_register("Test Customer", "9000000001", NULL);
    customer_register("Second Customer", "9000000002", NULL);
}

static void no_auto_discounts(void)
{
    app.settings.tier1_min = app.settings.tier2_min = 1000000000LL;
    app.settings.first_order_pct = 0;
}

static int new_order(OrderType t, int cust, int table)
{
    int id = 0;
    order_create(t, cust, table, t == ORD_DINE_IN ? 2 : 0, &id);
    return id;
}

static int order_with(int cust, int item, int qty)
{
    int id = new_order(ORD_TAKEAWAY, cust, 0);
    order_add_item(id, item, qty);
    return id;
}

static void serve(int oid)
{
    while (order_find(oid)->status < ST_SERVED) kitchen_advance(oid);
}

static PayDetail cash(Money m) { PayDetail d; memset(&d, 0, sizeof d); d.cash.tendered = m; return d; }

static int g_tests = 0;
#define RUN(fn) do { int before = g_failed; fn(); g_tests++; printf("  [%s] %s\n", g_failed == before ? "PASS" : "FAIL", #fn); } while (0)

/* ---- tests ---- */
static void test_authentication(void)
{
    fresh();
    CHECK(auth_login("admin", "admin123") != NULL);
    CHECK_EQ(app.session.role, ROLE_ADMIN);
    CHECK(auth_login("admin", "wrong") == NULL);
    CHECK(auth_login("nobody", "admin123") == NULL);
    CHECK(auth_login("cashier", "cashier123") != NULL);
    CHECK_EQ(app.session.role, ROLE_CASHIER);
    CHECK(!auth_can(ROLE_CASHIER, PERM_MENU_EDIT));
    CHECK(auth_can(ROLE_MANAGER, PERM_MENU_AVAIL));
    CHECK(!auth_can(ROLE_MANAGER, PERM_USERS));
    CHECK(auth_can(ROLE_ADMIN, PERM_USERS));
    CHECK_EQ(auth_add_user("waiter1", "secret1", ROLE_CASHIER), OK);
    CHECK_EQ(auth_add_user("WAITER1", "secret1", ROLE_CASHIER), ERR_DUPLICATE);
    CHECK_EQ(auth_add_user("x", "secret1", ROLE_CASHIER), ERR_INVALID);
    CHECK_EQ(auth_add_user("shortpw", "123", ROLE_CASHIER), ERR_INVALID);
    CHECK_EQ(auth_set_active("waiter1", 0), OK);
    CHECK(auth_login("waiter1", "secret1") == NULL);
    CHECK_EQ(auth_set_active("admin", 0), ERR_STATE);       /* last admin is protected */
    CHECK(auth_hash("a", "b") != auth_hash("a", "c"));
}

static void test_menu_creation(void)
{
    fresh();
    size_t before = app.menu.n;
    int id;
    CHECK_EQ(menu_add("Masala Dosa", CAT_MAIN, "Crispy dosa", 12000, 50, 10, 1, &id), OK);
    CHECK_EQ(app.menu.n, before + 1);
    CHECK_EQ(menu_add("masala dosa", CAT_MAIN, "dup", 12000, 50, 10, 1, NULL), ERR_DUPLICATE);
    CHECK_EQ(menu_add("Bad Price", CAT_MAIN, "", 0, 5, 10, 1, NULL), ERR_INVALID);
    CHECK_EQ(menu_add("Bad|Name", CAT_MAIN, "", 100, 5, 10, 1, NULL), ERR_INVALID);
    CHECK_EQ(menu_update(id, "Masala Dosa", "Updated", 13000, 40, 12), OK);
    CHECK_EQ(menu_find(id)->price, 13000);
    CHECK_EQ(menu_update(id, "Paneer Tikka", "x", 100, 1, 1), ERR_DUPLICATE);
    CHECK_EQ(menu_set_available(id, 0), OK);
    CHECK_EQ(menu_deactivate(id), OK);
    CHECK_EQ(menu_add("Masala Dosa", CAT_MAIN, "again", 12000, 50, 10, 1, NULL), OK);  /* name free again */
}

static void test_table_assignment(void)
{
    fresh();
    CHECK_EQ(app.tables.n, 10);
    CHECK_EQ(table_reserve(1, "Mr Rao"), OK);
    CHECK_EQ(table_reserve(1, "Mrs Das"), ERR_STATE);           /* double booking blocked */
    CHECK_EQ(table_occupy(1, 2, 0), OK);                        /* reserved -> seated */
    CHECK_EQ(table_occupy(1, 2, 0), ERR_STATE);
    CHECK_EQ(table_occupy(2, 9, 0), ERR_LIMIT);                 /* capacity 2 */
    int a = new_order(ORD_DINE_IN, 0, 3);
    CHECK(a != 0);
    CHECK_EQ(order_create(ORD_DINE_IN, 0, 3, 2, NULL), ERR_STATE);
    CHECK_EQ(table_release(3), ERR_STATE);                      /* active order */
    CHECK_EQ(order_cancel(a), OK);
    CHECK_EQ(table_find(3)->status, TBL_AVAILABLE);
    CHECK_EQ(table_add(6, NULL), OK);
    CHECK_EQ(app.tables.n, 11);
}

static void test_order_creation(void)
{
    fresh();
    int t = new_order(ORD_TAKEAWAY, 0, 0);
    CHECK_EQ(t, 1001);
    CHECK_EQ(order_find(t)->table_id, 0);
    int d = new_order(ORD_DINE_IN, 1, 4);
    CHECK_EQ(d, 1002);
    CHECK_EQ(table_find(4)->order_id, 1002);
    CHECK_EQ(order_create(ORD_TAKEAWAY, 99, 0, 0, NULL), ERR_NOT_FOUND);
    CHECK_EQ(order_create(ORD_DINE_IN, 0, 999, 2, NULL), ERR_NOT_FOUND);
    CHECK_EQ(order_add_item(t, 1, 2), OK);
    CHECK_EQ(order_add_item(t, 1, 1), OK);                      /* same line grows */
    CHECK_EQ(order_item_count(order_find(t)), 3);
    CHECK_EQ(order_subtotal(order_find(t)), 3 * 20000);
}

static void test_quantity_modification(void)
{
    fresh();
    int o = order_with(0, 8, 2);
    CHECK_EQ(order_set_qty(o, 8, 5), OK);
    CHECK_EQ(order_item_count(order_find(o)), 5);
    CHECK_EQ(order_set_qty(o, 8, 100), ERR_INVALID);
    CHECK_EQ(order_set_qty(o, 11, 1), ERR_NOT_FOUND);
    CHECK_EQ(order_add_item(o, 8, 95), ERR_LIMIT);
    CHECK_EQ(order_confirm(o), OK);
    long long flour = ing_find(3)->qty;
    CHECK_EQ(order_set_qty(o, 8, 3), OK);                       /* stock returns for the 2 removed */
    CHECK_EQ(ing_find(3)->qty, flour + 2 * 90);
    CHECK_EQ(order_add_item(o, 9, 1), OK);                      /* new line on confirmed order deducts */
    CHECK_EQ(ing_find(3)->qty, flour + 2 * 90 - 60);
    CHECK_EQ(order_set_qty(o, 8, 0), OK);                       /* remove line */
    CHECK_EQ(order_item_count(order_find(o)), 1);
    CHECK_EQ(kitchen_advance(o), OK);                           /* PREPARING */
    CHECK_EQ(order_add_item(o, 9, 1), ERR_STATE);               /* too late to change */
}

static void test_invalid_orders(void)
{
    fresh();
    int o = new_order(ORD_TAKEAWAY, 0, 0);
    CHECK_EQ(order_add_item(o, 1, 0), ERR_INVALID);
    CHECK_EQ(order_add_item(o, 1, -3), ERR_INVALID);
    CHECK_EQ(order_add_item(o, 1, 100), ERR_INVALID);
    CHECK_EQ(order_add_item(o, 9999, 1), ERR_NOT_FOUND);
    CHECK_EQ(order_add_item(5555, 1, 1), ERR_NOT_FOUND);
    menu_set_available(1, 0);
    CHECK_EQ(order_add_item(o, 1, 1), ERR_STATE);               /* unavailable */
    menu_set_available(1, 1);
    menu_find(1)->qty = 2;
    CHECK_EQ(order_add_item(o, 1, 3), ERR_STOCK);               /* sold out */
    CHECK_EQ(order_confirm(o), ERR_INVALID);                    /* empty order */
    menu_deactivate(2);
    CHECK_EQ(order_add_item(o, 2, 1), ERR_NOT_FOUND);
    CHECK_EQ(order_cancel(o), OK);
    CHECK_EQ(order_cancel(o), ERR_STATE);                       /* already closed */
}

static void test_billing_calculations(void)
{
    fresh();
    no_auto_discounts();
    int o = new_order(ORD_DINE_IN, 0, 5);
    order_add_item(o, 1, 2);     /* Paneer Tikka 2 x 200 */
    order_add_item(o, 8, 4);     /* Butter Naan  4 x 40  */
    order_add_item(o, 11, 1);    /* Veg Biryani  1 x 220 */
    CHECK_EQ(billing_set_manual(o, DISC_FIXED, 5000, ROLE_ADMIN), OK);
    Bill b;
    CHECK_EQ(billing_generate(o, &b), OK);
    CHECK_EQ(b.subtotal, 78000);
    CHECK_EQ(b.total_disc, 5000);
    CHECK_EQ(b.taxable, 73000);
    CHECK_EQ(b.tax, 3650);          /* the Rs.36.50 example from the specification */
    CHECK_EQ(b.total, 76650);       /* Rs.766.50 */
    char buf[40];
    fmt_money(b.total, buf, sizeof buf);
    CHECK(strcmp(buf, "Rs.766.50") == 0);
    fmt_money(78000, buf, sizeof buf);
    CHECK(strcmp(buf, "Rs.780") == 0);
    fmt_money(123456789, buf, sizeof buf);
    CHECK(strcmp(buf, "Rs.1,234,567.89") == 0);
    Money m;
    CHECK(parse_money("99.5", &m) && m == 9950);
    CHECK(!parse_money("1.234", &m));
    CHECK(!parse_money("-5", &m));
    CHECK(!parse_money("abc", &m));
    CHECK(!parse_money(".", &m));
    CHECK_EQ(order_find(o)->billed, 1);
}

static void test_gst_calculations(void)
{
    fresh();
    no_auto_discounts();
    CHECK_EQ(bp_of(10, 500), 1);        /* 0.5 paise rounds up */
    CHECK_EQ(bp_of(9, 500), 0);
    CHECK_EQ(bp_of(100000, 500), 5000);
    int o = order_with(0, 8, 1);        /* Rs.40 */
    Bill b;
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.tax, 200);
    app.settings.gst_bp = 1800;         /* configurable rate */
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.tax, 720);
    CHECK_EQ(b.total, 4720);
    app.settings.gst_bp = 0;
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.tax, 0);
    CHECK_EQ(b.total, 4000);
}

static void test_discount_calculations(void)
{
    fresh();
    Bill b;
    int o = order_with(0, 8, 12);                 /* exactly Rs.480: no tier */
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.auto_disc, 0);
    o = order_with(0, 8, 13);                     /* Rs.520: 10% */
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.auto_disc, 5200);
    o = order_with(0, 1, 5);                      /* Rs.1000 exactly: still tier 1 */
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.auto_disc, 10000);
    o = order_with(0, 1, 6);                      /* Rs.1200: 15% */
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.auto_disc, 18000);
    /* first-order offer for a new registered customer beats the lower tier */
    o = order_with(1, 8, 13);
    app.settings.first_order_pct = 20;
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.auto_disc, 10400);
    app.settings.first_order_pct = 10;
    /* manual discounts and authority */
    no_auto_discounts();
    o = order_with(0, 1, 5);                      /* Rs.1000 */
    CHECK_EQ(billing_set_manual(o, DISC_PERCENT, 10, ROLE_CASHIER), ERR_DENIED);
    CHECK_EQ(billing_set_manual(o, DISC_PERCENT, 25, ROLE_MANAGER), ERR_DENIED);
    CHECK_EQ(billing_set_manual(o, DISC_PERCENT, 20, ROLE_MANAGER), OK);
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.manual_disc, 20000);
    CHECK_EQ(billing_set_manual(o, DISC_FIXED, 1000000, ROLE_ADMIN), ERR_INVALID);   /* more than the bill */
    CHECK_EQ(billing_set_manual(o, DISC_PERCENT, 100, ROLE_ADMIN), OK);
    billing_compute(order_find(o), &b);
    CHECK_EQ(b.total, 0);                         /* discounts can never push the bill below zero */
    CHECK_EQ(billing_set_manual(o, DISC_NONE, 0, ROLE_ADMIN), OK);
}

static void test_coupon_validation(void)
{
    fresh();
    no_auto_discounts();
    Money d;
    time_t now = time(NULL);
    CHECK_EQ(coupon_validate(coupon_find("welcome10"), 50000, 0, now, &d), OK);
    CHECK_EQ(d, 5000);
    CHECK_EQ(coupon_validate(coupon_find("WELCOME10"), 200000, 0, now, &d), OK);
    CHECK_EQ(d, 10000);                                              /* capped */
    CHECK_EQ(coupon_validate(coupon_find("WELCOME10"), 20000, 0, now, &d), ERR_STATE);   /* below minimum */
    CHECK_EQ(coupon_validate(coupon_find("EXPIRED5"), 50000, 0, now, &d), ERR_EXPIRED);
    CHECK_EQ(coupon_validate(coupon_find("ONCE50"), 50000, 0, now, &d), ERR_LIMIT);
    CHECK_EQ(coupon_validate(coupon_find("FLAT100"), 90000, 0, now, &d), OK);
    CHECK_EQ(d, 10000);
    coupon_find("FLAT100")->active = 0;
    CHECK_EQ(coupon_validate(coupon_find("FLAT100"), 90000, 0, now, &d), ERR_EXPIRED);
    CHECK(coupon_find("NOPE") == NULL);
    int o = order_with(1, 1, 3);                                     /* Rs.600 */
    CHECK_EQ(billing_set_coupon(o, "NOPE"), ERR_NOT_FOUND);
    CHECK_EQ(billing_set_coupon(o, "welcome10"), OK);
    CHECK(strcmp(order_find(o)->coupon, "WELCOME10") == 0);
    order_confirm(o); serve(o);
    PayDetail pd = cash(100000);
    CHECK_EQ(billing_pay(o, PAY_CASH, &pd, NULL), OK);
    CHECK_EQ(coupon_find("WELCOME10")->used, 1);
    int o2 = order_with(1, 1, 3);                                    /* same customer, same coupon */
    CHECK_EQ(billing_set_coupon(o2, "WELCOME10"), ERR_DUPLICATE);
    int o3 = order_with(2, 1, 3);                                    /* a different customer may use it */
    CHECK_EQ(billing_set_coupon(o3, "WELCOME10"), OK);
    CHECK_EQ(coupon_add(coupon_find("FEAST20")), ERR_DUPLICATE);
    Coupon bad; memset(&bad, 0, sizeof bad);
    str_copy(bad.code, sizeof bad.code, "BAD CODE"); bad.type = DISC_PERCENT; bad.value = 10;
    CHECK_EQ(coupon_add(&bad), ERR_INVALID);
}

static void test_inventory_deduction(void)
{
    fresh();
    long long paneer = ing_find(2)->qty, tomato = ing_find(4)->qty, onion = ing_find(5)->qty, oil = ing_find(6)->qty;
    int o = order_with(0, 4, 2);                 /* Paneer Butter Masala x2 */
    CHECK_EQ(order_confirm(o), OK);
    CHECK_EQ(ing_find(2)->qty, paneer - 300);
    CHECK_EQ(ing_find(4)->qty, tomato - 200);
    CHECK_EQ(ing_find(5)->qty, onion - 100);
    CHECK_EQ(ing_find(6)->qty, oil - 40);
    CHECK_EQ(menu_find(4)->qty, 98);
    CHECK_EQ(order_confirm(o), ERR_STATE);       /* never deducted twice */
    /* shortage: not enough paneer -> refused, nothing changes */
    ing_find(2)->qty = 200;
    int o2 = new_order(ORD_TAKEAWAY, 0, 0);
    CHECK_EQ(order_add_item(o2, 4, 2), ERR_STOCK);
    CHECK(strstr(order_reason(), "Paneer") != NULL);
    CHECK_EQ(ing_find(2)->qty, 200);
    /* two dishes share onions: only the combined check can catch it */
    fresh();
    ing_find(5)->qty = 100;
    int o3 = new_order(ORD_TAKEAWAY, 0, 0);
    CHECK_EQ(order_add_item(o3, 2, 2), OK);      /* 80 g onions */
    CHECK_EQ(order_add_item(o3, 5, 1), OK);      /* +30 g, each line fits on its own */
    CHECK_EQ(order_confirm(o3), ERR_STOCK);
    CHECK_EQ(ing_find(5)->qty, 100);
    CHECK_EQ(order_find(o3)->status, ST_CREATED);
    CHECK_EQ(inventory_purchase(5, 500), OK);
    CHECK_EQ(order_confirm(o3), OK);
    CHECK(ing_find(5)->qty >= 0);
    CHECK_EQ(ing_find(5)->qty, 600 - 110);
    CHECK(inventory_low_count() > 0);
}

static void test_inventory_restoration(void)
{
    fresh();
    long long paneer = ing_find(2)->qty;
    int portions = menu_find(1)->qty;
    int o = order_with(0, 1, 3);
    order_confirm(o);
    CHECK_EQ(ing_find(2)->qty, paneer - 450);
    size_t moves = app.moves.n;
    CHECK_EQ(order_cancel(o), OK);
    CHECK_EQ(ing_find(2)->qty, paneer);
    CHECK_EQ(menu_find(1)->qty, portions);
    CHECK(app.moves.n > moves);                  /* movement history records the restore */
    CHECK_EQ(app.moves.v[app.moves.n - 1].delta > 0, 1);
    CHECK_EQ(order_find(o)->status, ST_CANCELLED);
    CHECK(order_find(o) != NULL);                /* history preserved */
    /* once cooking has started, stock is not given back */
    int o2 = order_with(0, 1, 1);
    order_confirm(o2);
    kitchen_advance(o2);
    long long after = ing_find(2)->qty;
    CHECK_EQ(order_cancel(o2), OK);
    CHECK_EQ(ing_find(2)->qty, after);
    /* ready food cannot be cancelled */
    int o3 = order_with(0, 1, 1);
    order_confirm(o3); kitchen_advance(o3); kitchen_advance(o3);
    CHECK_EQ(order_cancel(o3), ERR_STATE);
}

static void test_payment_processing(void)
{
    fresh();
    no_auto_discounts();
    int o = order_with(1, 11, 1);                 /* Rs.220 -> total Rs.231 */
    PayDetail d = cash(100000);
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, NULL), ERR_STATE);     /* not confirmed yet */
    order_confirm(o);
    d = cash(20000);
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, NULL), ERR_INVALID);   /* not enough cash */
    d = cash(25000);
    int pid;
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, &pid), OK);
    CHECK_EQ(payment_find(pid)->amount, 23100);
    CHECK_EQ(payment_find(pid)->detail.cash.change, 1900);
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, NULL), ERR_DUPLICATE); /* duplicate payment blocked */
    CHECK_EQ(app.payments.n, 1);
    CHECK_EQ(customer_find(1)->visits, 1);
    CHECK_EQ(customer_find(1)->spent, 23100);
    CHECK_EQ(customer_find(1)->points, 2);                       /* 1 point per Rs.100 */
    CHECK_EQ(order_find(o)->status, ST_CONFIRMED);               /* not served yet */
    serve(o);
    CHECK_EQ(kitchen_advance(o), OK);                            /* now it can complete */
    CHECK_EQ(order_find(o)->status, ST_COMPLETED);
    /* UPI and card validation */
    int o2 = order_with(0, 8, 1); order_confirm(o2);
    PayDetail u; memset(&u, 0, sizeof u);
    str_copy(u.upi.upi_id, sizeof u.upi.upi_id, "nobank");
    CHECK_EQ(billing_pay(o2, PAY_UPI, &u, NULL), ERR_INVALID);
    str_copy(u.upi.upi_id, sizeof u.upi.upi_id, "guest@upi");
    CHECK_EQ(billing_pay(o2, PAY_UPI, &u, &pid), OK);
    CHECK(strncmp(payment_find(pid)->detail.upi.txn, "UPI", 3) == 0);
    int o3 = order_with(0, 8, 1); order_confirm(o3);
    PayDetail c; memset(&c, 0, sizeof c);
    str_copy(c.card.last4, sizeof c.card.last4, "12x4");
    CHECK_EQ(billing_pay(o3, PAY_CARD, &c, NULL), ERR_INVALID);
    str_copy(c.card.last4, sizeof c.card.last4, "1234");
    CHECK_EQ(billing_pay(o3, PAY_CARD, &c, &pid), OK);
    /* loyalty redemption */
    customer_find(2)->points = 50;
    int o4 = order_with(2, 11, 1); order_confirm(o4);
    CHECK_EQ(billing_set_redeem(o4, 51), ERR_STOCK);
    CHECK_EQ(billing_set_redeem(o4, 20), OK);
    Bill b; billing_compute(order_find(o4), &b);
    CHECK_EQ(b.loyalty_disc, 2000);
    d = cash(100000);
    CHECK_EQ(billing_pay(o4, PAY_CASH, &d, &pid), OK);
    CHECK_EQ(customer_find(2)->points, 50 - 20 + payment_find(pid)->points_earned);
    /* refunds keep the original record */
    size_t n = app.payments.n;
    CHECK_EQ(billing_refund(pid, "Customer complaint"), OK);
    CHECK_EQ(app.payments.n, n);
    CHECK_EQ(payment_find(pid)->status, PAYST_REFUNDED);
    CHECK_EQ(billing_refund(pid, "again"), ERR_DUPLICATE);
    CHECK_EQ(billing_refund(pid + 1000, "x"), ERR_NOT_FOUND);
    CHECK_EQ(customer_find(2)->points, 50);                      /* redeemed points returned, earned reversed */
    CHECK(payment_for_order(o4) == NULL);
}

static void test_receipt_generation(void)
{
    fresh();
    no_auto_discounts();
    int o = order_with(1, 1, 2);
    order_confirm(o);
    PayDetail d = cash(100000);
    int pid;
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, &pid), OK);
    const Payment *p = payment_find(pid);
    CHECK(strncmp(p->receipt_id, "RCP", 3) == 0);
    int pid2;
    int o2 = order_with(1, 1, 1); order_confirm(o2);
    billing_pay(o2, PAY_CASH, &d, &pid2);
    CHECK(strcmp(payment_find(pid)->receipt_id, payment_find(pid2)->receipt_id) != 0);   /* unique ids */
    FILE *f = tmpfile();
    CHECK(f != NULL);
    if (f) {
        billing_print_receipt(order_find(o), p, f);
        long len = ftell(f);
        rewind(f);
        char *txt = calloc((size_t)len + 1, 1);
        CHECK(txt != NULL);
        if (txt) {
            size_t got = fread(txt, 1, (size_t)len, f);
            txt[got] = '\0';
            CHECK(strstr(txt, "GRAND TOTAL") != NULL);
            CHECK(strstr(txt, p->receipt_id) != NULL);
            CHECK(strstr(txt, "Paneer Tikka") != NULL);
            free(txt);
        }
        fclose(f);
    }
    char path[300];
    CHECK_EQ(billing_save_receipt(p, path, sizeof path), OK);
    CHECK(file_exists(path));
}

static long long order_total_sum(void)
{
    long long s = 0;
    for (size_t i = 0; i < app.orders.n; i++) s += app.orders.v[i].total;
    return s;
}

static void test_file_persistence(void)
{
    fresh();
    int o = order_with(1, 1, 2);
    order_add_item(o, 8, 3);
    order_confirm(o);
    PayDetail d = cash(100000);
    billing_pay(o, PAY_CASH, &d, NULL);
    int o2 = order_with(0, 4, 1);
    order_confirm(o2);
    billing_set_coupon(o2, "FLAT100");
    app.settings.gst_bp = 1200;
    long long paneer = ing_find(2)->qty;
    size_t menu_n = app.menu.n, orders_n = app.orders.n, pay_n = app.payments.n, rec_n = app.recipes.n, mv_n = app.moves.n;
    long long total = order_total_sum();
    CHECK_EQ(storage_save_all(), 0);
    app_free();
    app_init();
    CHECK_EQ(storage_load_all(), 0);
    CHECK_EQ(app.menu.n, menu_n);
    CHECK_EQ(app.orders.n, orders_n);
    CHECK_EQ(app.payments.n, pay_n);
    CHECK_EQ(app.recipes.n, rec_n);
    CHECK_EQ(app.moves.n, mv_n);
    CHECK_EQ(order_total_sum(), total);
    CHECK_EQ(ing_find(2)->qty, paneer);
    CHECK_EQ(app.settings.gst_bp, 1200);
    CHECK_EQ(order_item_count(order_find(o)), 5);
    CHECK_EQ(order_find(o)->paid, 1);
    CHECK_EQ(payment_for_order(o)->detail.cash.tendered, 100000);
    CHECK_EQ(customer_find(1)->visits, 1);
    CHECK(auth_login("manager", "manager123") != NULL);
    CHECK_EQ(table_find(1)->status, TBL_AVAILABLE);
    CHECK(menu_find(4) != NULL);
    CHECK_EQ(storage_save_all(), 0);              /* second save creates the .bak copies */
    char p[256];
    storage_path("menu", p, sizeof p);
    strcat(p, ".bak");
    CHECK(file_exists(p));
}

static void corrupt_file(const char *name, int how)
{
    char path[256];
    storage_path(name, path, sizeof path);
    if (how == 0) {                       /* flip one digit inside a record */
        FILE *f = fopen(path, "r+");
        if (!f) return;
        char line[512];
        long pos = 0;
        fgets(line, sizeof line, f);      /* header */
        pos = ftell(f);
        fseek(f, pos + 2, SEEK_SET);
        fputc('Z', f);
        fclose(f);
    } else if (how == 1) {                /* truncate: footer lost */
        FILE *f = fopen(path, "w");
        if (f) { fputs("#RMS|menu|1\n1|Half", f); fclose(f); }
    } else {                              /* pure garbage */
        FILE *f = fopen(path, "w");
        if (f) { fputs("\x01\x02garbage\n|||\n", f); fclose(f); }
    }
}

static void test_data_corruption(void)
{
    fresh();
    size_t menu_n = app.menu.n;
    storage_save_all();
    storage_save_all();                           /* now a .bak exists */
    corrupt_file("menu", 0);
    app_free(); app_init();
    CHECK(storage_load_all() >= 1);               /* damage was noticed ... */
    CHECK_EQ(app.menu.n, menu_n);                 /* ... and repaired from the backup */
    CHECK(menu_find(1) != NULL);
    storage_save_all();
    storage_save_all();
    corrupt_file("menu", 1);
    app_free(); app_init();
    CHECK(storage_load_all() >= 1);
    CHECK_EQ(app.menu.n, menu_n);
    /* damage to both the file and its backup must not crash the program */
    char bak[256];
    storage_path("menu", bak, sizeof bak);
    corrupt_file("menu", 2);
    strcat(bak, ".bak");
    FILE *f = fopen(bak, "w");
    if (f) { fputs("not a data file", f); fclose(f); }
    app_free(); app_init();
    CHECK(storage_load_all() >= 1);
    CHECK_EQ(app.menu.n, 0);                      /* nothing readable; the rest of the data loads normally */
    CHECK(app.users.n >= 3);
    /* a missing file is not an error: defaults are created */
    char up[256];
    storage_path("users", up, sizeof up);
    remove(up);
    strcat(up, ".bak");
    remove(up);
    app_free(); app_init();
    storage_load_all();
    CHECK_EQ(app.users.n, 3);
    /* a record with a bad number is skipped */
    storage_path("customers", up, sizeof up);
    f = fopen(up, "w");
    if (f) { fputs("#RMS|customers|1\n1|Good Person|9000000009|0|0|0\n2|Bad Person|123|x|0|0\n", f); fclose(f); }
    strcat(up, ".bak"); remove(up);
    app_free(); app_init();
    storage_load_all();
    CHECK_EQ(app.customers.n, 1);
    /* unwritable folder is reported, not fatal */
    str_copy(g_data_dir, sizeof g_data_dir, "tests/does_not_exist/sub");
    CHECK(storage_save_all() != 0);
    str_copy(g_data_dir, sizeof g_data_dir, "tests/tmp_data");
}

static void test_search_and_sort(void)
{
    fresh();
    size_t n = 0;
    void *a[64], *b[64], *c[64];
    for (size_t i = 0; i < app.menu.n; i++) { a[n] = &app.menu.v[i]; b[n] = a[n]; c[n] = a[n]; n++; }
    bubble_sort(a, n, cmp_menu_price);
    insertion_sort(b, n, cmp_menu_price);
    selection_sort(c, n, cmp_menu_price);
    for (size_t i = 0; i < n; i++) {
        CHECK(a[i] == b[i]);
        CHECK(b[i] == c[i]);
        if (i) CHECK(cmp_menu_price(a[i - 1], a[i]) <= 0);
    }
    CHECK_EQ(((MenuItem *)a[0])->price, 2500);          /* Tandoori Roti is cheapest */
    insertion_sort(a, n, cmp_menu_name);
    int k = binary_search_menu_name(a, n, "kheer");     /* case-insensitive on sorted data */
    CHECK(k >= 0 && strcmp(((MenuItem *)a[k])->name, "Kheer") == 0);
    CHECK_EQ(binary_search_menu_name(a, n, "Pizza"), -1);
    for (size_t i = 0; i < app.menu.n; i++) {
        int id = app.menu.v[i].id;
        CHECK_EQ(binary_search_menu_id(app.menu.v, app.menu.n, id), linear_search_menu_id(app.menu.v, app.menu.n, id));
    }
    CHECK_EQ(binary_search_menu_id(app.menu.v, app.menu.n, 999), -1);
    CHECK_EQ(linear_search_menu_id(app.menu.v, app.menu.n, 999), -1);
    CHECK_EQ(binary_search_menu_id(app.menu.v, 0, 1), -1);
    void *found[64];
    CHECK_EQ(linear_search_menu_text("BIRYANI", found, 64), 3);        /* Veg, Chicken, Combo */
    CHECK_EQ(linear_search_menu_category(CAT_BREAD, found, 64), 3);
    /* orders and customers */
    order_with(0, 1, 1); order_with(0, 4, 3); order_with(0, 8, 1);
    for (size_t i = 0; i < app.orders.n; i++) { Order *o = &app.orders.v[i]; o->billed = 1; o->total = order_subtotal(o); }
    void *ol[8];
    size_t on = 0;
    for (size_t i = 0; i < app.orders.n; i++) ol[on++] = &app.orders.v[i];
    selection_sort(ol, on, cmp_order_total_desc);
    CHECK(((Order *)ol[0])->total >= ((Order *)ol[1])->total && ((Order *)ol[1])->total >= ((Order *)ol[2])->total);
    insertion_sort(ol, on, cmp_order_date);
    CHECK(((Order *)ol[0])->id < ((Order *)ol[2])->id);
    app.customers.v[0].spent = 100; app.customers.v[1].spent = 900;
    void *cl[2] = { &app.customers.v[0], &app.customers.v[1] };
    bubble_sort(cl, 2, cmp_customer_spent_desc);
    CHECK(((Customer *)cl[0])->id == 2);
    bubble_sort(a, 0, cmp_menu_price);                                 /* empty input is harmless */
}

static void test_kitchen_workflow(void)
{
    fresh();
    int o = order_with(0, 8, 1);
    CHECK_EQ(order_find(o)->status, ST_CREATED);
    CHECK_EQ(kitchen_advance(o), OK);  CHECK_EQ(order_find(o)->status, ST_CONFIRMED);
    CHECK_EQ(kitchen_advance(o), OK);  CHECK_EQ(order_find(o)->status, ST_PREPARING);
    CHECK_EQ(kitchen_advance(o), OK);  CHECK_EQ(order_find(o)->status, ST_READY);
    CHECK_EQ(kitchen_advance(o), OK);  CHECK_EQ(order_find(o)->status, ST_SERVED);
    CHECK_EQ(kitchen_advance(o), ERR_STATE);                 /* must be paid first */
    PayDetail d = cash(100000);
    CHECK_EQ(billing_pay(o, PAY_CASH, &d, NULL), OK);
    CHECK_EQ(order_find(o)->status, ST_COMPLETED);           /* paying a served order completes it */
    CHECK_EQ(kitchen_advance(o), ERR_STATE);
    int o2 = order_with(0, 8, 1), o3 = order_with(0, 9, 1);
    kitchen_advance(o2);
    size_t n;
    void **list = kitchen_collect(KF_ALL, &n);
    CHECK_EQ(n, 2);
    CHECK(((Order *)list[0])->id < ((Order *)list[1])->id);  /* oldest first */
    free(list);
    list = kitchen_collect(KF_PENDING, &n); CHECK_EQ(n, 2); free(list);
    kitchen_advance(o2);
    list = kitchen_collect(KF_PREPARING, &n); CHECK_EQ(n, 1); free(list);
    list = kitchen_collect(KF_COMPLETED, &n); CHECK_EQ(n, 1); free(list);
    (void)o3;
}

static void test_analytics_uses_real_data(void)
{
    fresh();
    no_auto_discounts();
    Summary s;
    analytics_summary(&s);
    CHECK_EQ(s.revenue, 0);
    CHECK_EQ(s.total_orders, 0);
    int o = order_with(0, 11, 1); order_confirm(o); serve(o);
    PayDetail d = cash(100000);
    billing_pay(o, PAY_CASH, &d, NULL);
    int o2 = order_with(0, 8, 2); order_confirm(o2); serve(o2);
    int pid;
    PayDetail u; memset(&u, 0, sizeof u);
    str_copy(u.upi.upi_id, sizeof u.upi.upi_id, "a@upi");
    billing_pay(o2, PAY_UPI, &u, &pid);
    int o3 = order_with(0, 8, 1);
    order_cancel(o3);
    analytics_summary(&s);
    CHECK_EQ(s.total_orders, 3);
    CHECK_EQ(s.completed, 2);
    CHECK_EQ(s.cancelled, 1);
    CHECK_EQ(s.revenue, 23100 + 8400);
    CHECK_EQ(s.cash, 23100);
    CHECK_EQ(s.upi, 8400);
    CHECK_EQ(s.tax, 1100 + 400);
    CHECK_EQ(s.gross - s.discounts, s.net);
    billing_refund(pid, "test");
    analytics_summary(&s);
    CHECK_EQ(s.revenue, 23100);
    SalesRow *rows;
    size_t n = analytics_item_sales(&rows);
    long long biryani = 0, naan = 0;
    for (size_t i = 0; i < n; i++) { if (rows[i].id == 11) biryani = rows[i].qty; if (rows[i].id == 8) naan = rows[i].qty; }
    CHECK_EQ(biryani, 1);
    CHECK_EQ(naan, 2);                    /* cancelled order excluded */
    free(rows);
    time_t today = day_start(time(NULL));
    CHECK_EQ(analytics_revenue(today, day_add(today, 1)), 23100);
    CHECK_EQ(analytics_revenue(day_add(today, -5), day_add(today, -4)), 0);
}

static void test_reports(void)
{
    fresh();
    int o = order_with(1, 4, 2); order_confirm(o);
    PayDetail d = cash(100000);
    billing_pay(o, PAY_CASH, &d, NULL);
    ing_find(2)->qty = 10;
    for (int i = 0; i < REPORT_COUNT; i++) {
        for (int csv = 0; csv <= 1; csv++) {
            char path[300];
            Err e = report_generate(i, csv, 1, path, sizeof path);
            CHECK_EQ(e, OK);
            FILE *f = fopen(path, "r");
            CHECK(f != NULL);
            if (f) { fseek(f, 0, SEEK_END); CHECK(ftell(f) > 20); fclose(f); }
        }
    }
    char path[300];
    CHECK_EQ(report_generate(4, 1, 77, path, sizeof path), ERR_NOT_FOUND);
    CHECK_EQ(report_generate(99, 1, 0, path, sizeof path), ERR_INVALID);
    report_generate(7, 1, 0, path, sizeof path);
    FILE *f = fopen(path, "r");
    char line[256], all[1024] = "";
    while (f && fgets(line, sizeof line, f) && strlen(all) < 700) strcat(all, line);
    if (f) fclose(f);
    CHECK(strstr(all, "Paneer") != NULL);        /* low-stock report lists the low ingredient */
}

static void test_demo_mode_safety(void)
{
    fresh();
    CHECK_EQ(demo_reset(), ERR_DENIED);          /* live data folder is protected */
    CHECK_EQ(app.menu.n, 20);
    str_copy(g_data_dir, sizeof g_data_dir, DEMO_DIR);
    make_dir(DEMO_DIR);
    CHECK_EQ(demo_reset(), OK);
    CHECK_EQ(app.menu.n, 20);
    CHECK_EQ(app.tables.n, 10);
    CHECK_EQ(app.customers.n, 10);
    CHECK_EQ(app.orders.n, 30);
    CHECK(app.ingredients.n >= 10);
    CHECK(app.coupons.n >= 4);
    size_t pay = app.payments.n;
    CHECK(pay >= 25);
    Summary s;
    analytics_summary(&s);
    CHECK_EQ(s.cancelled, 2);
    CHECK(s.revenue > 0);
    long long first = s.revenue;
    CHECK_EQ(demo_reset(), OK);                  /* repeatable and identical */
    analytics_summary(&s);
    CHECK_EQ(s.revenue, first);
    CHECK_EQ(app.orders.n, 30);
    str_copy(g_data_dir, sizeof g_data_dir, "tests/tmp_data");
}

int main(void)
{
    printf("Restaurant system test suite\n============================\n");
    RUN(test_authentication);
    RUN(test_menu_creation);
    RUN(test_table_assignment);
    RUN(test_order_creation);
    RUN(test_quantity_modification);
    RUN(test_invalid_orders);
    RUN(test_billing_calculations);
    RUN(test_gst_calculations);
    RUN(test_discount_calculations);
    RUN(test_coupon_validation);
    RUN(test_inventory_deduction);
    RUN(test_inventory_restoration);
    RUN(test_payment_processing);
    RUN(test_receipt_generation);
    RUN(test_file_persistence);
    RUN(test_data_corruption);
    RUN(test_search_and_sort);
    RUN(test_kitchen_workflow);
    RUN(test_analytics_uses_real_data);
    RUN(test_reports);
    RUN(test_demo_mode_safety);
    app_free();
    printf("============================\n%d tests, %d checks, %d failed\n", g_tests, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
