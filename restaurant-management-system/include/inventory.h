/* inventory.h - ingredients, recipes, stock movements */
#ifndef INVENTORY_H
#define INVENTORY_H
#include "types.h"

Ingredient *ing_find(int id);
Err   ing_add(const char *name, const char *unit, long long qty, long long min_level,
              Money cost, const char *supplier, time_t expiry, int *out_id);
Err   recipe_set(int item_id, int ing_id, long long qty);
Err   inventory_check(const int *item_ids, const int *qtys, size_t n, char *why, size_t cap);
Err   inventory_consume(int item_id, int qty, int order_id);
Err   inventory_restore(int item_id, int qty, int order_id);
Err   inventory_purchase(int ing_id, long long qty);
void  inventory_log(int ing_id, long long delta, int order_id, const char *reason, time_t when);
int   inventory_is_low(const Ingredient *g);
size_t inventory_low_count(void);
Money inventory_value(void);
void  inventory_print_low_alerts(void);
void  inventory_ui(void);
#endif
