#include "services/SalesService.h"

#include "core/Database.h"
#include "services/InventoryService.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <QVariant>
#include <map>

namespace {

QString makeInvoiceNumber() {
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    const QString random = QStringLiteral("%1")
                               .arg(QRandomGenerator::global()->bounded(0x10000u), 4, 16, QLatin1Char('0'))
                               .toUpper();
    return QStringLiteral("INV-%1-%2").arg(stamp).arg(random);
}

const QString kSummarySelect = QStringLiteral(
    "SELECT s.id, s.invoice_no, s.sale_date, COALESCE(c.name, 'Walk-in customer'), "
    "(SELECT COUNT(*) FROM sale_items i WHERE i.sale_id = s.id), "
    "s.subtotal_cents, s.discount_cents, s.total_cents, s.created_at "
    "FROM sales s LEFT JOIN customers c ON c.id = s.customer_id");

SaleSummaryRow readSummary(const QSqlQuery& q) {
    SaleSummaryRow r;
    r.id = q.value(0).toLongLong();
    r.invoiceNo = q.value(1).toString();
    r.saleDate = q.value(2).toString();
    r.customerName = q.value(3).toString();
    r.itemCount = q.value(4).toInt();
    r.subtotal = q.value(5).toLongLong();
    r.discount = q.value(6).toLongLong();
    r.total = q.value(7).toLongLong();
    r.createdAt = q.value(8).toString();
    return r;
}

}  // namespace

SaleResult SalesService::checkout(const QString& clientToken, qint64 customerId, Money::Cents discount,
                                  const QList<CartLine>& lines) {
    if (clientToken.trimmed().isEmpty()) throw DataError(QStringLiteral("Internal error: missing transaction token."));
    if (lines.isEmpty()) throw DataError(QStringLiteral("The cart is empty."));

    // Merge duplicate product lines so stock is checked against the combined quantity.
    std::map<qint64, int> quantities;
    for (const CartLine& line : lines) {
        if (line.quantity <= 0) throw DataError(QStringLiteral("Quantities must be greater than zero."));
        quantities[line.productId] += line.quantity;
    }

    Transaction tx;

    // Duplicate prevention: one checkout token can create at most one sale.
    QSqlQuery existing = Db::prepare("SELECT id, invoice_no, total_cents FROM sales WHERE client_token = ?");
    existing.addBindValue(clientToken);
    Db::run(existing);
    if (existing.next()) {
        SaleResult previous;
        previous.saleId = existing.value(0).toLongLong();
        previous.invoiceNo = existing.value(1).toString();
        previous.total = existing.value(2).toLongLong();
        previous.duplicate = true;
        existing.finish();
        tx.commit();
        return previous;
    }
    existing.finish();

    struct Priced {
        qint64 productId;
        QString name;
        int quantity;
        Money::Cents unitPrice;
        Money::Cents unitCost;
    };
    QList<Priced> priced;
    Money::Cents subtotal = 0;

    for (const auto& [productId, quantity] : quantities) {
        QSqlQuery p = Db::prepare("SELECT name, selling_price_cents, purchase_price_cents, quantity "
                                  "FROM products WHERE id = ?");
        p.addBindValue(productId);
        Db::run(p);
        if (!p.next()) throw DataError(QStringLiteral("A product in the cart no longer exists."));

        Priced item;
        item.productId = productId;
        item.name = p.value(0).toString();
        item.quantity = quantity;
        item.unitPrice = p.value(1).toLongLong();
        item.unitCost = p.value(2).toLongLong();
        const int stock = p.value(3).toInt();
        if (quantity > stock)
            throw DataError(QStringLiteral("Insufficient stock for \"%1\": %2 available, %3 requested.")
                                .arg(item.name).arg(stock).arg(quantity));

        subtotal += item.unitPrice * item.quantity;
        priced.append(item);
    }

    if (discount < 0 || discount > subtotal)
        throw DataError(QStringLiteral("The discount must be between 0 and the subtotal."));
    const Money::Cents total = subtotal - discount;
    const QString invoiceNo = makeInvoiceNumber();

    QSqlQuery sale = Db::prepare(
        "INSERT INTO sales (invoice_no, client_token, customer_id, sale_date, "
        "subtotal_cents, discount_cents, total_cents) VALUES (?, ?, ?, ?, ?, ?, ?)");
    sale.addBindValue(invoiceNo);
    sale.addBindValue(clientToken);
    sale.addBindValue(customerId > 0 ? QVariant(customerId) : QVariant());
    sale.addBindValue(QDate::currentDate().toString(Qt::ISODate));
    sale.addBindValue(subtotal);
    sale.addBindValue(discount);
    sale.addBindValue(total);
    Db::run(sale);
    const qint64 saleId = sale.lastInsertId().toLongLong();

    for (const Priced& item : priced) {
        QSqlQuery line = Db::prepare(
            "INSERT INTO sale_items (sale_id, product_id, product_name, quantity, "
            "unit_price_cents, unit_cost_cents, line_total_cents) VALUES (?, ?, ?, ?, ?, ?, ?)");
        line.addBindValue(saleId);
        line.addBindValue(item.productId);
        line.addBindValue(item.name);
        line.addBindValue(item.quantity);
        line.addBindValue(item.unitPrice);
        line.addBindValue(item.unitCost);
        line.addBindValue(item.unitPrice * item.quantity);
        Db::run(line);

        // The WHERE clause prevents negative stock even if another write slipped in.
        QSqlQuery stock = Db::prepare(
            "UPDATE products SET quantity = quantity - ?, updated_at = datetime('now','localtime') "
            "WHERE id = ? AND quantity >= ?");
        stock.addBindValue(item.quantity);
        stock.addBindValue(item.productId);
        stock.addBindValue(item.quantity);
        Db::run(stock);
        if (stock.numRowsAffected() != 1)
            throw DataError(QStringLiteral("Stock changed while saving the sale. Nothing was saved; "
                                           "please review the cart."));

        QSqlQuery balance = Db::prepare("SELECT quantity FROM products WHERE id = ?");
        balance.addBindValue(item.productId);
        Db::run(balance);
        balance.next();
        InventoryService::recordMovement(item.productId, -item.quantity, balance.value(0).toInt(),
                                         QStringLiteral("Sale"), invoiceNo);
    }

    tx.commit();

    SaleResult result;
    result.saleId = saleId;
    result.invoiceNo = invoiceNo;
    result.total = total;
    result.duplicate = false;
    return result;
}

