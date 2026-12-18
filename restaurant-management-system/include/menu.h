/* menu.h - restaurant menu management */
#ifndef MENU_H
#define MENU_H
#include "types.h"

const char *category_name(Category c);
MenuItem *menu_find(int id);                    /* binary search on id */
MenuItem *menu_find_name(const char *name);     /* linear, case-insensitive */
Err  menu_add(const char *name, Category c, const char *desc, Money price,
              int qty, int prep, int veg, int *out_id);
Err  menu_update(int id, const char *name, const char *desc, Money price, int qty, int prep);
Err  menu_set_available(int id, int on);
Err  menu_deactivate(int id);
long long menu_sold_qty(int id);                /* units sold in non-cancelled orders */
void menu_sort_by_id(void);
void menu_print_table(void **items, size_t n);
void menu_show_active(void);
void menu_ui(void);
#endif
