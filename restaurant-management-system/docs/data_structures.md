# Data Structures

| Structure | File | Notes |
|---|---|---|
| `Money` (`long long`) | types.h | whole paise; never floating point |
| `User, MenuItem, Table, Customer, Ingredient, Coupon, Settings` | types.h | plain records with fixed-size char arrays |
| `Order` + `OrderItem` | types.h, order.c | **singly linked list** of lines per order; names/prices are snapshots so old orders stay correct after menu edits |
| `PayDetail` | types.h | **union** of cash / UPI / card details; `Payment.method` says which member is valid |
| `Recipe`, `StockMove` | types.h | recipe line = (dish, ingredient, qty per portion); movement log = signed deltas with reason ORDER / RESTORE / PURCHASE |
| `AppData` | app.h | one growable array per record type: `struct { T *v; size_t n, cap; }` managed by `VEC_PUSH` (capacity doubles → amortised O(1) append) |
| `Bill` | billing.h | result of `billing_compute`: every discount component, taxable, tax, total |
| `SalesRow` | analytics.h | aggregate (item, qty, revenue) built on demand |
| Permission matrix | auth.c | 2-D array `[permission][role]` of 0/1 |
| `Err`, status enums | types.h | readable codes instead of magic numbers |

**Sorting uses arrays of pointers** (`void **`). Sorting never copies records, and one sort routine works for menu items, orders, customers and sales rows through a comparator function pointer.

**Ownership rule:** the arrays own the records; each `Order` owns its `OrderItem` nodes (freed by `order_free_items`, called from `app_free`).
