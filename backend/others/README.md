# GarmentsOMS back end (C++17 + MySQL)

## Folder layout

```
backend/
├── main.cpp              starts the web server
├── others/
│   ├── CMakeLists.txt    build settings
│   ├── config.json       your local settings (git-ignored; copy config.example.json)
│   └── README.md
├── core/                 shared code: Config, Database, Security (passwords, session tokens)
├── auth/                 register, login, email code, forgot password
├── orders/               shared order code: pricing, inquiries, quotations, orders, samples
├── buyer/                buyer portal API
├── merchandiser/         merchandiser API (inquiries, orders, samples, buyers)
├── grading/              QC inspector API: inspections and grades
├── adapter/              DESIGN PATTERN: Adapter (taka price -> dollar price for buyers)
├── decorator/            DESIGN PATTERN: Decorator (garment price + one wrapper per extra)
├── facade/               DESIGN PATTERN: Facade (one call pays a shop order)
├── factory_singleton/    DESIGN PATTERN: Factory + Singleton (one dashboard factory per staff role, thread-safe registry)
├── observer/             DESIGN PATTERN: Observer (email users about new surplus products)
├── proxy/                DESIGN PATTERN: Proxy (load a buyer's design file only when it is opened)
└── strategy/             DESIGN PATTERN: Strategy (grade A1 -> export, A2/B/C -> surplus shop)

The full database, all tables plus the project's data, is `../garmentoms_bd.sql` (in the project folder, next to backend/).
Every account's password in it is `garments123`. Importing it replaces the tables of an existing garmentoms_bd database.
```

## One-time setup

1. MySQL runs on the normal **port 3306**. Keep XAMPP's MariaDB stopped (it wants the same port).
   The port is set in `/opt/homebrew/etc/my.cnf`. Start it with `brew services start mysql`.
2. Create the database:
   ```
   mysql -uroot < ../garmentoms_bd.sql
   ```
3. Create the app's own MySQL user (it can only use garmentoms_bd):
   ```sql
   CREATE USER 'garmentoms_app'@'localhost' IDENTIFIED BY 'choose-a-password';
   CREATE USER 'garmentoms_app'@'127.0.0.1' IDENTIFIED BY 'choose-a-password';
   GRANT SELECT, INSERT, UPDATE, DELETE ON garmentoms_bd.* TO 'garmentoms_app'@'localhost', 'garmentoms_app'@'127.0.0.1';
   ```
4. Copy `others/config.example.json` to `others/config.json` and put that password in it.

## Build and run

```
cd backend
cmake -S others -B build     # first time only
cmake --build build
./build/garmentoms
```

Open http://localhost:8080 (landing page) or http://localhost:8080/auth/register.html

