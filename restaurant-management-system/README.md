# Restaurant Order and Billing Management System
**BEIT26105 – Programming in C | Mini Project** — a terminal POS written entirely in C17 (standard library only, works offline).

## Build and run
```bash
gcc -std=c17 -Wall -Wextra -Wpedantic src/*.c -Iinclude -o restaurant   # compiles with 0 warnings
./restaurant                  # live data in data/
./restaurant --demo           # fictional demo data in data_demo/ (never touches data/)
./restaurant --run-scenarios  # runs demo scenarios A-G and exits (good for a quick check)
./restaurant --plain          # no colours, ASCII only ("Rs." instead of the rupee sign)
make test                     # automated tests with AddressSanitizer + UBSan
make asan                     # sanitizer build of the program itself
```
Other options: `--color`, `--data DIR`, `--help`. Colours switch off automatically when output is not a terminal, when `NO_COLOR` is set, or on Windows (use `--color` to force them).

## Demo logins (educational only – passwords are hashed with a salted djb2, not production-grade)
| Role | Username | Password | Can do |
|---|---|---|---|
| Admin | `admin` | `admin123` | everything, users, settings, price/menu edits, discount rules |
| Manager | `manager` | `manager123` | orders, tables, kitchen, availability, inventory, reports, analytics, manual discounts up to 20% |
| Cashier | `cashier` | `cashier123` | create orders, bills, payments, receipts, transaction history |

First run of the live system has an empty menu: log in as admin → **System Settings → 6** loads a starter menu, recipes, inventory and coupons. Or just use `--demo`.

## Folder layout
```
src/ include/   16 modules (+ dashboard, demo, app) – each .c has its own .h
data/           live data files (*.dat, *.dat.bak, receipts/)     data_demo/  demo data
reports/        exported CSV/TXT reports      tests/  test_main.c      docs/  documentation
Makefile  README.md  .gitignore
```

## Implemented features
Authentication with 3 roles and a permission matrix · menu management (add/edit/deactivate/search/sort/availability/popularity) · 20+ configurable tables, reservation, double-booking prevention, takeaway · customers with loyalty points · order engine (multi-item, modify, cancel, search, history) · kitchen workflow with timestamps · billing in **integer paise**, configurable GST (default 5% is a *demonstration setting*), percentage/fixed/coupon/tier/first-order/loyalty discounts · simulated Cash/UPI/Card, unique receipt IDs, duplicate-payment prevention, refunds that keep the original record · recipe-based inventory with all-or-nothing checks, restoration on cancel, movement history, low-stock/expiry alerts · ASCII analytics dashboard · 10 reports as CSV/TXT · crash-safe persistence with backups and corruption recovery · demo mode with scenarios A–G.

## Where each C concept lives
| Concept | Where |
|---|---|
| Structures | `include/types.h` (User, MenuItem, Order, Payment, …) |
| Unions | `PayDetail` in `types.h`; used in `billing.c` (`billing_pay_at`) and `storage.c` |
| Pointers | `void **` record lists sorted without copying – `search.c`; `Order *`, `OrderItem *` everywhere |
| Arrays | permission matrix `auth.c`; seed tables `demo.c`; fixed char buffers in structs |
| Linked lists | `OrderItem` list inside each `Order` – `order.c` (`adjust_line`, `unlink_line`), loaded in `storage.c` |
| Functions / modular programming | one module per area, header per module, `main.c` only parses options and runs the login loop |
| Recursion | `bs_id`, `bs_name` (binary search) – `search.c` |
| Dynamic memory | `VEC_PUSH` growable arrays (`app.h`), `calloc/malloc/free` in `order.c`, `analytics.c`, `kitchen.c`; `app_free()` releases all |
| File handling | `storage.c` (`fopen/fgets/fprintf/fread-style parsing`, temp file + rename, backups), receipts in `billing.c`, reports in `reports.c` |
| String manipulation | `utils.c` (trim, case-insensitive compare/search, money formatting), `validation.c` |
| Header files | `include/*.h` with include guards |
| Enumerations | `Err`, `Role`, `Category`, `OrderStatus`, `PayMethod`, … in `types.h` |
| Sorting | bubble / insertion / selection sort – `search.c` |
| Searching | linear + recursive binary search – `search.c` |
| Preprocessor | `#define` constants, `VEC_PUSH`/`NUM`/`STR` macros, `#ifdef _WIN32`, include guards |

## Known limitations
See `docs/project_report.md` §16. The program was built and tested on Ubuntu with GCC 13; Windows/macOS were not tested.
