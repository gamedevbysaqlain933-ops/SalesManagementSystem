#include "ui/DashboardPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/ProductService.h"
#include "services/ReportService.h"
#include "services/SalesService.h"
#include "ui/Theme.h"
#include "ui/UiUtil.h"

#include <QColor>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtCharts>

namespace {

QLabel* addKpi(QGridLayout* grid, int row, int col, const QString& title) {
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    auto* caption = new QLabel(title);
    caption->setObjectName(QStringLiteral("kpiTitle"));
    auto* value = new QLabel(QStringLiteral("-"));
    value->setObjectName(QStringLiteral("kpiValue"));
    layout->addWidget(caption);
    layout->addWidget(value);
    grid->addWidget(card, row, col);
    return value;
}

QFrame* makeCard(const QString& title, QWidget* content) {
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);
    auto* caption = new QLabel(title);
    caption->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(caption);
    layout->addWidget(content, 1);
    return card;
}

QWidget* makeHost() {
    auto* host = new QWidget;
    auto* layout = new QVBoxLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    host->setMinimumHeight(230);
    return host;
}

// Replaces the chart inside a host widget. The chart is parented to its view,
// so deleting the old view releases the chart and its series without leaks.
void showChart(QWidget* host, QChart* chart) {
    QLayout* layout = host->layout();
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }
    auto* view = new QChartView(host);
    view->setRenderHint(QPainter::Antialiasing);
    view->setChart(chart);
    chart->setParent(view);
    layout->addWidget(view);
}

QChart* barChart(const QString& seriesName, const QStringList& labels, const QList<double>& values,
                 const QColor& color) {
    auto* set = new QBarSet(seriesName);
    set->setColor(color);
    double maxValue = 0.0;
    for (double v : values) {
        *set << v;
        maxValue = qMax(maxValue, v);
    }

    auto* series = new QBarSeries;
    series->append(set);

    auto* chart = new QChart;
    chart->addSeries(series);
    chart->legend()->hide();

    auto* axisX = new QBarCategoryAxis;
    axisX->append(labels);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto* axisY = new QValueAxis;
    axisY->setLabelFormat(QStringLiteral("%.0f"));
    axisY->setRange(0.0, maxValue > 0.0 ? maxValue * 1.15 : 1.0);
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    chart->setBackgroundBrush(QColor(Theme::colors().surface));
    chart->setBackgroundPen(Qt::NoPen);
    axisX->setLabelsColor(QColor(Theme::colors().muted));
    axisY->setLabelsColor(QColor(Theme::colors().muted));

    return chart;
}

}  // namespace

DashboardPage::DashboardPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(16);

    auto* kpis = new QGridLayout;
    kpis->setSpacing(16);
    m_revenue = addKpi(kpis, 0, 0, QStringLiteral("Total revenue (net)"));
    m_profit = addKpi(kpis, 0, 1, QStringLiteral("Total gross profit"));
    m_transactions = addKpi(kpis, 0, 2, QStringLiteral("Sales transactions"));
    m_products = addKpi(kpis, 1, 0, QStringLiteral("Products"));
    m_inventory = addKpi(kpis, 1, 1, QStringLiteral("Inventory value (at cost)"));
    m_lowStock = addKpi(kpis, 1, 2, QStringLiteral("Low-stock products"));
    root->addLayout(kpis);

    auto* top = new QHBoxLayout;
    top->setSpacing(16);
    m_dailyHost = makeHost();
    m_monthlyHost = makeHost();
    top->addWidget(makeCard(QStringLiteral("Daily sales - last 14 days"), m_dailyHost), 3);
    top->addWidget(makeCard(QStringLiteral("Monthly revenue - this year"), m_monthlyHost), 2);
    root->addLayout(top, 3);

    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(16);
    m_bestHost = makeHost();
    bottom->addWidget(makeCard(QStringLiteral("Best-selling products - all time"), m_bestHost), 3);

    m_recent = new QTableWidget;
    m_recent->setMinimumHeight(200);
    UiUtil::setupTable(m_recent, {"Invoice", "Date", "Customer", "Total"});
    bottom->addWidget(makeCard(QStringLiteral("Recent sales"), m_recent), 4);

    m_alerts = new QListWidget;
    m_alerts->setFrameShape(QFrame::NoFrame);
    m_alerts->setMinimumHeight(200);
    bottom->addWidget(makeCard(QStringLiteral("Low-stock alerts"), m_alerts), 3);
    root->addLayout(bottom, 3);

    refresh();
}

void DashboardPage::refresh() {
    try {
        const QDate today = QDate::currentDate();
        const QDate first = ReportService::earliestDate();
        const QDate last = ReportService::latestDate();

        const SalesTotals all = ReportService::totals(first, last);
        m_revenue->setText(Money::withCurrency(all.netRevenue));
        m_profit->setText(Money::withCurrency(all.grossProfit()));
        m_transactions->setText(QString::number(all.salesCount));
        m_products->setText(QString::number(ProductService::countProducts()));
        m_inventory->setText(Money::withCurrency(ProductService::inventoryValueAtCost()));

        const qint64 lowCount = ProductService::countLowStock();
        m_lowStock->setText(QString::number(lowCount));
        m_lowStock->setStyleSheet(lowCount > 0
            ? QStringLiteral("color: %1; font-size: 22px; font-weight: 700;").arg(Theme::colors().bad)
            : QString());

        QStringList dayLabels;
        QList<double> dayValues;
        for (const PeriodPoint& p : ReportService::dailyRevenue(today.addDays(-13), today)) {
            dayLabels << p.label;
            dayValues << Money::toDouble(p.amount);
        }
        showChart(m_dailyHost, barChart(QStringLiteral("Revenue"), dayLabels, dayValues, QColor("#2563eb")));

        QStringList monthLabels;
        QList<double> monthValues;
        for (const PeriodPoint& p : ReportService::monthlyRevenue(today.year())) {
            monthLabels << p.label;
            monthValues << Money::toDouble(p.amount);
        }
        showChart(m_monthlyHost, barChart(QStringLiteral("Revenue"), monthLabels, monthValues, QColor("#0d9488")));

        QStringList productLabels;
        QList<double> productValues;
        for (const ProductSalesRow& row : ReportService::salesByProduct(first, last, 5)) {
            productLabels << row.name.left(14);
            productValues << Money::toDouble(row.revenue);
        }
        showChart(m_bestHost, barChart(QStringLiteral("Revenue"), productLabels, productValues, QColor("#7c3aed")));

        const QList<SaleSummaryRow> recent = SalesService::history(first, last, QString(), 0, 10);
        m_recent->setRowCount(recent.size());
        for (int r = 0; r < recent.size(); ++r) {
            const SaleSummaryRow& s = recent[r];
            m_recent->setItem(r, 0, UiUtil::cell(s.invoiceNo));
            m_recent->setItem(r, 1, UiUtil::cell(s.saleDate));
            m_recent->setItem(r, 2, UiUtil::cell(s.customerName));
            m_recent->setItem(r, 3, UiUtil::cell(Money::withCurrency(s.total), true));
        }

        m_alerts->clear();
        for (const Product& p : ProductService::list(QString(), 0, true)) {
            auto* item = new QListWidgetItem(
                QStringLiteral("%1  (%2)  stock %3 / min %4").arg(p.name).arg(p.code).arg(p.quantity).arg(p.minStock));
            item->setForeground(QColor(Theme::colors().bad));
            m_alerts->addItem(item);
        }
        if (m_alerts->count() == 0) m_alerts->addItem(QStringLiteral("No low-stock products."));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
