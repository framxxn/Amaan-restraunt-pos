/* app.h - the single in-memory database (dynamic arrays) used by every module */
#ifndef APP_H
#define APP_H

#include <stdlib.h>
#include "types.h"
#include "utils.h"

/* Appends one element to a growable array, doubling the capacity when full. */
#define VEC_PUSH(vec, item)                                              \
    do {                                                                 \
        if ((vec).n == (vec).cap) {                                      \
            size_t nc_ = (vec).cap ? (vec).cap * 2 : 8;                  \
            void *p_ = realloc((vec).v, nc_ * sizeof *(vec).v);          \
            if (!p_) fatal("out of memory");                             \
            (vec).v = p_;                                                \
            (vec).cap = nc_;                                             \
        }                                                                \
        (vec).v[(vec).n++] = (item);                                     \
    } while (0)

#define VEC_CLEAR(vec) do { free((vec).v); (vec).v = NULL; (vec).n = 0; (vec).cap = 0; } while (0)

typedef struct {
    int active;
    int user_id;
    Role role;
    char name[USER_LEN];
} Session;

typedef struct {
    struct { User *v;        size_t n, cap; } users;
    struct { MenuItem *v;    size_t n, cap; } menu;
    struct { Table *v;       size_t n, cap; } tables;
    struct { Customer *v;    size_t n, cap; } customers;
    struct { Order *v;       size_t n, cap; } orders;
    struct { Payment *v;     size_t n, cap; } payments;
    struct { Ingredient *v;  size_t n, cap; } ingredients;
    struct { Recipe *v;      size_t n, cap; } recipes;
    struct { StockMove *v;   size_t n, cap; } moves;
    struct { Coupon *v;      size_t n, cap; } coupons;
    Settings settings;
    Session session;
} AppData;

extern AppData app;

void app_init(void);        /* empty database with default settings */
void app_free(void);        /* release every dynamic allocation */
void settings_defaults(Settings *s);

#endif
