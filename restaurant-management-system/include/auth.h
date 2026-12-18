/* auth.h - login, roles and role-based access control */
#ifndef AUTH_H
#define AUTH_H
#include "types.h"

typedef enum {
    PERM_MENU_EDIT, PERM_MENU_AVAIL, PERM_TABLE_MANAGE, PERM_ORDER_CANCEL,
    PERM_KITCHEN, PERM_DISCOUNT_MANUAL, PERM_DISCOUNT_CONFIG, PERM_INVENTORY,
    PERM_ANALYTICS, PERM_REPORTS, PERM_USERS, PERM_SETTINGS, PERM_REFUND,
    PERM_COUNT
} Permission;

const char *role_name(Role r);
int  auth_can(Role r, Permission p);
int  auth_allowed(Permission p);               /* current session; prints a message if denied */
unsigned long auth_hash(const char *username, const char *password);
const User *auth_login(const char *username, const char *password);
void auth_logout(void);
Err  auth_add_user(const char *username, const char *password, Role role);
Err  auth_set_password(const char *username, const char *password);
Err  auth_set_active(const char *username, int active);
void auth_seed_defaults(void);
int  auth_login_screen(void);                  /* 1 = logged in, 0 = quit */
void auth_users_menu(void);
#endif
