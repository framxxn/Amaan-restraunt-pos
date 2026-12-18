/* billing.c - bill calculation (integer paise), GST, payments, receipts, refunds */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "billing.h"
#include "app.h"
#include "auth.h"
#include "customer.h"
#include "discount.h"
#include "order.h"
#include "search.h"
#include "storage.h"
#include "table.h"
#include "ui.h"
#include "validation.h"

#define BW 44      /* receipt width in characters */

const char *method_name(PayMethod m)
{
    static const char *n[] = { "Cash", "UPI", "Card" };
    return (m >= PAY_CASH && m <= PAY_CARD) ? n[m] : "?";
}

Payment *payment_find(int id)
{
    for (size_t i = 0; i < app.payments.n; i++)
        if (app.payments.v[i].id == id) return &app.payments.v[i];
    return NULL;
}

Payment *payment_for_order(int order_id)
{
    for (size_t i = 0; i < app.payments.n; i++)
        if (app.payments.v[i].order_id == order_id && app.payments.v[i].status == PAYST_PAID)
            return &app.payments.v[i];
    return NULL;
}

static Money min_money(Money a, Money b) { return a < b ? a : b; }

/* The heart of the billing engine. Every discount is capped by what is left of the subtotal,
   GST is charged on the discounted (taxable) amount, and all values are whole paise. */
Err billing_compute(const Order *o, Bill *b)
{
    memset(b, 0, sizeof *b);
    b->gst_bp = app.settings.gst_bp;
    if (o->paid) {      /* a settled bill never changes: use the stored snapshot */
        b->subtotal = o->subtotal; b->total_disc = o->discount;
        b->taxable = o->subtotal - o->discount; b->tax = o->tax; b->total = o->total;
        return OK;
    }
    b->subtotal = order_subtotal(o);
    Money left = b->subtotal;

    b->auto_disc = min_money(discount_auto(b->subtotal, o->customer_id, b->auto_note, sizeof b->auto_note), left);
    left -= b->auto_disc;

    if (o->coupon[0]) {
        const Coupon *c = coupon_find(o->coupon);
        Money d = 0;
        b->coupon_err = c ? coupon_validate(c, b->subtotal, o->customer_id, time(NULL), &d) : ERR_NOT_FOUND;
        if (b->coupon_err == OK) { b->coupon_disc = min_money(d, left); left -= b->coupon_disc; }
    }
    if (o->manual_type == DISC_PERCENT) b->manual_disc = pct_of(b->subtotal, (int)o->manual_value);
    else if (o->manual_type == DISC_FIXED) b->manual_disc = o->manual_value;
    b->manual_disc = min_money(b->manual_disc, left);
    left -= b->manual_disc;

    b->loyalty_disc = min_money((Money)o->redeem_points * app.settings.point_value, left);
    left -= b->loyalty_disc;

    b->total_disc = b->auto_disc + b->coupon_disc + b->manual_disc + b->loyalty_disc;
    b->taxable = b->subtotal - b->total_disc;
    b->tax = bp_of(b->taxable, b->gst_bp);
    b->total = b->taxable + b->tax;
    return OK;
}

static Order *editable_order(int id, Err *e)
{
    Order *o = order_find(id);
    *e = OK;
    if (!o) { *e = ERR_NOT_FOUND; return NULL; }
    if (o->paid || o->status == ST_CANCELLED || o->status == ST_COMPLETED) { *e = ERR_STATE; return NULL; }
    return o;
}

Err billing_generate(int order_id, Bill *b)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    if (o->status == ST_CANCELLED) return ERR_STATE;
    if (!o->head) return ERR_INVALID;
    billing_compute(o, b);
    if (!o->paid) {
        o->subtotal = b->subtotal; o->discount = b->total_disc; o->tax = b->tax; o->total = b->total;
        o->billed = 1;
    }
    return OK;
}

Err billing_set_coupon(int order_id, const char *code)
{
    Err e;
    Order *o = editable_order(order_id, &e);
    if (!o) return e;
    if (code[0] == '\0') { o->coupon[0] = '\0'; o->billed = 0; return OK; }
    const Coupon *c = coupon_find(code);
    if (!c) return ERR_NOT_FOUND;
    e = coupon_validate(c, order_subtotal(o), o->customer_id, time(NULL), NULL);
    if (e != OK) return e;
    str_copy(o->coupon, sizeof o->coupon, c->code);
    o->billed = 0;
    return OK;
}

