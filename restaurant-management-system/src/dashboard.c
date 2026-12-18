/* dashboard.c - main menu, quick status and system settings */
#include <stdio.h>
#include <string.h>
#include "dashboard.h"
#include "analytics.h"
#include "app.h"
#include "auth.h"
#include "billing.h"
#include "customer.h"
#include "demo.h"
#include "discount.h"
#include "inventory.h"
#include "kitchen.h"
#include "menu.h"
#include "order.h"
#include "reports.h"
#include "storage.h"
#include "table.h"
#include "ui.h"
#include "validation.h"

static void persist(void)
{
    if (storage_save_all() != 0) ui_err("Some data could not be saved - check folder permissions.");
}

void settings_ui(void)
{
    if (!auth_allowed(PERM_SETTINGS)) return;
    for (;;) {
        char g[32];
        snprintf(g, sizeof g, "%d.%02d%%", app.settings.gst_bp / 100, app.settings.gst_bp % 100);
        ui_heading("SYSTEM SETTINGS");
        printf("Restaurant: %s | GST: %s (demonstration rate) | Data folder: %s\n", app.settings.restaurant, g, g_data_dir);
        printf("1. Change restaurant name\n2. Set GST rate\n3. Manage users\n4. Toggle colours\n"
               "5. Demo mode and scenarios\n6. Load starter menu and inventory (empty menu only)\n7. Save data now\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 7);
        char in[NAME_LEN + 16];
        if (c == 0) return;
        if (c == 1) {
            read_line("New name: ", in, sizeof in);
            if (validate_name(in)) { str_copy(app.settings.restaurant, sizeof app.settings.restaurant, in); ui_ok("Name updated."); }
            else ui_err("Invalid name.");
        } else if (c == 2) {
            read_line("GST percent (0-28, e.g. 5 or 2.5): ", in, sizeof in);
            Money bp;      /* parse_money gives hundredths, which is exactly basis points */
            if (parse_money(in, &bp) && bp <= 2800) { app.settings.gst_bp = (int)bp; ui_ok("GST rate updated."); }
            else ui_err("Invalid rate.");
        } else if (c == 3) auth_users_menu();
        else if (c == 4) { g_plain = !g_plain; ui_ok("Colour mode is now %s.", g_plain ? "OFF (plain text)" : "ON"); }
        else if (c == 5) demo_ui();
        else if (c == 6) {
            Err e = demo_seed_starter();
            if (e == OK) ui_ok("Starter menu, recipes, inventory and coupons loaded.");
            else ui_err("The menu is not empty, so nothing was loaded.");
        } else { persist(); ui_ok("Saved."); }
    }
}

static void print_header(void)
{
    ui_title("RESTAURANT MANAGEMENT SYSTEM");
    printf("%*s\n", 31, "POS TERMINAL");
    ui_rule('=');
    printf("%s\n", app.settings.restaurant);
    printf("Welcome, %s (%s)\n", app.session.name, role_name(app.session.role));
    printf("SYSTEM STATUS: %sONLINE%s%s\n", col(CL_GREEN), col(CL_RESET),
           demo_active() ? "   [DEMO MODE - fictional data]" : "");
    int active = 0;
    for (size_t i = 0; i < app.orders.n; i++) if (order_is_active(&app.orders.v[i])) active++;
    time_t today = day_start(time(NULL));
    char rev[32];
    fmt_money(analytics_revenue(today, day_add(today, 1)), rev, sizeof rev);
    printf("Active orders: %d | Tables occupied: %d/%zu | Low stock: %zu | Today: %s\n", active,
           table_count_status(TBL_OCCUPIED), app.tables.n, inventory_low_count(), rev);
}

void dashboard_run(void)
{
    static const struct { const char *name; int perm; } items[] = {
        { "Menu Management", -1 }, { "Table Management", -1 }, { "Customer Management", -1 },
        { "Order Management", -1 }, { "Kitchen Dashboard", PERM_KITCHEN }, { "Billing and Payments", -1 },
        { "Inventory Management", PERM_INVENTORY }, { "Discounts and Coupons", -1 },
        { "Sales Analytics", PERM_ANALYTICS }, { "Reports", PERM_REPORTS }, { "System Settings", PERM_SETTINGS },
    };
    for (;;) {
        print_header();
        ui_heading("MAIN DASHBOARD");
        for (int i = 0; i < 11; i++) {
            int locked = items[i].perm >= 0 && !auth_can(app.session.role, (Permission)items[i].perm);
            printf("%2d. %s%s%s%s\n", i + 1, locked ? col(CL_DIM) : "", items[i].name,
                   locked ? " [restricted]" : "", col(CL_RESET));
        }
        printf(" 0. Logout\n");
        ui_rule('-');
        int c = read_int("Enter your choice: ", 0, 11);
        switch (c) {
        case 0: return;
        case 1: menu_ui(); break;
        case 2: table_ui(); break;
        case 3: customer_ui(); break;
        case 4: order_ui(); break;
        case 5: kitchen_ui(); break;
        case 6: billing_ui(); break;
        case 7: inventory_ui(); break;
        case 8: discount_ui(); break;
        case 9: analytics_ui(); break;
        case 10: reports_ui(); break;
        case 11: settings_ui(); break;
        }
        persist();
    }
}
