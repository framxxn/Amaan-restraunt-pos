/* search.h - searching and sorting algorithms */
#ifndef SEARCH_H
#define SEARCH_H
#include <stddef.h>
#include "types.h"

typedef int (*Cmp)(const void *a, const void *b);

/* Sorts: the arrays hold pointers to records, so records are never copied. */
void bubble_sort(void **a, size_t n, Cmp cmp);       /* O(n^2), stops early when sorted */
void insertion_sort(void **a, size_t n, Cmp cmp);    /* O(n^2), O(n) when nearly sorted */
void selection_sort(void **a, size_t n, Cmp cmp);    /* O(n^2), few swaps */

/* Searches. */
int linear_search_menu_id(const MenuItem *arr, size_t n, int id);        /* O(n) */
int binary_search_menu_id(const MenuItem *arr, size_t n, int id);        /* O(log n), array sorted by id */
int binary_search_menu_name(void **sorted, size_t n, const char *name); /* sorted A-Z */
size_t linear_search_menu_text(const char *text, void **out, size_t max);
size_t linear_search_menu_category(Category c, void **out, size_t max);

/* Comparators for the sorts above. */
int cmp_menu_price(const void *a, const void *b);
int cmp_menu_name(const void *a, const void *b);
int cmp_order_date(const void *a, const void *b);
int cmp_order_total_desc(const void *a, const void *b);
int cmp_customer_spent_desc(const void *a, const void *b);
int cmp_sales_qty_desc(const void *a, const void *b);
#endif
