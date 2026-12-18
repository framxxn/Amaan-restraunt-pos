# System Architecture

## Layers
```
main.c ──► dashboard.c (main menu, settings)
              │
   ┌──────────┼───────────────────────────────────────────────┐
   ▼          ▼              ▼            ▼           ▼        ▼
 menu.c   table.c   customer.c  order.c ─► kitchen.c  billing.c ─► discount.c
   │          │          │          │                    │
   └──────────┴──────────┴──► inventory.c ◄──────────────┘
                                   │
 analytics.c  reports.c  search.c  demo.c        (read the records)
                                   │
                        app.c  (global AppData: dynamic arrays)
                                   │
                  storage.c  (files)      utils.c  ui.c  validation.c
```
* **app.h / app.c** – one `AppData app` holds every record in growable arrays (`VEC_PUSH`). Modules never keep pointers across operations that can add records (the arrays may move); they re-find by ID.
* **Logic vs screens** – each module has pure logic functions returning an `Err` code (`order_add_item`, `billing_pay`, …) and `*_ui()` functions that only read input, call the logic and print. Tests and demo scenarios call the logic directly.
* **utils / ui / validation** – money formatting, dates, strings; headings, colours, pagination; safe input (`read_line` strips control characters and `|`, rejects over-long input).

## Module list
| Module | Responsibility |
|---|---|
| auth | users, salted hash, login, permission matrix, user management |
| dashboard | main menu, status line, system settings |
| menu | items, categories, availability, popularity |
| table | 20 default tables, reserve/seat/release, double-booking checks |
| customer | records, loyalty points, history, frequent customers |
| order | order lifecycle, linked-list lines, stock hooks, search/history |
| kitchen | status workflow, filters, timers (timestamps only) |
| billing | bill maths, payments, receipts, refunds |
| discount | auto tiers, first-order, coupons |
| inventory | ingredients, recipes, aggregated stock check, consume/restore, alerts |
| analytics | summary, sales by item/category/hour, charts |
| reports | 10 reports, CSV/TXT |
| search | sorts and searches |
| storage | persistence, recovery |
| demo | demo data, scenarios A–G |

## Order life-cycle
`CREATED → CONFIRMED (stock reserved) → PREPARING → READY → SERVED → COMPLETED (needs payment)`; `CANCELLED` allowed up to PREPARING. Stock is returned only if cancelled before cooking starts. Lines can be changed while CREATED or CONFIRMED (stock is adjusted by the difference).

## Billing order of operations
1. subtotal = Σ qty × unit price (prices are snapshots taken when the item was added)
2. automatic discount = better of spend tier (>₹500 → 10%, >₹1000 → 15%) and first-order offer
3. coupon (validated: active, not expired, usage limit, minimum order, once per customer)
4. manager discount (percent or fixed; cashiers refused; managers capped)
5. loyalty points (1 point = ₹1)
Each step is capped by what is left of the subtotal, so the total can never go below zero. Then `taxable = subtotal − discounts`, `GST = taxable × rate` (basis points, rounded half up), `total = taxable + GST`.

## Persistence design
Text files, one record per line, `|` separated, with header `#RMS|name|1` and footer `#END|count|checksum`. Save = write `x.dat.tmp` → flush/check → rename old file to `x.dat.bak` → rename tmp to `x.dat`. Load = verify header/count/checksum → else use `.bak` → else keep readable records → invalid lines are counted and skipped. No pointers are ever written; order lines go in a separate `order_items.dat`. Receipts are text files in `<data>/receipts/`.
