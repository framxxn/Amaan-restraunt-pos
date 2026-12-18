/* billing.h - bills, GST, payments, receipts and refunds */
#ifndef BILLING_H
#define BILLING_H
#include <stdio.h>
#include "types.h"

typedef struct {
    Money subtotal, auto_disc, coupon_disc, manual_disc, loyalty_disc;
    Money total_disc, taxable, tax, total;
    char auto_note[48];
    int gst_bp;
    Err coupon_err;
} Bill;

const char *method_name(PayMethod m);
Err  billing_compute(const Order *o, Bill *b);
Err  billing_generate(int order_id, Bill *b);
Err  billing_set_coupon(int order_id, const char *code);
Err  billing_set_manual(int order_id, DiscType t, Money v, Role by);
Err  billing_set_redeem(int order_id, int points);
Err  billing_pay_at(int order_id, PayMethod m, const PayDetail *d, time_t when, int *out_pid);
Err  billing_pay(int order_id, PayMethod m, const PayDetail *d, int *out_pid);
Err  billing_refund(int payment_id, const char *reason);
Payment *payment_find(int id);
Payment *payment_for_order(int order_id);
void billing_print_bill(const Order *o, const Bill *b, FILE *out);
void billing_print_receipt(const Order *o, const Payment *p, FILE *out);
Err  billing_save_receipt(const Payment *p, char *path, size_t cap);
void billing_ui(void);
#endif
