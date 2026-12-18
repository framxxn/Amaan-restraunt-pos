/* app.c - the global in-memory database */
#include <string.h>
#include "app.h"
#include "order.h"

AppData app;

void settings_defaults(Settings *s)
{
    memset(s, 0, sizeof *s);
    str_copy(s->restaurant, sizeof s->restaurant, "Spice Route Restaurant");
    s->gst_bp = 500;                       /* demonstration setting, not tax advice */
    s->tier1_min = 50000;  s->tier1_pct = 10;     /* above Rs.500  -> 10% */
    s->tier2_min = 100000; s->tier2_pct = 15;     /* above Rs.1000 -> 15% */
    s->first_order_pct = 10;
    s->mgr_max_pct = 20;
    s->spend_per_point = 10000;            /* 1 point per Rs.100 */
    s->point_value = 100;                  /* 1 point = Rs.1 */
}

void app_init(void)
{
    memset(&app, 0, sizeof app);
    settings_defaults(&app.settings);
}

void app_free(void)
{
    for (size_t i = 0; i < app.orders.n; i++) order_free_items(&app.orders.v[i]);
    VEC_CLEAR(app.users);
    VEC_CLEAR(app.menu);
    VEC_CLEAR(app.tables);
    VEC_CLEAR(app.customers);
    VEC_CLEAR(app.orders);
    VEC_CLEAR(app.payments);
    VEC_CLEAR(app.ingredients);
    VEC_CLEAR(app.recipes);
    VEC_CLEAR(app.moves);
    VEC_CLEAR(app.coupons);
}
