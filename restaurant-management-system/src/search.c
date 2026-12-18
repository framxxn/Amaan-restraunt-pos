/* search.c - sorting and searching algorithms written by hand */
#include <stddef.h>
#include "search.h"
#include "analytics.h"
#include "app.h"
#include "customer.h"
#include "menu.h"
#include "utils.h"

static void swap_ptr(void **x, void **y) { void *t = *x; *x = *y; *y = t; }

/* Bubble sort: repeatedly swap neighbours; stop when a pass makes no swap. */
void bubble_sort(void **a, size_t n, Cmp cmp)
{
    for (size_t i = 0; i + 1 < n; i++) {
        int swapped = 0;
        for (size_t j = 0; j + 1 < n - i; j++)
            if (cmp(a[j], a[j + 1]) > 0) { swap_ptr(&a[j], &a[j + 1]); swapped = 1; }
        if (!swapped) break;
    }
}

/* Insertion sort: grow a sorted prefix by inserting one element at a time. */
void insertion_sort(void **a, size_t n, Cmp cmp)
{
    for (size_t i = 1; i < n; i++) {
        void *key = a[i];
        size_t j = i;
        while (j > 0 && cmp(a[j - 1], key) > 0) { a[j] = a[j - 1]; j--; }
        a[j] = key;
    }
}

/* Selection sort: repeatedly pick the smallest remaining element. */
void selection_sort(void **a, size_t n, Cmp cmp)
{
    for (size_t i = 0; i + 1 < n; i++) {
        size_t min = i;
        for (size_t j = i + 1; j < n; j++)
            if (cmp(a[j], a[min]) < 0) min = j;
        if (min != i) swap_ptr(&a[i], &a[min]);
    }
}

int linear_search_menu_id(const MenuItem *arr, size_t n, int id)
{
    for (size_t i = 0; i < n; i++)
        if (arr[i].id == id) return (int)i;
    return -1;
}

/* Recursive binary search: halve the range each call (array must be sorted by id). */
static int bs_id(const MenuItem *arr, int lo, int hi, int id)
{
    if (lo > hi) return -1;
    int mid = lo + (hi - lo) / 2;
    if (arr[mid].id == id) return mid;
    if (arr[mid].id < id) return bs_id(arr, mid + 1, hi, id);
    return bs_id(arr, lo, mid - 1, id);
}

int binary_search_menu_id(const MenuItem *arr, size_t n, int id)
{
    return bs_id(arr, 0, (int)n - 1, id);
}

static int bs_name(void **a, int lo, int hi, const char *name)
{
    if (lo > hi) return -1;
    int mid = lo + (hi - lo) / 2;
    int c = str_icmp(((MenuItem *)a[mid])->name, name);
    if (c == 0) return mid;
    if (c < 0) return bs_name(a, mid + 1, hi, name);
    return bs_name(a, lo, mid - 1, name);
}

int binary_search_menu_name(void **sorted, size_t n, const char *name)
{
    return bs_name(sorted, 0, (int)n - 1, name);
}

size_t linear_search_menu_text(const char *text, void **out, size_t max)
{
    size_t k = 0;
    for (size_t i = 0; i < app.menu.n && k < max; i++)
        if (app.menu.v[i].active && str_icontains(app.menu.v[i].name, text))
            out[k++] = &app.menu.v[i];
    return k;
}

size_t linear_search_menu_category(Category c, void **out, size_t max)
{
    size_t k = 0;
    for (size_t i = 0; i < app.menu.n && k < max; i++)
        if (app.menu.v[i].active && app.menu.v[i].category == c)
            out[k++] = &app.menu.v[i];
    return k;
}

int cmp_menu_price(const void *a, const void *b)
{
    const MenuItem *x = a, *y = b;
    if (x->price != y->price) return x->price < y->price ? -1 : 1;
    return str_icmp(x->name, y->name);
}

int cmp_menu_name(const void *a, const void *b)
{
    return str_icmp(((const MenuItem *)a)->name, ((const MenuItem *)b)->name);
}

int cmp_order_date(const void *a, const void *b)
{
    const Order *x = a, *y = b;
    if (x->created != y->created) return x->created < y->created ? -1 : 1;
    return x->id - y->id;
}

int cmp_order_total_desc(const void *a, const void *b)
{
    const Order *x = a, *y = b;
    if (x->total != y->total) return x->total > y->total ? -1 : 1;
    return x->id - y->id;
}

int cmp_customer_spent_desc(const void *a, const void *b)
{
    const Customer *x = a, *y = b;
    if (x->spent != y->spent) return x->spent > y->spent ? -1 : 1;
    return x->id - y->id;
}

int cmp_sales_qty_desc(const void *a, const void *b)
{
    const SalesRow *x = a, *y = b;
    if (x->qty != y->qty) return x->qty > y->qty ? -1 : 1;
    return x->id - y->id;
}
