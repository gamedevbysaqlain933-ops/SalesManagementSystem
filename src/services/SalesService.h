#pragma once

#include "core/Money.h"

#include <QDate>
#include <QList>
#include <QString>

struct CartLine {
    qint64 productId = 0;
    int quantity = 0;
};

struct SaleSummaryRow {
    qint64 id = 0;
    QString invoiceNo;
    QString saleDate;  // ISO yyyy-MM-dd
    QString customerName;
    int itemCount = 0;
    Money::Cents subtotal = 0;
    Money::Cents discount = 0;
    Money::Cents total = 0;
    QString createdAt;
};

struct SaleItem {
    QString productName;
    int quantity = 0;
    Money::Cents unitPrice = 0;
    Money::Cents lineTotal = 0;
};

struct SaleDetail {
    SaleSummaryRow header;
    QString customerPhone;
    QString customerAddress;
    QList<SaleItem> items;
};

struct SaleResult {
    qint64 saleId = 0;
    QString invoiceNo;
    Money::Cents total = 0;
    bool duplicate = false;  // true when this token had already been saved
};

namespace SalesService {
// Records a sale atomically: validates stock, writes the sale and its items,
// deducts inventory, and logs audit rows. Repeating a token returns the original sale.
SaleResult checkout(const QString& clientToken, qint64 customerId, Money::Cents discount,
                    const QList<CartLine>& lines);

QList<SaleSummaryRow> history(const QDate& from, const QDate& to, const QString& search = {},
                              qint64 customerId = 0, int limit = 0);
SaleDetail detail(qint64 saleId);
}
