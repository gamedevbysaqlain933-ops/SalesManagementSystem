#include "services/ReportService.h"

#include "core/Database.h"

#include <QFile>
#include <QMap>
#include <QTextStream>
#include <QVariant>

namespace {

void bindRange(QSqlQuery& q, const QDate& from, const QDate& to) {
    q.addBindValue(from.toString(Qt::ISODate));
    q.addBindValue(to.toString(Qt::ISODate));
}

}  // namespace

QDate ReportService::earliestDate() { return QDate(2000, 1, 1); }
QDate ReportService::latestDate() { return QDate(2100, 12, 31); }

SalesTotals ReportService::totals(const QDate& from, const QDate& to) {
    SalesTotals t;

    QSqlQuery s = Db::prepare(
        "SELECT COUNT(*), COALESCE(SUM(total_cents), 0), COALESCE(SUM(discount_cents), 0) "
        "FROM sales WHERE sale_date BETWEEN ? AND ?");
    bindRange(s, from, to);
    Db::run(s);
    if (s.next()) {
        t.salesCount = s.value(0).toInt();
        t.netRevenue = s.value(1).toLongLong();
        t.discounts = s.value(2).toLongLong();
    }
    s.finish();

    QSqlQuery i = Db::prepare(
        "SELECT COALESCE(SUM(i.line_total_cents), 0), COALESCE(SUM(i.unit_cost_cents * i.quantity), 0) "
        "FROM sale_items i JOIN sales s ON s.id = i.sale_id WHERE s.sale_date BETWEEN ? AND ?");
    bindRange(i, from, to);
    Db::run(i);
    if (i.next()) {
        t.grossRevenue = i.value(0).toLongLong();
        t.costOfGoodsSold = i.value(1).toLongLong();
    }
    return t;
}

QList<ProductSalesRow> ReportService::salesByProduct(const QDate& from, const QDate& to, int limit) {
    QString sql = QStringLiteral(
        "SELECT p.product_code, p.name, SUM(i.quantity), SUM(i.line_total_cents), "
        "SUM(i.unit_cost_cents * i.quantity) "
        "FROM sale_items i JOIN sales s ON s.id = i.sale_id JOIN products p ON p.id = i.product_id "
        "WHERE s.sale_date BETWEEN ? AND ? GROUP BY i.product_id "
        "ORDER BY SUM(i.line_total_cents) DESC");
    if (limit > 0) sql += QStringLiteral(" LIMIT ") + QString::number(limit);

    QSqlQuery q = Db::prepare(sql);
    bindRange(q, from, to);
    Db::run(q);

    QList<ProductSalesRow> out;
    while (q.next()) {
        ProductSalesRow r;
        r.code = q.value(0).toString();
        r.name = q.value(1).toString();
        r.quantity = q.value(2).toInt();
        r.revenue = q.value(3).toLongLong();
        r.cogs = q.value(4).toLongLong();
        out.append(r);
    }
    return out;
}

QList<CustomerSalesRow> ReportService::salesByCustomer(const QDate& from, const QDate& to) {
    QSqlQuery q = Db::prepare(
        "SELECT COALESCE(c.name, 'Walk-in customers'), COUNT(s.id), SUM(s.total_cents) "
        "FROM sales s LEFT JOIN customers c ON c.id = s.customer_id "
        "WHERE s.sale_date BETWEEN ? AND ? GROUP BY s.customer_id ORDER BY SUM(s.total_cents) DESC");
    bindRange(q, from, to);
    Db::run(q);

    QList<CustomerSalesRow> out;
    while (q.next()) {
        CustomerSalesRow r;
        r.name = q.value(0).toString();
        r.purchases = q.value(1).toInt();
        r.total = q.value(2).toLongLong();
        out.append(r);
    }
    return out;
}

QList<PeriodPoint> ReportService::dailyRevenue(const QDate& from, const QDate& to) {
    QSqlQuery q = Db::prepare(
        "SELECT sale_date, SUM(total_cents) FROM sales WHERE sale_date BETWEEN ? AND ? GROUP BY sale_date");
    bindRange(q, from, to);
    Db::run(q);

    QMap<QString, Money::Cents> byDay;
    while (q.next()) byDay.insert(q.value(0).toString(), q.value(1).toLongLong());

    QList<PeriodPoint> out;
    for (QDate d = from; d <= to; d = d.addDays(1)) {
        PeriodPoint p;
        p.label = d.toString(QStringLiteral("dd MMM"));
        p.amount = byDay.value(d.toString(Qt::ISODate), 0);
        out.append(p);
    }
    return out;
}

QList<PeriodPoint> ReportService::monthlyRevenue(int year) {
    QSqlQuery q = Db::prepare(
        "SELECT CAST(substr(sale_date, 6, 2) AS INTEGER), SUM(total_cents) "
        "FROM sales WHERE sale_date BETWEEN ? AND ? GROUP BY 1");
    bindRange(q, QDate(year, 1, 1), QDate(year, 12, 31));
    Db::run(q);

    Money::Cents months[13] = {0};
    while (q.next()) {
        const int m = q.value(0).toInt();
        if (m >= 1 && m <= 12) months[m] = q.value(1).toLongLong();
    }

    QList<PeriodPoint> out;
    for (int m = 1; m <= 12; ++m) {
        PeriodPoint p;
        p.label = QDate(year, m, 1).toString(QStringLiteral("MMM"));
        p.amount = months[m];
        out.append(p);
    }
    return out;
}

void ReportService::writeCsv(const QString& path, const QStringList& header, const QList<QStringList>& rows) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        throw DataError(QStringLiteral("Cannot write the file: %1").arg(file.errorString()));

    // Escapes a cell: neutralises spreadsheet formula injection, then applies CSV quoting.
    auto escape = [](QString text) {
        if (!text.isEmpty() && QStringLiteral("=+-@").contains(text.at(0)))
            text.prepend(QLatin1Char('\''));
        if (text.contains(QLatin1Char(',')) || text.contains(QLatin1Char('"')) || text.contains(QLatin1Char('\n')))
            text = QStringLiteral("\"") + text.replace(QLatin1Char('"'), QStringLiteral("\"\"")) + QStringLiteral("\"");
        return text;
    };

    QTextStream out(&file);
    out << QChar(0xFEFF);  // UTF-8 byte-order mark so Excel reads the encoding correctly

    auto writeRow = [&out, &escape](const QStringList& cells) {
        QStringList escaped;
        for (const QString& c : cells) escaped << escape(c);
        out << escaped.join(QStringLiteral(",")) << "\n";
    };

    writeRow(header);
    for (const QStringList& row : rows) writeRow(row);
    out.flush();
    file.close();
    if (file.error() != QFileDevice::NoError)
        throw DataError(QStringLiteral("Writing the file failed: %1").arg(file.errorString()));
}
