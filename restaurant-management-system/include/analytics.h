/* analytics.h - statistics computed from real order and payment records */
#ifndef ANALYTICS_H
#define ANALYTICS_H
#include "types.h"

typedef struct { int id; char name[NAME_LEN]; Category category; long long qty; Money revenue; } SalesRow;

typedef struct {
    int total_orders, completed, cancelled, pending;
    Money revenue;          /* money collected (grand totals of paid, not refunded) */
    Money gross, discounts, tax, net;
    Money cash, upi, card;
    int paid_count;
    size_t customers;
} Summary;

void   analytics_summary(Summary *s);
Money  analytics_revenue(time_t from, time_t to);          /* [from, to) */
int    analytics_orders_between(time_t from, time_t to);
size_t analytics_item_sales(SalesRow **rows);              /* caller frees */
void   analytics_category_sales(long long out[CAT_COUNT]);
void   analytics_hour_histogram(int out[24]);
void   analytics_print_overview(void);
void   analytics_print_top_items(int n);
void   analytics_ui(void);
#endif