Err billing_set_manual(int order_id, DiscType t, Money v, Role by)
{
    Err e;
    Order *o = editable_order(order_id, &e);
    if (!o) return e;
    if (by == ROLE_CASHIER) return ERR_DENIED;
    if (t == DISC_NONE) { o->manual_type = DISC_NONE; o->manual_value = 0; o->billed = 0; return OK; }
    Money sub = order_subtotal(o);
    if (t == DISC_PERCENT) {
        if (v < 1 || v > 100) return ERR_INVALID;
        if (by == ROLE_MANAGER && v > app.settings.mgr_max_pct) return ERR_DENIED;
    } else if (t == DISC_FIXED) {
        if (v < 1 || v > sub) return ERR_INVALID;
        if (by == ROLE_MANAGER && v > pct_of(sub, app.settings.mgr_max_pct)) return ERR_DENIED;
    } else return ERR_INVALID;
    o->manual_type = t; o->manual_value = v; o->billed = 0;
    return OK;
}

Err billing_set_redeem(int order_id, int points)
{
    Err e;
    Order *o = editable_order(order_id, &e);
    if (!o) return e;
    if (points < 0) return ERR_INVALID;
    if (points > 0) {
        const Customer *c = o->customer_id ? customer_find(o->customer_id) : NULL;
        if (!c) return ERR_NOT_FOUND;
        if (points > c->points) return ERR_STOCK;
        if ((Money)points * app.settings.point_value > order_subtotal(o)) return ERR_INVALID;
    }
    o->redeem_points = points;
    o->billed = 0;
    return OK;
}

Err billing_pay_at(int order_id, PayMethod m, const PayDetail *d, time_t when, int *out_pid)
{
    Order *o = order_find(order_id);
    if (!o) return ERR_NOT_FOUND;
    if (o->paid) return ERR_DUPLICATE;                       /* no double payment */
    if (o->status < ST_CONFIRMED || o->status > ST_SERVED) return ERR_STATE;
    if (!o->head || !d) return ERR_INVALID;
    Bill b;
    billing_compute(o, &b);
    if (o->coupon[0] && b.coupon_err != OK) return b.coupon_err;
    if (o->redeem_points > 0) {
        const Customer *c = customer_find(o->customer_id);
        if (!c || c->points < o->redeem_points) return ERR_STOCK;
    }
    Payment p;
    memset(&p, 0, sizeof p);
    p.id = 5000;
    for (size_t i = 0; i < app.payments.n; i++)
        if (app.payments.v[i].id > p.id) p.id = app.payments.v[i].id;
    p.id++;
    p.order_id = order_id; p.method = m; p.time = when; p.status = PAYST_PAID;
    p.subtotal = b.subtotal; p.discount = b.total_disc; p.tax = b.tax; p.amount = b.total;
    p.gst_bp = b.gst_bp;
    switch (m) {
    case PAY_CASH:
        if (d->cash.tendered < b.total) return ERR_INVALID;
        p.detail.cash.tendered = d->cash.tendered;
        p.detail.cash.change = d->cash.tendered - b.total;
        break;
    case PAY_UPI: {
        size_t n = strlen(d->upi.upi_id);
        if (n < 5 || n >= sizeof d->upi.upi_id || !strchr(d->upi.upi_id, '@') || !is_safe_text(d->upi.upi_id)) return ERR_INVALID;
        str_copy(p.detail.upi.upi_id, sizeof p.detail.upi.upi_id, d->upi.upi_id);
        snprintf(p.detail.upi.txn, sizeof p.detail.upi.txn, "UPI%d%05ld", order_id, (long)(when % 100000));
        break;
    }
    case PAY_CARD:
        if (strlen(d->card.last4) != 4) return ERR_INVALID;
        for (int i = 0; i < 4; i++) if (!isdigit((unsigned char)d->card.last4[i])) return ERR_INVALID;
        str_copy(p.detail.card.last4, sizeof p.detail.card.last4, d->card.last4);
        snprintf(p.detail.card.auth, sizeof p.detail.card.auth, "AUTH%06ld", (long)(when % 1000000));
        break;
    default: return ERR_INVALID;
    }
    char day[16];
    struct tm *tmv = localtime(&when);
    if (!tmv || strftime(day, sizeof day, "%Y%m%d", tmv) == 0) str_copy(day, sizeof day, "00000000");
    snprintf(p.receipt_id, sizeof p.receipt_id, "RCP%.8s-%04d", day, p.id % 10000);

    o->subtotal = b.subtotal; o->discount = b.total_disc; o->tax = b.tax; o->total = b.total;
    o->billed = 1; o->paid = 1;
    if (o->coupon[0]) { Coupon *c = coupon_find(o->coupon); if (c) c->used++; }
    p.points_redeemed = o->redeem_points;
    if (o->customer_id > 0) {
        p.points_earned = customer_points_for(b.total);
        customer_record_payment(o->customer_id, b.total, p.points_earned, p.points_redeemed);
    }
    VEC_PUSH(app.payments, p);
    if (o->status == ST_SERVED) order_finish(o);
    if (out_pid) *out_pid = p.id;
    return OK;
}

