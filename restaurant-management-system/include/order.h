/* order.h - order management engine */
#ifndef ORDER_H
#define ORDER_H
#include "types.h"

const char *status_name(OrderStatus s);
const char *order_type_name(OrderType t);
Order *order_find(int id);
Err   order_create(OrderType t, int customer_id, int table_id, int guests, int *out_id);
Err   order_add_item(int order_id, int item_id, int qty);
Err   order_set_qty(int order_id, int item_id, int qty);   /* 0 removes the line */
Err   order_confirm(int order_id);
Err   order_cancel(int order_id);
Err   order_finish(Order *o);                   /* mark COMPLETED, free table */
Money order_subtotal(const Order *o);
int   order_item_count(const Order *o);
int   order_prep_minutes(const Order *o);
int   order_is_active(const Order *o);
void  order_free_items(Order *o);
void  order_print(const Order *o);
void  order_print_rows(void **list, size_t n);
const char *order_reason(void);            /* detail of the last refusal */
void  order_set_reason(const char *s);
void  order_ui(void);
#endif
