/* discount.h - automatic discounts and coupons */
#ifndef DISCOUNT_H
#define DISCOUNT_H
#include "types.h"

Coupon *coupon_find(const char *code);
Err   coupon_add(const Coupon *c);
int   coupon_used_by_customer(const char *code, int customer_id);
Err   coupon_validate(const Coupon *c, Money subtotal, int customer_id, time_t now, Money *discount_out);
Money discount_auto(Money subtotal, int customer_id, char *note, size_t cap);
const char *coupon_err_text(Err e);
void  discount_ui(void);
#endif
