# Testing

Run `make test` (compiles with `-std=c17 -Wall -Wextra -Wpedantic -fsanitize=address,undefined` and runs `tests/test_main.c`).

**Result on Ubuntu / GCC 13.3: 21 tests, 436 checks, 0 failed; no sanitizer or leak reports.**

| Test | What is verified |
|---|---|
| authentication | correct/incorrect login, disabled user, duplicate/short names, permission matrix, last admin protected |
| menu_creation | add, duplicate names (case-insensitive), invalid price/name, update, deactivate and reuse of name |
| table_assignment | reserve, double-booking refused, capacity limit, release refused while order active |
| order_creation | IDs from 1001, takeaway vs dine-in, unknown customer/table, line merging, subtotal |
| quantity_modification | change/remove lines, 99 limit, stock adjusts on confirmed orders, no change after cooking starts |
| invalid_orders | qty 0/negative/100, unknown item, unavailable item, sold-out, empty order, closed order |
| billing_calculations | the specification's example: ₹780 − ₹50 → ₹730 + ₹36.50 GST = **₹766.50**; money formatting and parsing |
| gst_calculations | half-up rounding at 0.5 paise, configurable rate (18%, 0%) |
| discount_calculations | tier boundaries (exactly ₹500/₹1000 get no/lower tier), first-order offer, manager/cashier authority, total never below zero |
| coupon_validation | expired, inactive, limit reached, minimum order, max cap, once per customer, unknown, bad code |
| inventory_deduction | recipe deduction, no double deduction, shortage refused with reason, shared-ingredient shortage caught at confirm, restock |
| inventory_restoration | restore on cancel, movement log, no restore after cooking starts, READY food not cancellable |
| payment_processing | not-confirmed, short cash, change, duplicate payment, UPI/card validation, loyalty earn/redeem, refund keeps record and reverses points |
| receipt_generation | unique receipt IDs, receipt text contents, receipt file saved |
| file_persistence | save → reload gives identical counts, totals, stock, settings, paid flags, payment details; `.bak` created |
| data_corruption | flipped byte → restored from backup; truncated file → backup; file and backup both damaged → no crash; missing file → defaults; bad record skipped; unwritable folder reported |
| search_and_sort | three sorts agree, binary vs linear search agree, not-found, empty input |
| kitchen_workflow | full status chain, unpaid order cannot complete, filters, oldest first |
| analytics_uses_real_data | totals/method splits/tax/net from real payments, refunds and cancellations excluded |
| reports | all 10 reports in CSV and TXT are created and non-empty; unknown customer rejected; low-stock content |
| demo_mode_safety | demo reset refused in the live folder; demo data counts; reset is repeatable and identical |

**Additional manual-style checks (scripted terminal sessions run under ASan/UBSan/LeakSanitizer):** login failure, role restrictions, invalid menu input, order creation → confirm → payment → receipt, restart and persistence, EOF on stdin (data saved, clean exit), and all demo scenarios A–G.

**Not covered:** Windows/macOS builds, very large data sets, simultaneous use by several terminals, long free-form interactive sessions beyond the scripted ones.
