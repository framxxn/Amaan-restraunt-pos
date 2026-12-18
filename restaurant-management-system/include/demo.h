/* demo.h - fictional demo data and scripted scenarios */
#ifndef DEMO_H
#define DEMO_H
#include "types.h"

#define DEMO_DIR "data_demo"

int  demo_active(void);
Err  demo_reset(void);                 /* only works inside DEMO_DIR */
Err  demo_seed_starter(void);         /* menu, recipes, inventory, coupons (menu must be empty) */
void demo_run_scenario(char which);    /* 'A'..'G' */
void demo_run_all(void);
void demo_ui(void);
#endif