Err billing_pay(int order_id, PayMethod m, const PayDetail *d, int *out_pid)
{
    return billing_pay_at(order_id, m, d, time(NULL), out_pid);
}

/* A refund marks the payment; the original bill and payment record are never deleted. */
Err billing_refund(int payment_id, const char *reason)
{
    Payment *p = payment_find(payment_id);
    if (!p) return ERR_NOT_FOUND;
    if (p->status == PAYST_REFUNDED) return ERR_DUPLICATE;
    if (!reason[0] || !is_safe_text(reason) || strlen(reason) >= sizeof p->refund_reason) return ERR_INVALID;
    p->status = PAYST_REFUNDED;
    p->refunded_at = time(NULL);
    str_copy(p->refund_reason, sizeof p->refund_reason, reason);
    const Order *o = order_find(p->order_id);
    if (o && o->customer_id > 0)
        customer_reverse_payment(o->customer_id, p->amount, p->points_earned, p->points_redeemed);
    return OK;
}

/* ---------- text output (works for the terminal and for files) ---------- */

static void rule(FILE *f, char c) { for (int i = 0; i < BW; i++) fputc(c, f); fputc('\n', f); }

static void center(FILE *f, const char *s)
{
    int pad = (BW - disp_width(s)) / 2;
    fprintf(f, "%*s%s\n", pad < 0 ? 0 : pad, "", s);
}

static void row(FILE *f, const char *label, Money m)
{
    char buf[40];
    fmt_money(m, buf, sizeof buf);
    int pad = BW - disp_width(label) - disp_width(buf);
    fprintf(f, "%s%*s%s\n", label, pad < 1 ? 1 : pad, "", buf);
}

static void gst_label(int bp, char *buf, size_t cap)
{
    if (bp % 100 == 0) snprintf(buf, cap, "GST (%d%%):", bp / 100);
    else if (bp % 10 == 0) snprintf(buf, cap, "GST (%d.%d%%):", bp / 100, (bp % 100) / 10);
    else snprintf(buf, cap, "GST (%d.%02d%%):", bp / 100, bp % 100);
}

