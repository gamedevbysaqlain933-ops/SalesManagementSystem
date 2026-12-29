#pragma once

#include "services/ReportService.h"

#include <QDate>
#include <QWidget>

class QDateEdit;
class QLabel;
class QTableWidget;

class ReportsPage : public QWidget {
    Q_OBJECT
public:
    explicit ReportsPage(QWidget* parent = nullptr);

public slots:
    void refresh();

private:
    void setPreset(const QDate& from, const QDate& to);
    QString periodText() const;
    void exportPdf();
    void exportBestSellersCsv();
    void exportInventoryCsv();

    QDateEdit* m_from = nullptr;
    QDateEdit* m_to = nullptr;
    QLabel* m_sales = nullptr;
    QLabel* m_gross = nullptr;
    QLabel* m_discounts = nullptr;
    QLabel* m_net = nullptr;
    QLabel* m_cogs = nullptr;
    QLabel* m_profit = nullptr;
    QTableWidget* m_products = nullptr;
    QTableWidget* m_customers = nullptr;

    SalesTotals m_totals;
    QList<ProductSalesRow> m_productRows;
    QList<CustomerSalesRow> m_customerRows;
};
