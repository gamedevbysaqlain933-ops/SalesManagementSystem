#include "ui/ReportsPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/DocumentService.h"
#include "services/ProductService.h"
#include "services/ReportService.h"
#include "ui/UiUtil.h"

#include <QDateEdit>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

QLabel* addSummary(QGridLayout* grid, int row, int col, const QString& title) {
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    auto* caption = new QLabel(title);
    caption->setObjectName(QStringLiteral("kpiTitle"));
    auto* value = new QLabel(QStringLiteral("-"));
    value->setObjectName(QStringLiteral("kpiValue"));
    layout->addWidget(caption);
    layout->addWidget(value);
    grid->addWidget(card, row, col);
    return value;
}

}  // namespace

ReportsPage::ReportsPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(14);

    // Row 1: date range and presets
    auto* range = new QHBoxLayout;
    range->setSpacing(8);
    m_from = new QDateEdit(QDate::currentDate().addDays(1 - QDate::currentDate().day()));
    m_to = new QDateEdit(QDate::currentDate());
    for (QDateEdit* d : {m_from, m_to}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat(QStringLiteral("dd MMM yyyy"));
        d->setMinimumWidth(120);
    }
    range->addWidget(new QLabel(QStringLiteral("From")));
    range->addWidget(m_from);
    range->addWidget(new QLabel(QStringLiteral("To")));
    range->addWidget(m_to);
    range->addSpacing(12);

    auto* todayBtn = new QPushButton(QStringLiteral("Today"));
    auto* weekBtn = new QPushButton(QStringLiteral("This week"));
    auto* monthBtn = new QPushButton(QStringLiteral("This month"));
    auto* yearBtn = new QPushButton(QStringLiteral("This year"));
    for (QPushButton* b : {todayBtn, weekBtn, monthBtn, yearBtn}) b->setObjectName(QStringLiteral("secondary"));
    range->addWidget(todayBtn);
    range->addWidget(weekBtn);
    range->addWidget(monthBtn);
    range->addWidget(yearBtn);
    range->addStretch();
    root->addLayout(range);

    // Row 2: exports
    auto* exports = new QHBoxLayout;
    exports->setSpacing(8);
    exports->addStretch();
    auto* csvBtn = new QPushButton(QStringLiteral("Export sales CSV"));
    csvBtn->setObjectName(QStringLiteral("secondary"));
    auto* invBtn = new QPushButton(QStringLiteral("Export inventory CSV"));
    invBtn->setObjectName(QStringLiteral("secondary"));
    auto* pdfBtn = new QPushButton(QStringLiteral("Export PDF report"));
    exports->addWidget(csvBtn);
    exports->addWidget(invBtn);
    exports->addWidget(pdfBtn);
    root->addLayout(exports);

    // Summary cards, three per row so they fit narrow windows
    auto* grid = new QGridLayout;
    grid->setSpacing(14);
    m_sales = addSummary(grid, 0, 0, QStringLiteral("Sales transactions"));
    m_gross = addSummary(grid, 0, 1, QStringLiteral("Gross revenue"));
    m_discounts = addSummary(grid, 0, 2, QStringLiteral("Discounts"));
    m_net = addSummary(grid, 1, 0, QStringLiteral("Net revenue"));
    m_cogs = addSummary(grid, 1, 1, QStringLiteral("Cost of goods sold"));
    m_profit = addSummary(grid, 1, 2, QStringLiteral("Gross profit"));
    root->addLayout(grid);

    auto* note = new QLabel(QStringLiteral(
        "Gross profit = net revenue minus cost of goods sold. Net profit is not calculated because "
        "operating expenses (rent, salaries, utilities) are not recorded in this system."));
    note->setObjectName(QStringLiteral("hint"));
    note->setWordWrap(true);
    root->addWidget(note);

    // Breakdown tables
    auto* tables = new QHBoxLayout;
    tables->setSpacing(16);

    auto* productCard = new QFrame;
    productCard->setObjectName(QStringLiteral("card"));
    auto* pl = new QVBoxLayout(productCard);
    pl->setContentsMargins(16, 16, 16, 16);
    auto* pTitle = new QLabel(QStringLiteral("Best-selling products"));
    pTitle->setObjectName(QStringLiteral("sectionTitle"));
    pl->addWidget(pTitle);
    m_products = new QTableWidget;
    UiUtil::setupTable(m_products, {"Code", "Product", "Qty", "Revenue", "COGS", "Gross profit"});
    pl->addWidget(m_products);
    tables->addWidget(productCard, 3);

    auto* customerCard = new QFrame;
    customerCard->setObjectName(QStringLiteral("card"));
    auto* cl = new QVBoxLayout(customerCard);
    cl->setContentsMargins(16, 16, 16, 16);
    auto* cTitle = new QLabel(QStringLiteral("Sales by customer"));
    cTitle->setObjectName(QStringLiteral("sectionTitle"));
    cl->addWidget(cTitle);
    m_customers = new QTableWidget;
    UiUtil::setupTable(m_customers, {"Customer", "Purchases", "Total"});
    cl->addWidget(m_customers);
    tables->addWidget(customerCard, 2);

    root->addLayout(tables, 1);

    connect(m_from, &QDateEdit::dateChanged, this, &ReportsPage::refresh);
    connect(m_to, &QDateEdit::dateChanged, this, &ReportsPage::refresh);
    connect(todayBtn, &QPushButton::clicked, this, [this] {
        setPreset(QDate::currentDate(), QDate::currentDate());
    });
    connect(weekBtn, &QPushButton::clicked, this, [this] {
        const QDate today = QDate::currentDate();
        setPreset(today.addDays(1 - today.dayOfWeek()), today);  // weeks start on Monday
    });
    connect(monthBtn, &QPushButton::clicked, this, [this] {
        const QDate today = QDate::currentDate();
        setPreset(today.addDays(1 - today.day()), today);
    });
    connect(yearBtn, &QPushButton::clicked, this, [this] {
        const QDate today = QDate::currentDate();
        setPreset(QDate(today.year(), 1, 1), today);
    });
    connect(pdfBtn, &QPushButton::clicked, this, &ReportsPage::exportPdf);
    connect(csvBtn, &QPushButton::clicked, this, &ReportsPage::exportBestSellersCsv);
    connect(invBtn, &QPushButton::clicked, this, &ReportsPage::exportInventoryCsv);

    refresh();
}