static void print_common(FILE *f, const char *heading, const Order *o, Money sub, Money disc,
                         Money tax, Money total, int gst_bp, const Bill *b)
{
    char tmp[96];
    center(f, app.settings.restaurant);
    center(f, heading);
    rule(f, '-');
    fprintf(f, "Order ID: ORD%d\n", o->id);
    if (o->table_id) fprintf(f, "Table: %02d\n", o->table_id); else fprintf(f, "Takeaway order\n");
    const Customer *c = o->customer_id ? customer_find(o->customer_id) : NULL;
    fmt_datetime(o->created, tmp, sizeof tmp);
    fprintf(f, "Customer: %s\nDate: %s\n\n", c ? c->name : "Walk-in", tmp);
    fprintf(f, "%-22s %4s %16s\n", "Item", "Qty", "Amount");
    rule(f, '-');
    for (const OrderItem *it = o->head; it; it = it->next) {
        char amt[40];
        fmt_money(it->unit_price * it->qty, amt, sizeof amt);
        fprintf(f, "%-22.22s %4d %*s%s\n", it->name, it->qty, 16 - disp_width(amt), "", amt);
    }
    rule(f, '-');
    row(f, "Subtotal:", sub);
    if (b) {
        if (b->auto_disc)    { snprintf(tmp, sizeof tmp, "  %s:", b->auto_note); row(f, tmp, -b->auto_disc); }
        if (b->coupon_disc)  { snprintf(tmp, sizeof tmp, "  Coupon %s:", o->coupon); row(f, tmp, -b->coupon_disc); }
        if (b->manual_disc)  row(f, "  Manager discount:", -b->manual_disc);
        if (b->loyalty_disc) { snprintf(tmp, sizeof tmp, "  Loyalty points (%d):", o->redeem_points); row(f, tmp, -b->loyalty_disc); }
    }
    row(f, "Discount:", -disc);
    row(f, "Taxable Amount:", sub - disc);
    gst_label(gst_bp, tmp, sizeof tmp);
    row(f, tmp, tax);
    rule(f, '-');
    row(f, "GRAND TOTAL:", total);
    rule(f, '-');
}

void billing_print_bill(const Order *o, const Bill *b, FILE *out)
{
    print_common(out, "Restaurant Bill", o, b->subtotal, b->total_disc, b->tax, b->total, b->gst_bp, b);
    fprintf(out, "GST rate is a configurable demonstration setting.\n");
}

void billing_print_receipt(const Order *o, const Payment *p, FILE *out)
{
    char t[24];
    print_common(out, p->status == PAYST_REFUNDED ? "RECEIPT - REFUNDED" : "PAYMENT RECEIPT", o, p->subtotal,
                 p->discount, p->tax, p->amount, p->gst_bp, NULL);
    fmt_datetime(p->time, t, sizeof t);
    fprintf(out, "Receipt ID: %s\nPaid: %s via %s\n", p->receipt_id, t, method_name(p->method));
    if (p->method == PAY_CASH) {
        row(out, "Cash received:", p->detail.cash.tendered);
        row(out, "Change returned:", p->detail.cash.change);
    } else if (p->method == PAY_UPI) fprintf(out, "UPI ID: %s\nTransaction: %s (simulated)\n", p->detail.upi.upi_id, p->detail.upi.txn);
    else fprintf(out, "Card: **** **** **** %s\nAuth code: %s (simulated)\n", p->detail.card.last4, p->detail.card.auth);
    if (p->points_earned) fprintf(out, "Loyalty points earned: %d\n", p->points_earned);
    if (p->status == PAYST_REFUNDED) {
        fmt_datetime(p->refunded_at, t, sizeof t);
        fprintf(out, "REFUNDED on %s - %s\n", t, p->refund_reason);
    }
    center(out, "Thank you! Visit again.");
}

Err billing_save_receipt(const Payment *p, char *path, size_t cap)
{
    const Order *o = order_find(p->order_id);
    if (!o) return ERR_NOT_FOUND;
    char dir[200];
    snprintf(dir, sizeof dir, "%s/receipts", g_data_dir);
    if (make_dir(g_data_dir) != 0 || make_dir(dir) != 0) return ERR_IO;
    snprintf(path, cap, "%s/%s.txt", dir, p->receipt_id);
    FILE *f = fopen(path, "w");
    if (!f) return ERR_IO;
    int old = g_plain;
    g_plain = 1;                      /* files use plain ASCII ("Rs.") */
    billing_print_receipt(o, p, f);
    g_plain = old;
    if (fclose(f) != 0) return ERR_IO;
    return OK;
}

/* ---------- terminal screens ---------- */

static Order *ask_order(void)
{
    Order *o = order_find(read_int("Order number (e.g. 1001): ", 1, 99999999));
    if (!o) ui_err("Order not found.");
    return o;
}

