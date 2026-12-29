# Sales Management System

A desktop sales, inventory, customer and reporting application built with **C++17, Qt 6 Widgets, Qt Charts, Qt SQL (SQLite) and CMake**. It runs fully offline from a single local SQLite file.

There is **no login, registration, password, role, or user-account system** anywhere in the application.

---

## Features

| Area | What is included |
|---|---|
| Dashboard | KPI cards (net revenue, gross profit, transactions, products, inventory value at cost, low-stock count), daily sales chart (14 days), monthly revenue chart, best-sellers chart, recent sales, low-stock alerts. All figures come from database queries. |
| Sales | Cart with stock validation, customer selection (walk-in allowed), discounts, atomic checkout, unique invoice numbers, sales history with date and text filters, invoice view, PDF export, printing. |
| Duplicate protection | Every checkout attempt carries a token stored with a UNIQUE constraint. Double-clicking "Complete sale" cannot record a second sale. |
| Products | Add, edit, delete, search, category filter, low-stock filter, product codes (unique, case-insensitive), purchase and selling prices, minimum stock, categories. |
| Inventory | Stock adjustments with reasons and notes, replenishment, negative-stock prevention enforced in SQL, complete movement history, inventory valuation at cost. |
| Customers | Add, edit, delete (blocked when the customer has purchases), search, purchase count, total spent, per-customer purchase history. |
| Reports | Date presets (today, this week, this month, this year) or a custom range. Totals, gross profit, best-selling products, sales by customer. Export to CSV and PDF. |
| Data safety | All money stored as integer cents. Prepared statements throughout. Transactions for every multi-step write. Indexes on dates, foreign keys and product lookups. |
| Backup and restore | Backup to any `.db` file. Restore validates the file, keeps a `.pre-restore` copy of current data, and rolls back if the copy fails. |

### Financial definitions used in reports

- **Gross revenue** = sum of line totals before discounts (selling price x quantity).
- **Net revenue** = gross revenue minus sale-level discounts (the amount actually billed).
- **Cost of goods sold (COGS)** = purchase cost recorded at the time of sale x quantity.
- **Gross profit** = net revenue minus COGS.
- **Net profit is not calculated.** It requires recorded operating expenses, which this system does not track.

---

## Project structure

```
SalesManagementSystem/
├── CMakeLists.txt
├── README.md
└── src/
    ├── main.cpp                   Entry point, data location, optional sample data
    ├── core/
    │   ├── Money.h                Integer-cents money: format, parse, currency symbol
    │   ├── Database.h/.cpp        Connection, schema, DataError, Db helpers, Transaction, backup/restore
    ├── services/                  Business logic and all SQL. No widgets here.
    │   ├── ProductService         Products and categories
    │   ├── CustomerService        Customers
    │   ├── InventoryService       Stock adjustments and audit log
    │   ├── SalesService           Atomic checkout, sales history, invoice details
    │   ├── ReportService          Totals, breakdowns, time series, CSV writer
    │   └── DocumentService        Invoice and report HTML, PDF export, printing
    └── ui/                        Qt widgets. Calls services and shows results.
        ├── Theme.h                Design system (colours, controls) as one stylesheet
        ├── UiUtil.h               Message boxes, table helpers
        ├── MainWindow             Sidebar, top bar, page stack, backup/restore actions
        ├── DashboardPage          KPIs and charts
        ├── SalesPage              Point of sale and history
        ├── ProductsPage           Product list and add/edit dialog
        ├── InventoryPage          Stock levels, adjustments, movement log
        ├── CustomersPage          Customer list, dialog, purchase history
        └── ReportsPage            Date range, summary, breakdowns, exports
```

Layering: `ui` depends on `services`, `services` depend on `core`. The UI never writes SQL.

---

## Requirements

- Windows 10 or 11, 64-bit
- Qt 6.5 or newer, installed with these components:
  - Qt Core, Qt GUI, Qt Widgets
  - **Qt SQL** (includes the SQLite driver)
  - **Qt Charts** (not installed by default; add it in the Qt Maintenance Tool)
  - Qt PrintSupport
