/* storage.c - text-file persistence.
   Every file looks like:   #RMS|<name>|1   <records, one per line, '|' separated>   #END|<count>|<checksum>
   Saving writes <file>.tmp first, keeps the previous version as <file>.bak, then renames the new file
   into place. Loading verifies header, record count and checksum, falls back to the backup, and
   as a last resort salvages the records that still parse. */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "storage.h"
#include "app.h"
#include "auth.h"
#include "menu.h"
#include "order.h"
#include "table.h"
#include "validation.h"

char g_data_dir[128] = "data";
int  g_storage_quiet = 0;

static int g_warnings;

static void warn(const char *fmt, ...)
{
    g_warnings++;
    if (g_storage_quiet) return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[storage] ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

void storage_path(const char *name, char *buf, size_t cap)
{
    snprintf(buf, cap, "%s/%s.dat", g_data_dir, name);
}

/* ------------------------------ writing ------------------------------ */

typedef struct { FILE *f; unsigned long sum; size_t count; int err; } Writer;

static void put(Writer *w, const char *fmt, ...)
{
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof line) { w->err = 1; return; }
    w->sum = (w->sum * 31UL + hash_string(line)) & 0xFFFFFFFFUL;
    w->count++;
    if (fputs(line, w->f) == EOF || fputc('\n', w->f) == EOF) w->err = 1;
}

