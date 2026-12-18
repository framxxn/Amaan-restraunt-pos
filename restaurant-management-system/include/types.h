/* types.h - shared enumerations and record structures for the whole project */
#ifndef TYPES_H
#define TYPES_H

#include <stddef.h>
#include <time.h>

#define NAME_LEN   48
#define DESC_LEN   96
#define PHONE_LEN  16
#define CODE_LEN   16
#define USER_LEN   24
#define MAX_QTY    99
#define PAGE_SIZE  10
#define DEFAULT_TABLES 20

/* All money is stored as a whole number of paise (1 rupee = 100 paise). */
typedef long long Money;

/* Result codes returned by the logic functions. */
typedef enum {
    OK = 0,
    ERR_INVALID = -1,
    ERR_NOT_FOUND = -2,
    ERR_DUPLICATE = -3,
    ERR_STOCK = -4,
    ERR_STATE = -5,
    ERR_DENIED = -6,
    ERR_IO = -7,
    ERR_LIMIT = -8,
    ERR_MEM = -9,
    ERR_EXPIRED = -10
} Err;

typedef enum { ROLE_ADMIN, ROLE_MANAGER, ROLE_CASHIER, ROLE_COUNT } Role;

typedef enum {
    CAT_STARTER, CAT_MAIN, CAT_BREAD, CAT_RICE,
    CAT_BEVERAGE, CAT_DESSERT, CAT_COMBO, CAT_COUNT
} Category;

typedef enum { ORD_DINE_IN, ORD_TAKEAWAY } OrderType;

typedef enum {
    ST_CREATED, ST_CONFIRMED, ST_PREPARING, ST_READY,
    ST_SERVED, ST_COMPLETED, ST_CANCELLED, ST_COUNT
} OrderStatus;

typedef enum { TBL_AVAILABLE, TBL_OCCUPIED, TBL_RESERVED } TableStatus;
typedef enum { DISC_NONE, DISC_PERCENT, DISC_FIXED } DiscType;
typedef enum { PAY_CASH, PAY_UPI, PAY_CARD } PayMethod;
typedef enum { PAYST_PAID, PAYST_REFUNDED } PayStatus;

typedef struct {
    int id;
    char username[USER_LEN];
    unsigned long hash;
    Role role;
    int active;
} User;

typedef struct {
    int id;
    char name[NAME_LEN];
    Category category;
    char desc[DESC_LEN];
    Money price;
    int qty;            /* portions currently available */
    int prep_min;       /* preparation time in minutes */
    int available;      /* 1 = can be ordered right now */
    int veg;            /* 1 = vegetarian, 0 = non-vegetarian */
    int active;         /* 0 = deleted (kept for old orders) */
} MenuItem;

typedef struct {
    int id;
    int capacity;
    TableStatus status;
    int order_id;       /* 0 when no order */
    int guests;
    char reserved_for[NAME_LEN];
} Table;

typedef struct {
    int id;
    char name[NAME_LEN];
    char phone[PHONE_LEN];
    int visits;
    Money spent;
    int points;
} Customer;

/* An order owns a singly linked list of OrderItem nodes. */
typedef struct OrderItem {
    int item_id;
    char name[NAME_LEN];    /* snapshot of the name at order time */
    int qty;
    Money unit_price;       /* snapshot of the price at order time */
    struct OrderItem *next;
} OrderItem;

typedef struct {
    int id;
    int customer_id;        /* 0 = walk-in */
    int table_id;           /* 0 = takeaway */
    int guests;
    OrderType type;
    OrderStatus status;
    OrderItem *head;
    time_t created, confirmed_at, updated;
    char coupon[CODE_LEN];  /* empty = none */
    DiscType manual_type;   /* manager/admin discount */
    Money manual_value;     /* percent, or paise for fixed */
    int redeem_points;
    Money subtotal, discount, tax, total;   /* snapshot taken when billed */
    int billed, paid, stock_deducted;
} Order;

/* Payment details differ per method, so a union is a natural fit. */
typedef union {
    struct { Money tendered, change; } cash;
    struct { char upi_id[32]; char txn[20]; } upi;
    struct { char last4[5]; char auth[12]; } card;
} PayDetail;

typedef struct {
    int id;
    int order_id;
    char receipt_id[24];
    PayMethod method;
    Money subtotal, discount, tax, amount;
    time_t time;
    PayStatus status;
    time_t refunded_at;
    char refund_reason[48];
    int points_earned, points_redeemed;
    int gst_bp;             /* GST rate that applied to this sale */
    PayDetail detail;
} Payment;

typedef struct {
    int id;
    char name[NAME_LEN];
    char unit[8];
    long long qty, min_level;
    Money cost;             /* paise per single unit (g, ml or pcs) */
    char supplier[NAME_LEN];
    time_t expiry;          /* 0 = no expiry */
} Ingredient;

typedef struct { int item_id, ing_id; long long qty; } Recipe;

typedef struct {
    int id, ing_id;
    long long delta;        /* negative = consumed */
    int order_id;
    char reason[20];
    time_t time;
} StockMove;

typedef struct {
    char code[CODE_LEN];
    DiscType type;
    long long value;        /* percent, or paise */
    Money min_order, max_discount;
    time_t expiry;
    int limit, used, active;
} Coupon;

typedef struct {
    char restaurant[NAME_LEN];
    int gst_bp;                 /* GST in basis points: 500 = 5.00% */
    Money tier1_min; int tier1_pct;
    Money tier2_min; int tier2_pct;
    int first_order_pct;
    int mgr_max_pct;            /* largest manual % a manager may give */
    Money spend_per_point;      /* paise spent to earn one point */
    Money point_value;          /* paise discount per redeemed point */
} Settings;

#endif
