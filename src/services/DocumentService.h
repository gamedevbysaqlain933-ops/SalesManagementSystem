#pragma once

#include "services/ReportService.h"
#include "services/SalesService.h"

#include <QString>

class QWidget;

namespace DocumentService {
inline const QString kBusinessName = QStringLiteral("Your Business Name");

QString invoiceHtml(const SaleDetail& sale);
QString reportHtml(const QString& title, const QString& period, const SalesTotals& totals,
                   const QList<ProductSalesRow>& products, const QList<CustomerSalesRow>& customers);

void savePdf(const QString& html, const QString& path);  // throws DataError
void printHtml(const QString& html, QWidget* parent);
}