static void show_billable(void)
{
    void **list = malloc((app.orders.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    size_t n = 0;
    for (size_t i = 0; i < app.orders.n; i++) {
        const Order *o = &app.orders.v[i];
        if (!o->paid && o->status >= ST_CONFIRMED && o->status <= ST_SERVED) list[n++] = &app.orders.v[i];
    }
    ui_heading("ORDERS WAITING FOR PAYMENT");
    if (n) order_print_rows(list, n); else ui_info("No confirmed unpaid orders.");
    free(list);
}

static void show_bill(int order_id)
{
    Bill b;
    Err e = billing_generate(order_id, &b);
    if (e == ERR_INVALID) { ui_err("The order has no items."); return; }
    if (e != OK) { ui_err("%s.", err_text(e)); return; }
    Order *o = order_find(order_id);
    printf("\n");
    billing_print_bill(o, &b, stdout);
    if (o->coupon[0] && b.coupon_err != OK)
        ui_warn("Coupon %s is not applied: %s.", o->coupon, coupon_err_text(b.coupon_err));
}

static void do_pay(void)
{
    show_billable();
    Order *o = ask_order();
    if (!o) return;
    int id = o->id;
    if (o->paid) { ui_err("ORD%d is already paid - duplicate payment blocked.", id); return; }
    if (o->status < ST_CONFIRMED || o->status > ST_SERVED) { ui_err("Only confirmed orders can be paid (status: %s).", status_name(o->status)); return; }
    show_bill(id);
    Bill b;
    billing_compute(o, &b);
    if (o->coupon[0] && b.coupon_err != OK) {
        if (!confirm("The coupon is no longer valid. Remove it and continue?")) return;
        billing_set_coupon(id, "");
        show_bill(id);
        billing_compute(o, &b);
    }
    ui_info("1 = Cash, 2 = UPI (simulated), 3 = Card (simulated)");
    PayMethod m = (PayMethod)(read_int("Payment method: ", 1, 3) - 1);
    PayDetail d;
    memset(&d, 0, sizeof d);
    char in[64];
    if (m == PAY_CASH) d.cash.tendered = read_money("Cash received (Rs.): ", b.total, 100000000);
    else if (m == PAY_UPI) { read_line("UPI ID (e.g. name@bank): ", in, sizeof in); str_copy(d.upi.upi_id, sizeof d.upi.upi_id, in); }
    else {
        read_line("Last 4 digits of card: ", in, sizeof in);
        str_copy(d.card.last4, sizeof d.card.last4, in);
    }
    if (!confirm("Process this payment?")) return;
    int pid;
    Err e = billing_pay(id, m, &d, &pid);
    if (e != OK) { ui_err("Payment failed: %s.", e == ERR_INVALID ? "invalid payment details" : coupon_err_text(e)); return; }
    storage_save_all();               /* money movements are saved immediately */
    Payment *p = payment_find(pid);
    ui_ok("Payment successful. Receipt %s", p->receipt_id);
    printf("\n");
    billing_print_receipt(order_find(id), p, stdout);
    char path[260];
    if (billing_save_receipt(p, path, sizeof path) == OK) ui_info("Receipt saved to %s", path);
    else ui_warn("Could not save the receipt file.");
    if (order_find(id)->status != ST_COMPLETED) ui_info("The order will complete once the kitchen marks it served.");
}

typedef struct { void **list; } PayCtx;

static void render_pay(size_t from, size_t to, void *ctx)
{
    PayCtx *c = ctx;
    printf("%s%-6s %-18s %-8s %-6s %12s %-9s %s%s\n", col(CL_BOLD), "PayID", "Receipt", "Order", "Method",
           "Amount", "Status", "Time", col(CL_RESET));
    for (size_t i = from; i < to; i++) {
        const Payment *p = c->list[i];
        char t[24], oid[16];
        fmt_datetime(p->time, t, sizeof t);
        snprintf(oid, sizeof oid, "ORD%d", p->order_id);
        printf("%-6d %-18s %-8s %-6s ", p->id, p->receipt_id, oid, method_name(p->method));
        ui_money_col(p->amount, 12);
        printf(" %s%-9s%s %s\n", p->status == PAYST_PAID ? col(CL_GREEN) : col(CL_RED),
               p->status == PAYST_PAID ? "PAID" : "REFUNDED", col(CL_RESET), t);
    }
}

static void history(void)
{
    void **list = malloc((app.payments.n + 1) * sizeof *list);
    if (!list) fatal("out of memory");
    for (size_t i = 0; i < app.payments.n; i++) list[i] = &app.payments.v[app.payments.n - 1 - i];   /* newest first */
    ui_heading("TRANSACTION HISTORY");
    if (!app.payments.n) ui_warn("No payments recorded yet.");
    else {
        PayCtx c = { list };
        ui_paginate(app.payments.n, PAGE_SIZE, render_pay, &c);
        int id = read_int("Payment ID to print its receipt (0 = back): ", 0, 99999999);
        const Payment *p = id ? payment_find(id) : NULL;
        if (id && !p) ui_err("Payment not found.");
        else if (p) { printf("\n"); billing_print_receipt(order_find(p->order_id), p, stdout); }
    }
    free(list);
}

void billing_ui(void)
{
    for (;;) {
        ui_heading("BILLING AND PAYMENTS");
        printf("1. Generate bill\n2. Apply coupon\n3. Apply manager discount\n4. Redeem loyalty points\n"
               "5. Process payment\n6. Transaction history / receipts\n7. Refund a payment\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 7);
        if (c == 0) return;
        Order *o;
        Err e;
        char in[64];
        switch (c) {
        case 1: show_billable(); if ((o = ask_order())) show_bill(o->id); break;
        case 2:
            if ((o = ask_order())) {
                read_line("Coupon code (Enter alone removes the coupon): ", in, sizeof in);
                e = billing_set_coupon(o->id, in);
                if (e == OK) { ui_ok(in[0] ? "Coupon applied." : "Coupon removed."); show_bill(o->id); }
                else ui_err("Coupon rejected: %s.", coupon_err_text(e));
            }
            break;
        case 3:
            if (auth_allowed(PERM_DISCOUNT_MANUAL) && (o = ask_order())) {
                ui_info("1 = Percentage, 2 = Fixed amount, 3 = Remove discount");
                int k = read_int("Type: ", 1, 3);
                Money v = 0;
                DiscType t = DISC_NONE;
                if (k == 1) { t = DISC_PERCENT; v = read_int("Percent (1-100): ", 1, 100); }
                else if (k == 2) { t = DISC_FIXED; v = read_money("Amount (Rs.): ", 100, 100000000); }
                e = billing_set_manual(o->id, t, v, app.session.role);
                if (e == OK) { ui_ok("Discount updated."); show_bill(o->id); }
                else if (e == ERR_DENIED) ui_err("Above your authority (managers: up to %d%% of the subtotal).", app.settings.mgr_max_pct);
                else ui_err("%s.", err_text(e));
            }
            break;
        case 4:
            if ((o = ask_order())) {
                const Customer *cu = o->customer_id ? customer_find(o->customer_id) : NULL;
                if (!cu) { ui_err("Loyalty points need a registered customer on the order."); break; }
                printf("%s has %d points (1 point = Rs.%lld).\n", cu->name, cu->points, (long long)(app.settings.point_value / 100));
                e = billing_set_redeem(o->id, read_int("Points to redeem (0 = none): ", 0, 1000000));
                if (e == OK) { ui_ok("Points applied."); show_bill(o->id); }
                else if (e == ERR_STOCK) ui_err("Not enough points.");
                else ui_err("%s.", err_text(e));
            }
            break;
        case 5: do_pay(); break;
        case 6: history(); break;
        case 7:
            if (auth_allowed(PERM_REFUND)) {
                int pid = read_int("Payment ID to refund: ", 1, 99999999);
                read_line("Reason: ", in, sizeof in);
                if (confirm("Refund this payment? The original record is kept")) {
                    e = billing_refund(pid, in);
                    if (e == OK) { storage_save_all(); ui_ok("Refund recorded."); }
                    else if (e == ERR_DUPLICATE) ui_err("Already refunded.");
                    else ui_err("%s.", err_text(e));
                }
            }
            break;
        }
    }
}