- A Qt-supported compiler kit: MSVC 2019 or 2022 (recommended), or MinGW 11+
- CMake 3.19 or newer (Qt Creator bundles one)
- Qt Creator

---

## Build and run in Qt Creator

1. In Qt Creator choose **File > Open File or Project** and select `CMakeLists.txt`.
2. When asked to configure, select a Qt 6 kit that includes **Qt Charts**.
3. Build with **Build > Build Project** (Ctrl+B).
4. Run with **Build > Run** (Ctrl+R).

### First run with demo data

Add `--sample-data` as a command-line argument to load demo products, customers and three sales into an empty database:

- In Qt Creator: **Projects > Run > Command line arguments** and enter `--sample-data`.
- Or from a terminal: `SalesManagementSystem.exe --sample-data`

The demo data is loaded only when the product table is empty.

### Where the data lives

The database file is `sales.db` in the Qt application data folder for this app (typically `%APPDATA%\SalesManagementSystem\`). The status bar at the bottom of the window shows the exact path.

### Packaging for other Windows machines

From a Qt command prompt, after building in Release mode:

```
windeployqt --release --charts --sql path\to\SalesManagementSystem.exe
```

This copies the required Qt DLLs, the Charts module, and the SQL driver next to the executable.

---

## Configuration

- **Currency symbol**: `kCurrency` in `src/core/Money.h` (default `$`).
- **Business name on invoices and reports**: `kBusinessName` in `src/services/DocumentService.h`.
- **Low-stock rule**: a product is low when `quantity <= minimum stock`.

---

## Testing

The checklist below covers every required test case. Run it after building, as described in the status section.

| # | Test | Expected result |
|---|---|---|
| 1 | Add, edit, search and delete a product | Changes appear immediately; duplicate codes are rejected |
| 2 | Add and update a customer | Saved and visible in the list |
| 3 | Record a sale | Invoice number shown; product stock decreases |
| 4 | Stock deduction | Inventory page shows a `Sale` movement with the new balance |
| 5 | Sale exceeding stock | Rejected with the available quantity; nothing saved |
| 6 | Discounts and totals | Total = subtotal - discount; discount above subtotal rejected |
| 7 | Gross profit | Gross profit = net revenue - COGS on the Reports page |
| 8 | Reports | Totals match the sales history for the same date range |
| 9 | Dashboard | KPIs and charts change after a sale or stock change |
| 10 | CSV and PDF export | Files open correctly in Excel and a PDF viewer |
| 11 | Backup and restore | Restored data matches the backup; `.pre-restore` file created |
| 12 | Restart the application | All data still present |
| 13 | Double-click "Complete sale" | Only one sale recorded; second click reports the existing invoice |

---

## Status and limitations

**Build status:** This project was written and statically reviewed (include paths, declarations, raw-string delimiters, signal and slot signatures) in an environment without the Qt SDK or CMake. **It has not yet been compiled or run.** Expect a small number of compiler messages on the first build; they are most likely to be Qt-version-specific API details. Treat the testing table above as the acceptance checklist.

**Known limitations, by design or not yet implemented:**

- Sales cannot be edited or deleted, so the audit trail stays intact. Returns and refunds are not implemented.
- Discounts apply to the whole sale. Per-line discounts are not supported.
- Inventory is valued at the current purchase price. Costing methods such as FIFO or weighted average are not implemented.
- Deleting a product removes its stock-movement history. Products that appear on any invoice cannot be deleted; this is the intended protection.
- Invoices print on A4. Thermal receipt printers are not targeted.
- Reports cover date ranges selected by the user. There are no scheduled or emailed reports.
- Charts are bar charts only.
- Backups are file copies of the database. Take them while no sale is being saved.
- The sales table is keyed by a generated invoice number. Invoice numbers are unique but not sequential.
- No automated unit tests are included; the testing table is manual.

---

## Dependencies

Qt 6 (Core, Gui, Widgets, Sql, Charts, PrintSupport). No other third-party libraries are used.
