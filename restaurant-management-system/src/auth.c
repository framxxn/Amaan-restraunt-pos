/* auth.c - users, passwords, login and role-based access control */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "auth.h"
#include "app.h"
#include "ui.h"
#include "validation.h"

static const unsigned char matrix[PERM_COUNT][ROLE_COUNT] = {
    /*                          ADMIN MGR CASH */
    [PERM_MENU_EDIT]       = { 1, 0, 0 },
    [PERM_MENU_AVAIL]      = { 1, 1, 0 },
    [PERM_TABLE_MANAGE]    = { 1, 1, 0 },
    [PERM_ORDER_CANCEL]    = { 1, 1, 0 },
    [PERM_KITCHEN]         = { 1, 1, 0 },
    [PERM_DISCOUNT_MANUAL] = { 1, 1, 0 },
    [PERM_DISCOUNT_CONFIG] = { 1, 0, 0 },
    [PERM_INVENTORY]       = { 1, 1, 0 },
    [PERM_ANALYTICS]       = { 1, 1, 0 },
    [PERM_REPORTS]         = { 1, 1, 0 },
    [PERM_USERS]           = { 1, 0, 0 },
    [PERM_SETTINGS]        = { 1, 0, 0 },
    [PERM_REFUND]          = { 1, 1, 0 },
};

const char *role_name(Role r)
{
    static const char *n[] = { "Administrator", "Manager", "Cashier" };
    return (r >= 0 && r < ROLE_COUNT) ? n[r] : "?";
}

int auth_can(Role r, Permission p)
{
    if (r < 0 || r >= ROLE_COUNT || p < 0 || p >= PERM_COUNT) return 0;
    return matrix[p][r];
}

int auth_allowed(Permission p)
{
    if (app.session.active && auth_can(app.session.role, p)) return 1;
    ui_err("Access denied: the %s role cannot do this.", role_name(app.session.role));
    return 0;
}

/* Salted djb2 hash. Good enough for a classroom project, not for production. */
unsigned long auth_hash(const char *username, const char *password)
{
    char salted[128];
    snprintf(salted, sizeof salted, "RMS$%s$%s", username, password);
    return hash_string(salted);
}

static User *find_user(const char *username)
{
    for (size_t i = 0; i < app.users.n; i++)
        if (str_icmp(app.users.v[i].username, username) == 0) return &app.users.v[i];
    return NULL;
}

const User *auth_login(const char *username, const char *password)
{
    User *u = find_user(username);
    if (!u || !u->active || u->hash != auth_hash(u->username, password)) return NULL;
    app.session.active = 1;
    app.session.user_id = u->id;
    app.session.role = u->role;
    str_copy(app.session.name, sizeof app.session.name, u->username);
    return u;
}

void auth_logout(void) { memset(&app.session, 0, sizeof app.session); }

static int valid_username(const char *s)
{
    size_t n = strlen(s);
    if (n < 3 || n >= USER_LEN) return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '_') return 0;
    return 1;
}

Err auth_add_user(const char *username, const char *password, Role role)
{
    if (!valid_username(username) || strlen(password) < 6 || strlen(password) > 40 ||
        !is_safe_text(password) || role < 0 || role >= ROLE_COUNT) return ERR_INVALID;
    if (find_user(username)) return ERR_DUPLICATE;
    User u;
    memset(&u, 0, sizeof u);
    u.id = 1;
    for (size_t i = 0; i < app.users.n; i++)
        if (app.users.v[i].id >= u.id) u.id = app.users.v[i].id + 1;
    str_copy(u.username, sizeof u.username, username);
    u.hash = auth_hash(u.username, password);
    u.role = role;
    u.active = 1;
    VEC_PUSH(app.users, u);
    return OK;
}

Err auth_set_password(const char *username, const char *password)
{
    User *u = find_user(username);
    if (!u) return ERR_NOT_FOUND;
    if (strlen(password) < 6 || strlen(password) > 40 || !is_safe_text(password)) return ERR_INVALID;
    u->hash = auth_hash(u->username, password);
    return OK;
}

Err auth_set_active(const char *username, int active)
{
    User *u = find_user(username);
    if (!u) return ERR_NOT_FOUND;
    if (!active) {      /* never lock the system out of its last administrator */
        int admins = 0;
        for (size_t i = 0; i < app.users.n; i++)
            if (app.users.v[i].role == ROLE_ADMIN && app.users.v[i].active) admins++;
        if (u->role == ROLE_ADMIN && admins <= 1) return ERR_STATE;
    }
    u->active = active;
    return OK;
}

void auth_seed_defaults(void)
{
    auth_add_user("admin", "admin123", ROLE_ADMIN);
    auth_add_user("manager", "manager123", ROLE_MANAGER);
    auth_add_user("cashier", "cashier123", ROLE_CASHIER);
}

int auth_login_screen(void)
{
    ui_title("RESTAURANT MANAGEMENT SYSTEM");
    printf("%s", col(CL_BOLD));
    printf("                 POS TERMINAL\n");
    printf("%s", col(CL_RESET));
    ui_rule('=');
    printf("Type 'q' as the username to quit.\n");
    for (int attempt = 1; attempt <= 3; attempt++) {
        char user[64], pass[64];
        read_line("Username: ", user, sizeof user);
        if (strcmp(user, "q") == 0) return 0;
        read_line("Password: ", pass, sizeof pass);
        if (auth_login(user, pass)) {
            ui_ok("Welcome, %s (%s).", app.session.name, role_name(app.session.role));
            return 1;
        }
        ui_err("Invalid username or password (attempt %d of 3).", attempt);
    }
    ui_err("Too many failed attempts.");
    return 0;
}

static void list_users(void)
{
    ui_heading("USERS");
    printf("%-4s %-16s %-14s %s\n", "ID", "Username", "Role", "Status");
    for (size_t i = 0; i < app.users.n; i++) {
        const User *u = &app.users.v[i];
        printf("%-4d %-16s %-14s %s\n", u->id, u->username, role_name(u->role),
               u->active ? "Active" : "Disabled");
    }
}

void auth_users_menu(void)
{
    if (!auth_allowed(PERM_USERS)) return;
    for (;;) {
        list_users();
        printf("\n1. Add user\n2. Reset password\n3. Enable/disable user\n0. Back\n");
        int c = read_int("Enter your choice: ", 0, 3);
        if (c == 0) return;
        char name[64], pass[64];
        if (c == 1) {
            read_line("New username (letters, digits, _): ", name, sizeof name);
            read_line("Password (min 6 chars): ", pass, sizeof pass);
            ui_info("Roles: 1=Admin 2=Manager 3=Cashier");
            int r = read_int("Role: ", 1, 3) - 1;
            Err e = auth_add_user(name, pass, (Role)r);
            if (e == OK) ui_ok("User created."); else ui_err("%s.", err_text(e));
        } else if (c == 2) {
            read_line("Username: ", name, sizeof name);
            read_line("New password (min 6 chars): ", pass, sizeof pass);
            Err e = auth_set_password(name, pass);
            if (e == OK) ui_ok("Password updated."); else ui_err("%s.", err_text(e));
        } else {
            read_line("Username: ", name, sizeof name);
            if (str_icmp(name, app.session.name) == 0) { ui_err("You cannot disable your own account."); continue; }
            int on = confirm("Enable this user? (n = disable)");
            Err e = auth_set_active(name, on);
            if (e == OK) ui_ok("User updated."); else ui_err("%s.", err_text(e));
        }
    }
}
