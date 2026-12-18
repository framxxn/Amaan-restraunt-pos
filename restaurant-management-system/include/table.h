/* table.h - dining table management */
#ifndef TABLE_H
#define TABLE_H
#include "types.h"

Table *table_find(int id);
void  table_create_defaults(int count);
Err   table_add(int capacity, int *out_id);
Err   table_reserve(int id, const char *name);
Err   table_occupy(int id, int guests, int order_id);
Err   table_release(int id);                    /* refuses while an order is active */
void  table_force_free(int id);
int   table_count_status(TableStatus s);
const char *table_status_name(TableStatus s);
void  table_print_all(void);
void  table_ui(void);
#endif
