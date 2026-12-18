# RestaurantOS web release

This deployment adds a responsive browser POS backed by SQLite and the original C source tree remains intact.

## Deploy
Render Blueprint reads this repository's `render.yaml`. The web service uses Python's standard library and a persistent disk mounted at `/var/data`.

Set a unique administrator password (16+ characters) for `RMS_ADMIN_PASSWORD` during the first Blueprint sync. Login username is `admin`.

## Scope of this web release
The browser release currently supports administrator login, persistent menu catalogue, order creation, order status updates, and basic operational totals. Amounts are stored as integer paise. It does not yet expose all C terminal modules in the browser: recipe-driven inventory, full GST/discount/coupon calculations, receipt printing, refunds, customer loyalty, kitchen station views, and full reports remain in the original C application and require a verified API integration before being advertised as web features. Payment status in this version is an internal record only; no UPI/card gateway is connected.

Do not use this release for live payment settlement or tax-compliant invoicing until those modules are integrated and independently tested.
