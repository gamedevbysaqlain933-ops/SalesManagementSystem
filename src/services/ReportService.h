#pragma once

#include "core/Money.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

struct SalesTotals {
    int salesCount = 0;
    Money::Cents grossRevenue = 0;    // sum of line totals before discounts
    Money::Cents discounts = 0;
    Money::Cents netRevenue = 0;      // gross revenue minus discounts (amount billed)
    Money::Cents costOfGoodsSold = 0; // purchase cost of the items sold

    // Gross profit = net revenue - COGS. Net profit is intentionally not computed,
    // because operating expenses are not recorded in this system.
    Money::Cents grossProfit() const { return netRevenue - costOfGoodsSold; }
};

struct ProductSalesRow {
    QString code;
    QString name;
    int quantity = 0;
    Money::Cents revenue = 0;  // before sale-level discounts
    Money::Cents cogs = 0;
    Money::Cents grossProfit() const { return revenue - cogs; }
};

struct CustomerSalesRow {
    QString name;
    int purchases = 0;
    Money::Cents total = 0;
};

struct PeriodPoint {
    QString label;
    Money::Cents amount = 0;
};

namespace ReportService {
QDate earliestDate();
QDate latestDate();

SalesTotals totals(const QDate& from, const QDate& to);
QList<ProductSalesRow> salesByProduct(const QDate& from, const QDate& to, int limit = 0);
QList<CustomerSalesRow> salesByCustomer(const QDate& from, const QDate& to);
QList<PeriodPoint> dailyRevenue(const QDate& from, const QDate& to);  // one point per day, gaps filled
QList<PeriodPoint> monthlyRevenue(int year);                          // Jan..Dec

void writeCsv(const QString& path, const QStringList& header, const QList<QStringList>& rows);
}
