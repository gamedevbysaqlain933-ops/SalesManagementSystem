#pragma once

#include "core/Money.h"

#include <QList>
#include <QString>

struct Category {
    qint64 id = 0;
    QString name;
};

struct Product {
    qint64 id = 0;
    QString code;
    QString name;
    qint64 categoryId = 0;           // 0 = uncategorized
    QString categoryName;
    Money::Cents purchasePrice = 0;  // cost per unit
    Money::Cents sellingPrice = 0;   // price per unit
    int quantity = 0;                // stock on hand
    int minStock = 0;                // reorder threshold

    bool isLowStock() const { return quantity <= minStock; }
};

namespace ProductService {
QList<Category> categories();
qint64 addCategory(const QString& name);

QList<Product> list(const QString& search = {}, qint64 categoryId = 0, bool lowStockOnly = false);
Product get(qint64 id);

// Creates the product. If openingStock > 0 an "Opening stock" movement is logged.
qint64 create(const Product& product, int openingStock);

// Stock is never changed here; use InventoryService so every change is audited.
void update(const Product& product);

// Blocked when the product has sales history, so past invoices stay accurate.
void remove(qint64 id);

qint64 countProducts();
qint64 countLowStock();
Money::Cents inventoryValueAtCost();
}
