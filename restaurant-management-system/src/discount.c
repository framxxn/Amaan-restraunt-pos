/* discount.c - automatic discount rules and promotional coupons */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "discount.h"
#include "app.h"
#include "auth.h"
#include "customer.h"
#include "ui.h"
#include "validation.h"

Coupon *coupon_find(const char *code)
{
    for (size_t i = 0; i < app.coupons.n; i++)
        if (str_icmp(app.coupons.v[i].code, code) == 0) return &app.coupons.v[i];
    return NULL;
}

Err coupon_add(const Coupon *c)
{
    size_t n = strlen(c->code);
    if (n < 3 || n >= CODE_LEN) return ERR_INVALID;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)c->code[i])) return ERR_INVALID;
    if (c->type == DISC_PERCENT) { if (c->value < 1 || c->value > 100) return ERR_INVALID; }
    else if (c->type == DISC_FIXED) { if (c->value < 100) return ERR_INVALID; }
    else return ERR_INVALID;
    if (c->min_order < 0 || c->max_discount < 0 || c->limit < 0) return ERR_INVALID;
    if (coupon_find(c->code)) return ERR_DUPLICATE;
    Coupon k = *c;
    str_upper(k.code);
    VEC_PUSH(app.coupons, k);
    return OK;
}

int coupon_used_by_customer(const char *code, int customer_id)
{
    if (customer_id <= 0) return 0;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (o->paid && o->customer_id == customer_id && str_icmp(o->coupon, code) == 0) return 1;
    }
    return 0;
}

Err coupon_validate(const Coupon *c, Money subtotal, int customer_id, time_t now, Money *discount_out)
{
    if (!c->active) return ERR_EXPIRED;
    if (c->expiry && now > c->expiry) return ERR_EXPIRED;
    if (c->limit > 0 && c->used >= c->limit) return ERR_LIMIT;
    if (subtotal < c->min_order) return ERR_STATE;
    if (coupon_used_by_customer(c->code, customer_id)) return ERR_DUPLICATE;
    Money d = c->type == DISC_PERCENT ? pct_of(subtotal, (int)c->value) : c->value;
    if (c->max_discount > 0 && d > c->max_discount) d = c->max_discount;
    if (d > subtotal) d = subtotal;
    if (discount_out) *discount_out = d;
    return OK;
}

const char *coupon_err_text(Err e)
{
    switch (e) {
    case OK:            return "valid";
    case ERR_NOT_FOUND: return "no such coupon";
    case ERR_EXPIRED:   return "coupon is expired or inactive";
    case ERR_LIMIT:     return "coupon usage limit reached";
    case ERR_STATE:     return "minimum order amount not reached";
    case ERR_DUPLICATE: return "coupon already used by this customer";
    default:            return err_text(e);
    }
}

/* Picks the better of the spend-tier discount and the first-order discount. */
Money discount_auto(Money subtotal, int customer_id, char *note, size_t cap)
{
    const Settings *s = &app.settings;
    int pct = 0;
    char m[32], text[96] = "";
    if (subtotal > s->tier2_min)      { pct = s->tier2_pct; fmt_money(s->tier2_min, m, sizeof m); snprintf(text, sizeof text, "Order above %s (%d%%)", m, pct); }
    else if (subtotal > s->tier1_min) { pct = s->tier1_pct; fmt_money(s->tier1_min, m, sizeof m); snprintf(text, sizeof text, "Order above %s (%d%%)", m, pct); }
    if (customer_id > 0) {
        const Customer *c = customer_find(customer_id);
        if (c && c->visits == 0 && s->first_order_pct > pct) {
            pct = s->first_order_pct;
            snprintf(text, sizeof text, "First-order offer (%d%%)", pct);
        }
    }
    if (note) str_copy(note, cap, pct ? text : "");
    return pct_of(subtotal, pct);
}

static void list_coupons(void)
{
    ui_heading("COUPONS");
    printf("%s%-12s %-9s %9s %10s %10s %-10s %-5s %s%s\n", col(CL_BOLD), "Code", "Type", "Value", "Min order",
           "Max disc", "Expiry", "Used", "Status", col(CL_RESET));
    time_t now = time(NULL);
    for (size_t i = 0; i < app.coupons.n; i++) {
        const Coupon *c = &app.coupons.v[i];
        char val[32], mn[32], mx[32], ex[16] = "-";
        if (c->type == DISC_PERCENT) snprintf(val, sizeof val, "%lld%%", c->value);
        else fmt_money(c->value, val, sizeof val);
        fmt_money(c->min_order, mn, sizeof mn);
        if (c->max_discount) fmt_money(c->max_discount, mx, sizeof mx); else str_copy(mx, sizeof mx, "-");
        if (c->expiry) fmt_date(c->expiry, ex, sizeof ex);
        char used[16];
        snprintf(used, sizeof used, "%d/%d", c->used, c->limit);
        const char *st = !c->active ? "Inactive" : (c->expiry && now > c->expiry) ? "Expired" :
                         (c->limit && c->used >= c->limit) ? "Used up" : "Active";
        printf("%-12s %-9s %9s %10s %10s %-10s %-5s %s\n", c->code, c->type == DISC_PERCENT ? "Percent" : "Fixed",
               val, mn, mx, ex, used, st);
    }
    if (!app.coupons.n) ui_warn("No coupons defined.");
}

