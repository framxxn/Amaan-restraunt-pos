/* kitchen.h - kitchen display and status workflow */
#ifndef KITCHEN_H
#define KITCHEN_H
#include "types.h"

typedef enum { KF_ALL, KF_PENDING, KF_PREPARING, KF_READY, KF_COMPLETED } KitchenFilter;

Err    kitchen_advance(int order_id);
void **kitchen_collect(KitchenFilter f, size_t *n);   /* oldest first; caller frees */
void   kitchen_ui(void);
#endif