QList<SaleSummaryRow> SalesService::history(const QDate& from, const QDate& to, const QString& search,
                                            qint64 customerId, int limit) {
    QString where = QStringLiteral("s.sale_date BETWEEN ? AND ?");
    QVariantList binds;
    binds << from.toString(Qt::ISODate) << to.toString(Qt::ISODate);

    const QString term = search.trimmed();
    if (!term.isEmpty()) {
        const QString like = QStringLiteral("%") + term + QStringLiteral("%");
        where += QStringLiteral(" AND (s.invoice_no LIKE ? OR c.name LIKE ?)");
        binds << like << like;
    }
    if (customerId > 0) {
        where += QStringLiteral(" AND s.customer_id = ?");
        binds << customerId;
    }

    QString sql = kSummarySelect + QStringLiteral(" WHERE ") + where + QStringLiteral(" ORDER BY s.id DESC");
    if (limit > 0) sql += QStringLiteral(" LIMIT ") + QString::number(limit);

    QSqlQuery q = Db::prepare(sql);
    for (const QVariant& v : binds) q.addBindValue(v);
    Db::run(q);

    QList<SaleSummaryRow> out;
    while (q.next()) out.append(readSummary(q));
    return out;
}

SaleDetail SalesService::detail(qint64 saleId) {
    QSqlQuery head = Db::prepare(kSummarySelect + QStringLiteral(" WHERE s.id = ?"));
    head.addBindValue(saleId);
    Db::run(head);
    if (!head.next()) throw DataError(QStringLiteral("Sale not found."));

    SaleDetail d;
    d.header = readSummary(head);
    head.finish();

    QSqlQuery contact = Db::prepare(
        "SELECT COALESCE(c.phone, ''), COALESCE(c.address, '') FROM sales s "
        "LEFT JOIN customers c ON c.id = s.customer_id WHERE s.id = ?");
    contact.addBindValue(saleId);
    Db::run(contact);
    if (contact.next()) {
        d.customerPhone = contact.value(0).toString();
        d.customerAddress = contact.value(1).toString();
    }
    contact.finish();

    QSqlQuery items = Db::prepare(
        "SELECT product_name, quantity, unit_price_cents, line_total_cents "
        "FROM sale_items WHERE sale_id = ? ORDER BY id");
    items.addBindValue(saleId);
    Db::run(items);
    while (items.next()) {
        SaleItem it;
        it.productName = items.value(0).toString();
        it.quantity = items.value(1).toInt();
        it.unitPrice = items.value(2).toLongLong();
        it.lineTotal = items.value(3).toLongLong();
        d.items.append(it);
    }
    return d;
}