void ReportsPage::setPreset(const QDate& from, const QDate& to) {
    // Set both dates before refreshing so a half-applied range is never shown.
    m_from->blockSignals(true);
    m_from->setDate(from);
    m_from->blockSignals(false);
    m_to->setDate(to);  // emits dateChanged, which refreshes once
}

QString ReportsPage::periodText() const {
    return QStringLiteral("Period: %1 to %2")
        .arg(m_from->date().toString(QStringLiteral("dd MMM yyyy")))
        .arg(m_to->date().toString(QStringLiteral("dd MMM yyyy")));
}

void ReportsPage::refresh() {
    try {
        const QDate from = m_from->date();
        const QDate to = m_to->date();
        if (from > to) {
            UiUtil::showError(this, QStringLiteral("The start date must be on or before the end date."));
            return;
        }

        m_totals = ReportService::totals(from, to);
        m_productRows = ReportService::salesByProduct(from, to);
        m_customerRows = ReportService::salesByCustomer(from, to);

        m_sales->setText(QString::number(m_totals.salesCount));
        m_gross->setText(Money::withCurrency(m_totals.grossRevenue));
        m_discounts->setText(Money::withCurrency(m_totals.discounts));
        m_net->setText(Money::withCurrency(m_totals.netRevenue));
        m_cogs->setText(Money::withCurrency(m_totals.costOfGoodsSold));
        m_profit->setText(Money::withCurrency(m_totals.grossProfit()));

        m_products->setRowCount(m_productRows.size());
        for (int r = 0; r < m_productRows.size(); ++r) {
            const ProductSalesRow& p = m_productRows[r];
            m_products->setItem(r, 0, UiUtil::cell(p.code));
            m_products->setItem(r, 1, UiUtil::cell(p.name));
            m_products->setItem(r, 2, UiUtil::cell(QString::number(p.quantity), true));
            m_products->setItem(r, 3, UiUtil::cell(Money::withCurrency(p.revenue), true));
            m_products->setItem(r, 4, UiUtil::cell(Money::withCurrency(p.cogs), true));
            m_products->setItem(r, 5, UiUtil::cell(Money::withCurrency(p.grossProfit()), true));
        }

        m_customers->setRowCount(m_customerRows.size());
        for (int r = 0; r < m_customerRows.size(); ++r) {
            const CustomerSalesRow& c = m_customerRows[r];
            m_customers->setItem(r, 0, UiUtil::cell(c.name));
            m_customers->setItem(r, 1, UiUtil::cell(QString::number(c.purchases), true));
            m_customers->setItem(r, 2, UiUtil::cell(Money::withCurrency(c.total), true));
        }
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ReportsPage::exportPdf() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save sales report"),
                                                      QStringLiteral("sales_report.pdf"),
                                                      QStringLiteral("PDF files (*.pdf)"));
    if (path.isEmpty()) return;
    try {
        const QString html = DocumentService::reportHtml(QStringLiteral("Sales Report"), periodText(),
                                                         m_totals, m_productRows, m_customerRows);
        DocumentService::savePdf(html, path);
        UiUtil::showInfo(this, QStringLiteral("Report saved to:\n%1").arg(path));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ReportsPage::exportBestSellersCsv() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save sales CSV"),
                                                      QStringLiteral("best_sellers.csv"),
                                                      QStringLiteral("CSV files (*.csv)"));
    if (path.isEmpty()) return;
    try {
        QList<QStringList> rows;
        for (const ProductSalesRow& p : m_productRows) {
            rows.append(QStringList{p.code, p.name, QString::number(p.quantity), Money::format(p.revenue),
                                    Money::format(p.cogs), Money::format(p.grossProfit())});
        }
        ReportService::writeCsv(path,
                                QStringList{"Code", "Product", "Quantity sold", "Revenue", "COGS", "Gross profit"},
                                rows);
        UiUtil::showInfo(this, QStringLiteral("CSV saved to:\n%1").arg(path));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ReportsPage::exportInventoryCsv() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save inventory CSV"),
                                                      QStringLiteral("inventory.csv"),
                                                      QStringLiteral("CSV files (*.csv)"));
    if (path.isEmpty()) return;
    try {
        QList<QStringList> rows;
        for (const Product& p : ProductService::list()) {
            rows.append(QStringList{p.code, p.name, p.categoryName, QString::number(p.quantity),
                                    QString::number(p.minStock), Money::format(p.purchasePrice),
                                    Money::format(p.purchasePrice * p.quantity)});
        }
        ReportService::writeCsv(path,
                                QStringList{"Code", "Product", "Category", "On hand", "Min stock",
                                            "Purchase price", "Value at cost"},
                                rows);
        UiUtil::showInfo(this, QStringLiteral("CSV saved to:\n%1").arg(path));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
