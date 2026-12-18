# Algorithms and Complexity

| Algorithm | Where | Time | Space | Used for |
|---|---|---|---|---|
| Bubble sort (early exit) | `bubble_sort` | O(n²), O(n) if sorted | O(1) | menu by price, top-selling chart |
| Insertion sort (stable) | `insertion_sort` | O(n²), O(n) nearly sorted | O(1) | menu A–Z, kitchen queue by time, orders by date, `menu_sort_by_id` after loading |
| Selection sort | `selection_sort` | O(n²), at most n−1 swaps | O(1) | customers by spending/visits, orders by value |
| Linear search | `linear_search_menu_id/_text/_category` | O(n) | O(1) | text and category search (data unsorted) |
| Binary search (recursive) | `binary_search_menu_id`, `binary_search_menu_name` | O(log n) | O(log n) stack | `menu_find` (array kept sorted by ID), A–Z name lookup |
| Aggregated stock check | `inventory_check` | O(L·R + I) | O(I) | sums ingredient needs of all lines first, so shared ingredients cannot be over-committed (L lines, R recipe rows, I ingredients) |
| Sales aggregation | `analytics_item_sales` | O(M + L·M) | O(M) | item/category totals |
| Money rounding | `pct_of`, `bp_of` | O(1) | O(1) | `(amount × rate + half) / base`, i.e. round half up in integers |

Binary search is used **only** on data that is sorted: the menu array is sorted by ID (ID's are issued in increasing order and re-sorted after loading), and name search first sorts a pointer list A–Z.

For the small data sizes of a single restaurant the quadratic sorts are fast enough; they were chosen because the syllabus asks for them and they are easy to explain.
