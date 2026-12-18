# User Manual

## Starting
`./restaurant` (add `--demo` for fictional data, `--plain` for plain text). Log in (3 attempts). Enter the number of a menu and press Enter; `0` goes back. Lists with more than 10 rows are paged (`n` next, `p` previous, `q` quit). Invalid input is rejected with a message and asked again.

## Main dashboard
1 Menu · 2 Tables · 3 Customers · 4 Orders · 5 Kitchen · 6 Billing · 7 Inventory · 8 Discounts · 9 Analytics · 10 Reports · 11 Settings · 0 Logout. Modules your role may not use are marked `[restricted]`. Data is saved after every module and at logout; payments and refunds are saved immediately.

## Typical workflows
**Dine-in:** Orders → 1 → type 1 → customer phone (Enter = walk-in) → table and guests → add items (`m` shows the menu) → confirm. Kitchen → 6 → advance the order. Billing → 5 → pick order → method → pay. The receipt is shown and saved in `data/receipts/`.
**Takeaway:** same, choose type 2; no table needed.
**Change an order:** Orders → 2 (add) or 3 (change quantity, 0 removes). Allowed until cooking starts.
**Cancel:** Orders → 5 (manager/admin). Stock returns only if cooking had not started. The order stays in history.
**Discounts:** Billing → 2 coupon, 3 manager discount (managers up to 20% by default), 4 loyalty points. Automatic tiers apply by themselves.
**Refund:** Billing → 7 (manager/admin). The payment is marked REFUNDED; nothing is deleted.
**Inventory:** Inventory → restock, edit recipes, view low-stock alerts and movement history.
**Reports:** Reports → choose report → CSV or TXT. Files go to `reports/`.
**Settings (admin):** restaurant name, GST rate, users, colours, demo mode, starter data.

## Demo mode
Start with `--demo`, or Settings → 5. Demo data lives in `data_demo/`; **live data in `data/` is never read or written while in demo mode**, and *reset* only works inside the demo folder. Demo menu: reset, scenarios A–G, run all, return to live data. Also `./restaurant --run-scenarios` prints all scenarios without interaction.

## Step-by-step college presentation (about 10 minutes)
1. `gcc -std=c17 -Wall -Wextra -Wpedantic src/*.c -Iinclude -o restaurant` – show **no warnings**; show `ls src include`.
2. `make test` – show 21 tests / 436 checks passing with sanitizers.
3. `./restaurant --demo` → login `admin / admin123` → point out the dashboard status line.
4. Settings → 5 → **A** (dine-in): order, stock deduction, kitchen steps, bill, cash payment, receipt, table freed.
5. **C** (coupon): first-order offer + WELCOME10, expired coupon rejected; mention integer paise.
6. **D** (shortage): "Not enough Paneer…" message, unavailable item, invalid quantity, low-stock alert.
7. **F** (cancellation): stock restored, order kept in history.
8. Dashboard → 9 Analytics → full dashboard (bar charts from real records) → 10 Reports → export daily sales TXT and show it.
9. Logout, restart `./restaurant --demo`, show an earlier order is still there (persistence). Optional: damage `data_demo/menu.dat` with an editor and restart – the program restores from `menu.dat.bak`.
10. Viva talking points: struct/union/linked list in `types.h` + `order.c`; recursion in `search.c`; why paise instead of floats; `VEC_PUSH` growth; safe-save with `.tmp` + `.bak`.
