/* customer.h - customer records and loyalty points */
#ifndef CUSTOMER_H
#define CUSTOMER_H
#include "types.h"

Customer *customer_find(int id);
Customer *customer_find_phone(const char *phone);
Err   customer_register(const char *name, const char *phone, int *out_id);
int   customer_points_for(Money amount);
void  customer_record_payment(int id, Money amount, int earned, int redeemed);
void  customer_reverse_payment(int id, Money amount, int earned, int redeemed);
int   customer_pick(void);                      /* UI: id, 0 = walk-in, -1 = cancel */
void  customer_ui(void);
#endif