**Nicer address (http://garmentsoms:8080):** add one line to your computer's hosts file, once:

- macOS / Linux: `sudo sh -c 'echo "127.0.0.1 garmentsoms" >> /etc/hosts'`

`server.siteUrl` in `config.json` is the address used in email links. Without the hosts line,
http://localhost:8080 still works.

## API

| Method | Path                 | Body (JSON)                                                                 |
| ------ | -------------------- | --------------------------------------------------------------------------- |
| POST   | `/api/auth/register` | firstName, lastName, username, email, phone, address, password, role        |
| POST   | `/api/auth/login`    | usernameOrEmail, password                                                   |
| POST   | `/api/auth/verify-email` | email, code (the 6-digit code from the email)                           |
| POST   | `/api/auth/resend-code`  | email (allowed once every 60 seconds)                                   |
| POST   | `/api/auth/forgot-password` | email (emails a 6-digit code; same answer if the email has no account) |
| POST   | `/api/auth/reset-password`  | email, code, password (new password; logs the account out everywhere) |
| GET    | `/api/auth/me`              | (session cookie) who is logged in: username, fullName, role, photo     |
| POST   | `/api/auth/photo`           | (session cookie) photo: JPEG/PNG data URL, or "" to remove it          |
| POST   | `/api/auth/logout`          | (session cookie) ends this login and clears the cookie                 |
| GET    | `/api/buyer/profile`        | (Buyer only) the company details from the buyers table                 |
| PUT    | `/api/buyer/profile`        | (Buyer only) companyName, country, email, phone, address |
| POST   | `/api/buyer/price-estimate` | (Buyer only) live price in taka: design{garment, fabric, colorName, colorHex, printMethod, prints[{position, kind}], sizes{M: 100, ...}, wantedDelivery} |
| GET    | `/api/buyer/inquiries`      | (Buyer only) "My Inquiries": the buyer's own inquiries, newest first |
| GET    | `/api/buyer/quotations`     | (Buyer only) prices sent by the factory; a Sent quote past its date shows as Expired |
| POST   | `/api/buyer/quotations/{id}/accept` | (Buyer only) places the order: purchase_orders + po_styles + po_items + order_status_history; quote Accepted, inquiry Converted |
| POST   | `/api/buyer/quotations/{id}/reject` | (Buyer only) quote Rejected (or Expired), inquiry back to Open for a new quote |
| GET    | `/api/buyer/orders`         | (Buyer only) the buyer's purchase orders, newest first |
| GET    | `/api/buyer/orders/{id}`    | (Buyer only) one order + sizes + status history + samples (404 if it is not theirs) |
| POST   | `/api/buyer/samples/{id}/approve` | (Buyer only) `{ remarks }` optional: approve a sample of their own order that was sent to them |
| POST   | `/api/buyer/samples/{id}/reject` | (Buyer only) `{ remarks }` required: ask for changes (the factory makes a new sample) |
| GET    | `/api/buyer/inquiries/{id}` | (Buyer only) one inquiry with its prints (incl. logos) and sizes; 404 if it is someone else's |
| POST   | `/api/buyer/inquiries`      | (Buyer only) "Request Quote": styleName, targetPrice (taka), design{... prints[{position, kind, text or logo}], sizes, wantedDelivery} |

## Email verification

After sign-up the form is kept in `pending_registrations` and a 6-digit code is emailed.
The account (users row) is created only when the right code is typed on `auth/verify.html`.
The code works for 15 minutes and allows 5 wrong tries.

- **No email account set up** (`email.user` empty in config.json): the email is printed in
  the server terminal instead, so you can copy the code from there.
- **Send real emails with Gmail:** turn on 2-Step Verification, create an App Password at
  https://myaccount.google.com/apppasswords, then fill in config.json:
  `"email": { "smtpUrl": "smtps://smtp.gmail.com:465", "user": "you@gmail.com", "password": "the 16-letter app password", "from": "you@gmail.com" }`
  and restart the server.

`role` is one of: customer, buyer, merchandiser, store_officer, qc_inspector, production_manager.
Every new account is active at once (no admin approval).

A successful login sets an HttpOnly `session` cookie (7 days). The `sessions` table stores only the
SHA-256 of that token.

Default admin: username `admin`, password `Admin@123` (change it).

## Design Studio prices

Garments: T-shirt, polo, shirt, hoodie, sweatshirt, jacket, pant and shorts (pant and shorts use waist sizes
and leg print positions). Prices are in taka (৳). The price rules live in one file, `orders/Pricing.cpp` (all numbers are at the top):
garment base x fabric, dyeing, each print, bigger sizes, bulk discount, rush delivery (under 30 days), setup,
and a 15% factory margin. The merchandiser's cost sheet starts from the same numbers (margin 15%), so a quotation
sent unchanged equals the estimate the buyer saw.
The studio asks the server for the price on every change, and "Request Quote" works it out
again on the server, so the browser can never set its own price.

## Merchandiser API (Merchandiser or Admin only)

| Method | Path | Body / notes |
| ------ | ---- | ------------ |
| GET    | `/api/merch/inquiries?status=Open` | every buyer's inquiries (status left out = all) |
| GET    | `/api/merch/inquiries/{id}` | inquiry + buyer contact + estimate + cost sheet suggestion + quotation |
| POST   | `/api/merch/inquiries/{id}/quotation` | fabricCost, trimsCost, cmCost, overhead, marginPct (৳/pc), validUntil -> saves cost_sheets + quotations, inquiry becomes Quoted |
| POST   | `/api/merch/inquiries/{id}/close` | declines an Open inquiry |
| GET    | `/api/merch/orders?status=Sampling` | every buyer's purchase orders (status left out = all) |
| GET    | `/api/merch/orders/{id}` | order + buyer + sizes + status history (who and when) + nextStatus |
| POST   | `/api/merch/orders/{id}/advance` | `{ currentStatus }`: one step on, Confirmed → Sampling → In Production → Inspected → Shipped → Closed (shown as Delivered); refused if the order is no longer at currentStatus |
| PUT    | `/api/merch/orders/{id}/delivery-date` | `{ deliveryDate }`: today up to 2 years ahead; not after shipping |
| GET    | `/api/merch/buyers` | every buyer company + numbers: inquiries, openInquiries, orders, activeOrders, orderValue, samplesToReview, joinedOn, lastActivity |
| GET    | `/api/merch/buyers/{id}` | one buyer + inquiryList + orderList (read only: buyers edit their own details under My Company) |
| GET    | `/api/merch/samples` | every sample (with its order, design and buyer) |
| GET    | `/api/merch/samples/{id}` | sample + all samples of the same order + buyer contact |
| POST   | `/api/merch/samples` | `{ poId, type, note }`: type = Fit sample, Size set, Pre-production sample or Shipment sample; the order must be in Sampling, In Production or Inspected |
| POST   | `/api/merch/samples/{id}/submit` | `{ trackingNo }` (optional): Pending → Submitted (sent to the buyer, dated today) |
| POST   | `/api/merch/samples/{id}/approve` | `{ remarks }` (optional): record the buyer's email reply, Submitted → Approved |
| POST   | `/api/merch/samples/{id}/reject` | `{ remarks }` (required: what to change): record the buyer's email reply, Submitted → Rejected |

Normally the BUYER approves or rejects a sample in their portal (`/api/buyer/samples/...` below); the merchandiser routes are the backup for email replies. `samples.decided_by` records who decided, and both pages show it.
The rules for both live in one place: `orders/SampleService`.
An order can move from Sampling to In Production only after one of its samples is approved.

Note: quotations, cost_sheets, purchase_orders and order_status_history do not cascade on delete;
remove them (history and orders first) before deleting an inquiry. Graded pieces must go before
their order: graded_items (item_defects cascade), then inspections, then batches, then the order.

Shared order code lives in `orders/`: Design.h, Pricing, InquiryRepository, QuotationRepository,
PurchaseOrderRepository (used by both the buyer and merchandiser modules).

## QC Inspector API (QC Inspector or Admin only)

| Method | Path | Body / notes |
| ------ | ---- | ------------ |
| GET    | `/api/qc/orders` | orders in production and those already through inspection, each with `graded` pieces |
| GET    | `/api/qc/orders/{id}` | sizes (ordered / graded), gradeTotals, past batches with grades and defects, the grades (destination, price %) and defect types |
| POST   | `/api/qc/orders/{id}/inspections` | `{ sizes: [ { poItemId, quantity } ], defects: [ { defectTypeId, poItemId, pieces, grade, remarks } ] }` grades one batch |

How grading works: the inspector enters the pieces per size in a batch and only the defects found.
Pieces with a defect get the grade chosen for that line (A2, B or C, suggested by the defect type);
every other piece is A1. One `graded_items` row is saved per piece, with destination (A1 = EXPORT,
the rest = SURPLUS) and final_price = order price x `pricing_rules.price_percent`.
Only orders In Production can be inspected, never more pieces than are left per size, and the
merchandiser can mark an order Inspected only when every piece is graded.