static void show_rules(void)
{
    const Settings *s = &app.settings;
    char a[32], b[32], v[32];
    fmt_money(s->tier1_min, a, sizeof a); fmt_money(s->tier2_min, b, sizeof b);
    ui_heading("AUTOMATIC DISCOUNT RULES");
    printf("1. Orders above %s : %d%%\n2. Orders above %s : %d%%\n3. First order (registered customers): %d%%\n",
           a, s->tier1_pct, b, s->tier2_pct, s->first_order_pct);
    fmt_money(s->spend_per_point, a, sizeof a); fmt_money(s->point_value, v, sizeof v);
    printf("4. Loyalty: 1 point per %s spent; 1 point = %s discount\n", a, v);
    printf("5. Managers may give manual discounts up to %d%%\n", s->mgr_max_pct);
    printf("The best of rules 1-3 is applied automatically.\n");
}

static void add_coupon_ui(void)
{
    Coupon c;
    memset(&c, 0, sizeof c);
    char buf[64];
    read_line("Coupon code (letters/digits): ", buf, sizeof buf);
    str_copy(c.code, sizeof c.code, buf);
    c.type = confirm("Percentage coupon? (n = fixed amount)") ? DISC_PERCENT : DISC_FIXED;
    if (c.type == DISC_PERCENT) c.value = read_int("Percent (1-100): ", 1, 100);
    else c.value = read_money("Discount amount (Rs.): ", 100, 10000000);
    c.min_order = read_money("Minimum order amount (Rs.): ", 0, 10000000);
    c.max_discount = read_money("Maximum discount (Rs., 0 = no cap): ", 0, 10000000);
    for (;;) {
        read_line("Expiry date YYYY-MM-DD: ", buf, sizeof buf);
        time_t d;
        if (parse_date_ymd(buf, &d) && d >= day_start(time(NULL))) { c.expiry = day_add(d, 1) - 1; break; }
        ui_err("Enter a valid date that is today or later.");
    }
    c.limit = read_int("Usage limit (1-100000): ", 1, 100000);
    c.active = 1;
    Err e = coupon_add(&c);
    if (e == OK) ui_ok("Coupon %s created.", c.code); else ui_err("%s.", err_text(e));
}

static void edit_rules(void)
{
    Settings *s = &app.settings;
    s->tier1_min = read_money("Tier 1 threshold (Rs.): ", 0, 10000000);
    s->tier1_pct = read_int("Tier 1 percent (0-50): ", 0, 50);
    s->tier2_min = read_money("Tier 2 threshold (Rs.): ", s->tier1_min, 10000000);
    s->tier2_pct = read_int("Tier 2 percent (0-50): ", 0, 50);
    s->first_order_pct = read_int("First-order percent (0-50): ", 0, 50);
    s->mgr_max_pct = read_int("Largest manual % a manager may give (0-100): ", 0, 100);
    s->spend_per_point = read_money("Spend needed to earn 1 point (Rs.): ", 1, 100000);
    s->point_value = read_money("Value of 1 point (Rs.): ", 0, 1000);
    ui_ok("Discount rules updated.");
}

void discount_ui(void)
{
    for (;;) {
        ui_heading("DISCOUNTS AND COUPONS");
        printf("1. View coupons\n2. View automatic discount rules\n3. Add coupon\n"
               "4. Activate / deactivate coupon\n5. Edit automatic discount rules\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 5);
        if (c == 0) return;
        if (c == 1) list_coupons();
        else if (c == 2) show_rules();
        else if (!auth_allowed(PERM_DISCOUNT_CONFIG)) continue;
        else if (c == 3) add_coupon_ui();
        else if (c == 4) {
            char code[64];
            read_line("Coupon code: ", code, sizeof code);
            Coupon *k = coupon_find(code);
            if (!k) { ui_err("No such coupon."); continue; }
            k->active = confirm("Activate it? (n = deactivate)");
            ui_ok("Coupon %s is now %s.", k->code, k->active ? "active" : "inactive");
        } else edit_rules();
    }
}