static int save_file(const char *name, void (*fn)(Writer *))
{
    char path[256], tmp[270], bak[270];
    storage_path(name, path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    snprintf(bak, sizeof bak, "%s.bak", path);
    FILE *f = fopen(tmp, "w");
    if (!f) { warn("cannot write %s: %s", tmp, strerror(errno)); return -1; }
    Writer w = { f, 0, 0, 0 };
    fprintf(f, "#RMS|%s|1\n", name);
    fn(&w);
    fprintf(f, "#END|%zu|%08lx\n", w.count, w.sum);
    if (fflush(f) != 0 || ferror(f)) w.err = 1;
    if (fclose(f) != 0) w.err = 1;
    if (w.err) { warn("failed while writing %s", name); remove(tmp); return -1; }
    if (file_exists(path)) {
        remove(bak);
        if (rename(path, bak) != 0) { warn("cannot create backup of %s", name); remove(tmp); return -1; }
    }
    if (rename(tmp, path) != 0) {
        warn("cannot replace %s: %s", path, strerror(errno));
        rename(bak, path);                      /* put the old version back */
        remove(tmp);
        return -1;
    }
    return 0;
}

static void w_users(Writer *w)
{ for (size_t i = 0; i < app.users.n; i++) { const User *u = &app.users.v[i];
    put(w, "%d|%s|%lu|%d|%d", u->id, u->username, u->hash, (int)u->role, u->active); } }

static void w_menu(Writer *w)
{ for (size_t i = 0; i < app.menu.n; i++) { const MenuItem *m = &app.menu.v[i];
    put(w, "%d|%s|%d|%s|%lld|%d|%d|%d|%d|%d", m->id, m->name, (int)m->category, m->desc, m->price,
        m->qty, m->prep_min, m->available, m->veg, m->active); } }

static void w_tables(Writer *w)
{ for (size_t i = 0; i < app.tables.n; i++) { const Table *t = &app.tables.v[i];
    put(w, "%d|%d|%d|%d|%d|%s", t->id, t->capacity, (int)t->status, t->order_id, t->guests, t->reserved_for); } }

static void w_customers(Writer *w)
{ for (size_t i = 0; i < app.customers.n; i++) { const Customer *c = &app.customers.v[i];
    put(w, "%d|%s|%s|%d|%lld|%d", c->id, c->name, c->phone, c->visits, c->spent, c->points); } }

static void w_orders(Writer *w)
{ for (size_t i = 0; i < app.orders.n; i++) { const Order *o = &app.orders.v[i];
    put(w, "%d|%d|%d|%d|%d|%d|%lld|%lld|%lld|%s|%d|%lld|%d|%lld|%lld|%lld|%lld|%d|%d|%d",
        o->id, o->customer_id, o->table_id, o->guests, (int)o->type, (int)o->status,
        (long long)o->created, (long long)o->confirmed_at, (long long)o->updated, o->coupon,
        (int)o->manual_type, o->manual_value, o->redeem_points, o->subtotal, o->discount, o->tax,
        o->total, o->billed, o->paid, o->stock_deducted); } }

static void w_items(Writer *w)
{ for (size_t i = 0; i < app.orders.n; i++)
    for (const OrderItem *it = app.orders.v[i].head; it; it = it->next)
        put(w, "%d|%d|%s|%d|%lld", app.orders.v[i].id, it->item_id, it->name, it->qty, it->unit_price); }

static void w_payments(Writer *w)
{ for (size_t i = 0; i < app.payments.n; i++) { const Payment *p = &app.payments.v[i];
    char d1[40] = "", d2[40] = "";
    if (p->method == PAY_CASH) { snprintf(d1, sizeof d1, "%lld", p->detail.cash.tendered); snprintf(d2, sizeof d2, "%lld", p->detail.cash.change); }
    else if (p->method == PAY_UPI) { snprintf(d1, sizeof d1, "%s", p->detail.upi.upi_id); snprintf(d2, sizeof d2, "%s", p->detail.upi.txn); }
    else { snprintf(d1, sizeof d1, "%s", p->detail.card.last4); snprintf(d2, sizeof d2, "%s", p->detail.card.auth); }
    put(w, "%d|%d|%s|%d|%lld|%lld|%lld|%lld|%lld|%d|%lld|%s|%d|%d|%d|%s|%s", p->id, p->order_id, p->receipt_id,
        (int)p->method, p->subtotal, p->discount, p->tax, p->amount, (long long)p->time, (int)p->status,
        (long long)p->refunded_at, p->refund_reason, p->points_earned, p->points_redeemed, p->gst_bp, d1, d2); } }

static void w_ingredients(Writer *w)
{ for (size_t i = 0; i < app.ingredients.n; i++) { const Ingredient *g = &app.ingredients.v[i];
    put(w, "%d|%s|%s|%lld|%lld|%lld|%s|%lld", g->id, g->name, g->unit, g->qty, g->min_level, g->cost,
        g->supplier, (long long)g->expiry); } }

static void w_recipes(Writer *w)
{ for (size_t i = 0; i < app.recipes.n; i++) put(w, "%d|%d|%lld", app.recipes.v[i].item_id, app.recipes.v[i].ing_id, app.recipes.v[i].qty); }

static void w_moves(Writer *w)
{ for (size_t i = 0; i < app.moves.n; i++) { const StockMove *m = &app.moves.v[i];
    put(w, "%d|%d|%lld|%d|%s|%lld", m->id, m->ing_id, m->delta, m->order_id, m->reason, (long long)m->time); } }

static void w_coupons(Writer *w)
{ for (size_t i = 0; i < app.coupons.n; i++) { const Coupon *c = &app.coupons.v[i];
    put(w, "%s|%d|%lld|%lld|%lld|%lld|%d|%d|%d", c->code, (int)c->type, c->value, c->min_order,
        c->max_discount, (long long)c->expiry, c->limit, c->used, c->active); } }

static void w_settings(Writer *w)
{ const Settings *s = &app.settings;
  put(w, "%s|%d|%lld|%d|%lld|%d|%d|%d|%lld|%lld", s->restaurant, s->gst_bp, s->tier1_min, s->tier1_pct,
      s->tier2_min, s->tier2_pct, s->first_order_pct, s->mgr_max_pct, s->spend_per_point, s->point_value); }

int storage_save_all(void)
{
    int fails = 0;
    if (make_dir(g_data_dir) != 0) { warn("cannot create data folder %s", g_data_dir); return 1; }
    fails += save_file("settings", w_settings) != 0;
    fails += save_file("users", w_users) != 0;
    fails += save_file("menu", w_menu) != 0;
    fails += save_file("tables", w_tables) != 0;
    fails += save_file("customers", w_customers) != 0;
    fails += save_file("orders", w_orders) != 0;
    fails += save_file("order_items", w_items) != 0;
    fails += save_file("payments", w_payments) != 0;
    fails += save_file("inventory", w_ingredients) != 0;
    fails += save_file("recipes", w_recipes) != 0;
    fails += save_file("stock_moves", w_moves) != 0;
    fails += save_file("coupons", w_coupons) != 0;
    return fails;
}

/* ------------------------------ reading ------------------------------ */

typedef struct { char **v; size_t n, cap; } Lines;
enum { LS_OK, LS_MISSING, LS_CORRUPT };

static void lines_free(Lines *L)
{
    for (size_t i = 0; i < L->n; i++) free(L->v[i]);
    free(L->v);
    L->v = NULL; L->n = L->cap = 0;
}

static void lines_add(Lines *L, const char *s)
{
    if (L->n == L->cap) {
        size_t nc = L->cap ? L->cap * 2 : 64;
        char **p = realloc(L->v, nc * sizeof *p);
        if (!p) fatal("out of memory");
        L->v = p; L->cap = nc;
    }
    size_t len = strlen(s);
    char *c = malloc(len + 1);
    if (!c) fatal("out of memory");
    memcpy(c, s, len + 1);
    L->v[L->n++] = c;
}

/* Reads a data file. Record lines go into L; the return value says whether the file is trustworthy. */
static int read_store(const char *path, const char *name, Lines *L)
{
    FILE *f = fopen(path, "r");
    if (!f) return errno == ENOENT ? LS_MISSING : LS_CORRUPT;
    char buf[1100], header[80];
    int ok = 1, have_header = 0, have_end = 0;
    size_t count = 0;
    unsigned long sum = 0, file_sum = 0;
    size_t file_count = 0;
    snprintf(header, sizeof header, "#RMS|%s|1", name);
    while (fgets(buf, sizeof buf, f)) {
        size_t n = strlen(buf);
        if (n > 0 && buf[n - 1] == '\n') buf[--n] = '\0';
        else if (!feof(f)) { ok = 0; int c; while ((c = fgetc(f)) != '\n' && c != EOF) { } continue; }
        if (n > 0 && buf[n - 1] == '\r') buf[--n] = '\0';
        if (strcmp(buf, header) == 0 && !have_header && count == 0) { have_header = 1; continue; }
        if (strncmp(buf, "#END|", 5) == 0) {
            if (sscanf(buf + 5, "%zu|%lx", &file_count, &file_sum) == 2) have_end = 1; else ok = 0;
            continue;
        }
        if (buf[0] == '#' || buf[0] == '\0') { ok = 0; continue; }
        lines_add(L, buf);
        sum = (sum * 31UL + hash_string(buf)) & 0xFFFFFFFFUL;
        count++;
    }
    int read_error = ferror(f);
    fclose(f);
    if (read_error || !have_header || !have_end || !ok || file_count != count || file_sum != sum) return LS_CORRUPT;
    return LS_OK;
}

static int split(char *line, char **f, int max)
{
    int n = 0;
    f[n++] = line;
    for (char *p = line; *p; p++)
        if (*p == '|') { *p = '\0'; if (n < max) f[n++] = p + 1; else return -1; }
    return n;
}

#define NUM(i, dst, lo, hi)                                                  \
    do {                                                                     \
        long long t_;                                                        \
        if (!parse_ll(f[i], &t_) || t_ < (long long)(lo) || t_ > (long long)(hi)) \
            return 0;                                                        \
        (dst) = t_;                                                          \
    } while (0)
#define STR(i, dst) do { if (strlen(f[i]) >= sizeof(dst)) return 0; str_copy((dst), sizeof(dst), f[i]); } while (0)
#define BIG 1000000000000LL

static int p_users(char **f, int nf)
{
    User u; memset(&u, 0, sizeof u);
    if (nf != 5) return 0;
    long long role, hash;
    NUM(0, u.id, 1, 1000000); STR(1, u.username); NUM(2, hash, 0, 0xFFFFFFFFLL); NUM(3, role, 0, ROLE_COUNT - 1); NUM(4, u.active, 0, 1);
    u.hash = (unsigned long)hash; u.role = (Role)role;
    for (size_t i = 0; i < app.users.n; i++) if (app.users.v[i].id == u.id || str_icmp(app.users.v[i].username, u.username) == 0) return 0;
    VEC_PUSH(app.users, u);
    return 1;
}

static int p_menu(char **f, int nf)
{
    MenuItem m; memset(&m, 0, sizeof m);
    if (nf != 10) return 0;
    long long cat;
    NUM(0, m.id, 1, 1000000); STR(1, m.name); NUM(2, cat, 0, CAT_COUNT - 1); STR(3, m.desc); NUM(4, m.price, 0, BIG);
    NUM(5, m.qty, 0, 1000000); NUM(6, m.prep_min, 0, 1000); NUM(7, m.available, 0, 1); NUM(8, m.veg, 0, 1); NUM(9, m.active, 0, 1);
    m.category = (Category)cat;
    for (size_t i = 0; i < app.menu.n; i++) if (app.menu.v[i].id == m.id) return 0;
    VEC_PUSH(app.menu, m);
    return 1;
}

static int p_tables(char **f, int nf)
{
    Table t; memset(&t, 0, sizeof t);
    if (nf != 6) return 0;
    long long st;
    NUM(0, t.id, 1, 100000); NUM(1, t.capacity, 1, 100); NUM(2, st, 0, TBL_RESERVED); NUM(3, t.order_id, 0, 100000000);
    NUM(4, t.guests, 0, 100); STR(5, t.reserved_for);
    t.status = (TableStatus)st;
    for (size_t i = 0; i < app.tables.n; i++) if (app.tables.v[i].id == t.id) return 0;
    VEC_PUSH(app.tables, t);
    return 1;
}

static int p_customers(char **f, int nf)
{
    Customer c; memset(&c, 0, sizeof c);
    if (nf != 6) return 0;
    NUM(0, c.id, 1, 100000000); STR(1, c.name); STR(2, c.phone); NUM(3, c.visits, 0, 10000000); NUM(4, c.spent, 0, BIG); NUM(5, c.points, 0, 100000000);
    for (size_t i = 0; i < app.customers.n; i++) if (app.customers.v[i].id == c.id) return 0;
    VEC_PUSH(app.customers, c);
    return 1;
}

static int p_orders(char **f, int nf)
{
    Order o; memset(&o, 0, sizeof o);
    if (nf != 20) return 0;
    long long type, st, cr, cf, up, mt;
    NUM(0, o.id, 1, 1000000000); NUM(1, o.customer_id, 0, 100000000); NUM(2, o.table_id, 0, 100000); NUM(3, o.guests, 0, 100);
    NUM(4, type, 0, 1); NUM(5, st, 0, ST_COUNT - 1); NUM(6, cr, 0, BIG); NUM(7, cf, 0, BIG); NUM(8, up, 0, BIG);
    STR(9, o.coupon); NUM(10, mt, 0, 2); NUM(11, o.manual_value, 0, BIG); NUM(12, o.redeem_points, 0, 100000000);
    NUM(13, o.subtotal, 0, BIG); NUM(14, o.discount, 0, BIG); NUM(15, o.tax, 0, BIG); NUM(16, o.total, 0, BIG);
    NUM(17, o.billed, 0, 1); NUM(18, o.paid, 0, 1); NUM(19, o.stock_deducted, 0, 1);
    o.type = (OrderType)type; o.status = (OrderStatus)st; o.created = (time_t)cr; o.confirmed_at = (time_t)cf;
    o.updated = (time_t)up; o.manual_type = (DiscType)mt;
    if (order_find(o.id)) return 0;
    VEC_PUSH(app.orders, o);
    return 1;
}

static int p_items(char **f, int nf)
{
    int oid;
    OrderItem tmp; memset(&tmp, 0, sizeof tmp);
    if (nf != 5) return 0;
    NUM(0, oid, 1, 1000000000); NUM(1, tmp.item_id, 1, 1000000); STR(2, tmp.name); NUM(3, tmp.qty, 1, MAX_QTY); NUM(4, tmp.unit_price, 0, BIG);
    Order *o = order_find(oid);
    if (!o) return 0;
    OrderItem *n = malloc(sizeof *n);
    if (!n) fatal("out of memory");
    *n = tmp;
    n->next = NULL;
    OrderItem **pp = &o->head;
    while (*pp) pp = &(*pp)->next;
    *pp = n;
    return 1;
}

static int p_payments(char **f, int nf)
{
    Payment p; memset(&p, 0, sizeof p);
    if (nf != 17) return 0;
    long long m, st, t, rt;
    NUM(0, p.id, 1, 1000000000); NUM(1, p.order_id, 1, 1000000000); STR(2, p.receipt_id); NUM(3, m, 0, 2);
    NUM(4, p.subtotal, 0, BIG); NUM(5, p.discount, 0, BIG); NUM(6, p.tax, 0, BIG); NUM(7, p.amount, 0, BIG);
    NUM(8, t, 0, BIG); NUM(9, st, 0, 1); NUM(10, rt, 0, BIG); STR(11, p.refund_reason);
    NUM(12, p.points_earned, 0, 100000000); NUM(13, p.points_redeemed, 0, 100000000); NUM(14, p.gst_bp, 0, 10000);
    p.method = (PayMethod)m; p.status = (PayStatus)st; p.time = (time_t)t; p.refunded_at = (time_t)rt;
    if (m == PAY_CASH) { NUM(15, p.detail.cash.tendered, 0, BIG); NUM(16, p.detail.cash.change, 0, BIG); }
    else if (m == PAY_UPI) { STR(15, p.detail.upi.upi_id); STR(16, p.detail.upi.txn); }
    else { STR(15, p.detail.card.last4); STR(16, p.detail.card.auth); }
    for (size_t i = 0; i < app.payments.n; i++) if (app.payments.v[i].id == p.id) return 0;
    VEC_PUSH(app.payments, p);
    return 1;
}

static int p_ingredients(char **f, int nf)
{
    Ingredient g; memset(&g, 0, sizeof g);
    if (nf != 8) return 0;
    long long ex;
    NUM(0, g.id, 1, 1000000); STR(1, g.name); STR(2, g.unit); NUM(3, g.qty, 0, BIG); NUM(4, g.min_level, 0, BIG);
    NUM(5, g.cost, 0, BIG); STR(6, g.supplier); NUM(7, ex, 0, BIG);
    g.expiry = (time_t)ex;
    for (size_t i = 0; i < app.ingredients.n; i++) if (app.ingredients.v[i].id == g.id) return 0;
    VEC_PUSH(app.ingredients, g);
    return 1;
}

static int p_recipes(char **f, int nf)
{
    Recipe r;
    if (nf != 3) return 0;
    NUM(0, r.item_id, 1, 1000000); NUM(1, r.ing_id, 1, 1000000); NUM(2, r.qty, 1, 100000000);
    VEC_PUSH(app.recipes, r);
    return 1;
}

static int p_moves(char **f, int nf)
{
    StockMove m; memset(&m, 0, sizeof m);
    if (nf != 6) return 0;
    long long t;
    NUM(0, m.id, 1, 1000000000); NUM(1, m.ing_id, 1, 1000000); NUM(2, m.delta, -BIG, BIG); NUM(3, m.order_id, 0, 1000000000);
    STR(4, m.reason); NUM(5, t, 0, BIG);
    m.time = (time_t)t;
    VEC_PUSH(app.moves, m);
    return 1;
}

static int p_coupons(char **f, int nf)
{
    Coupon c; memset(&c, 0, sizeof c);
    if (nf != 9) return 0;
    long long type, ex;
    STR(0, c.code); NUM(1, type, 1, 2); NUM(2, c.value, 0, BIG); NUM(3, c.min_order, 0, BIG); NUM(4, c.max_discount, 0, BIG);
    NUM(5, ex, 0, BIG); NUM(6, c.limit, 0, 100000000); NUM(7, c.used, 0, 100000000); NUM(8, c.active, 0, 1);
    c.type = (DiscType)type; c.expiry = (time_t)ex;
    for (size_t i = 0; i < app.coupons.n; i++) if (str_icmp(app.coupons.v[i].code, c.code) == 0) return 0;
    VEC_PUSH(app.coupons, c);
    return 1;
}

static int p_settings(char **f, int nf)
{
    Settings s; settings_defaults(&s);
    if (nf != 10) return 0;
    STR(0, s.restaurant); NUM(1, s.gst_bp, 0, 10000); NUM(2, s.tier1_min, 0, BIG); NUM(3, s.tier1_pct, 0, 100);
    NUM(4, s.tier2_min, 0, BIG); NUM(5, s.tier2_pct, 0, 100); NUM(6, s.first_order_pct, 0, 100); NUM(7, s.mgr_max_pct, 0, 100);
    NUM(8, s.spend_per_point, 1, BIG); NUM(9, s.point_value, 0, BIG);
    app.settings = s;
    return 1;
}

/* Loads one file. Returns 1 if any data source existed, 0 if the file is simply missing. */
static int load_file(const char *name, int (*parse)(char **, int))
{
    char path[256], bak[270];
    storage_path(name, path, sizeof path);
    snprintf(bak, sizeof bak, "%s.bak", path);
    Lines main_l = { 0 }, bak_l = { 0 };
    Lines *use = NULL;
    int sm = read_store(path, name, &main_l);
    if (sm == LS_OK) use = &main_l;
    else {
        int sb = read_store(bak, name, &bak_l);
        if (sb == LS_OK) {
            use = &bak_l;
            warn("%s.dat was %s - restored from the backup copy.", name, sm == LS_MISSING ? "missing" : "damaged");
        } else if (sm == LS_CORRUPT) {
            use = &main_l;
            warn("%s.dat is damaged and there is no good backup - keeping the records that are still readable.", name);
        } else if (sb == LS_CORRUPT) {
            use = &bak_l;
            warn("%s.dat is missing and its backup is damaged - keeping the readable records.", name);
        }
    }
    if (!use) { lines_free(&main_l); lines_free(&bak_l); return 0; }
    int bad = 0;
    for (size_t i = 0; i < use->n; i++) {
        char *fields[24];
        int nf = split(use->v[i], fields, 24);
        if (nf < 0 || !parse(fields, nf)) bad++;
    }
    if (bad) warn("%s: %d invalid record(s) skipped.", name, bad);
    lines_free(&main_l); lines_free(&bak_l);
    return 1;
}

static void fix_references(void)
{
    menu_sort_by_id();
    for (size_t i = 0; i < app.tables.n; i++) {          /* a table may only point at a real, active order */
        Table *t = &app.tables.v[i];
        if (t->order_id) {
            const Order *o = order_find(t->order_id);
            if (!o || !order_is_active(o)) { t->order_id = 0; if (t->status == TBL_OCCUPIED) t->guests = 0, t->status = TBL_AVAILABLE; }
        }
    }
}

int storage_load_all(void)
{
    Session keep = app.session;
    app_free();
    app_init();
    app.session = keep;
    g_warnings = 0;
    load_file("settings", p_settings);
    if (!load_file("users", p_users) || app.users.n == 0) auth_seed_defaults();
    load_file("menu", p_menu);
    if (!load_file("tables", p_tables) || app.tables.n == 0) table_create_defaults(DEFAULT_TABLES);
    load_file("customers", p_customers);
    load_file("orders", p_orders);
    load_file("order_items", p_items);
    load_file("payments", p_payments);
    load_file("inventory", p_ingredients);
    load_file("recipes", p_recipes);
    load_file("stock_moves", p_moves);
    load_file("coupons", p_coupons);
    fix_references();
    return g_warnings;
}

int storage_switch_dir(const char *dir)
{
    int fails = storage_save_all();
    if (fails) return -1;
    str_copy(g_data_dir, sizeof g_data_dir, dir);
    make_dir(g_data_dir);
    return storage_load_all();
}
