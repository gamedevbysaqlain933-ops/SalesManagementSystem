#include "services/CustomerService.h"

#include "core/Database.h"

#include <QVariant>

namespace {

const QString kCustomerSelect = QStringLiteral(
    "SELECT c.id, c.name, c.phone, c.email, c.address, COUNT(s.id), COALESCE(SUM(s.total_cents), 0) "
    "FROM customers c LEFT JOIN sales s ON s.customer_id = c.id");

QList<Customer> queryCustomers(const QString& tail, const QVariantList& binds) {
    QSqlQuery q = Db::prepare(kCustomerSelect + tail);
    for (const QVariant& v : binds) q.addBindValue(v);
    Db::run(q);

    QList<Customer> out;
    while (q.next()) {
        Customer c;
        c.id = q.value(0).toLongLong();
        c.name = q.value(1).toString();
        c.phone = q.value(2).toString();
        c.email = q.value(3).toString();
        c.address = q.value(4).toString();
        c.purchaseCount = q.value(5).toInt();
        c.totalSpent = q.value(6).toLongLong();
        out.append(c);
    }
    return out;
}

void validate(const Customer& c) {
    if (c.name.trimmed().isEmpty()) throw DataError(QStringLiteral("Customer name is required."));
    if (c.name.size() > 120) throw DataError(QStringLiteral("Customer name is too long."));
    if (!c.email.trimmed().isEmpty() && !c.email.contains(QLatin1Char('@')))
        throw DataError(QStringLiteral("Enter a valid email address or leave the field empty."));
}

}  // namespace

QList<Customer> CustomerService::list(const QString& search) {
    const QString term = search.trimmed();
    QString tail;
    QVariantList binds;
    if (!term.isEmpty()) {
        const QString like = QStringLiteral("%") + term + QStringLiteral("%");
        tail = QStringLiteral(" WHERE c.name LIKE ? OR c.phone LIKE ? OR c.email LIKE ?");
        binds << like << like << like;
    }
    tail += QStringLiteral(" GROUP BY c.id ORDER BY c.name COLLATE NOCASE");
    return queryCustomers(tail, binds);
}

Customer CustomerService::get(qint64 id) {
    const QList<Customer> rows = queryCustomers(QStringLiteral(" WHERE c.id = ? GROUP BY c.id"), {id});
    if (rows.isEmpty()) throw DataError(QStringLiteral("Customer not found."));
    return rows.first();
}

qint64 CustomerService::create(const Customer& customer) {
    validate(customer);
    QSqlQuery q = Db::prepare("INSERT INTO customers (name, phone, email, address) VALUES (?, ?, ?, ?)");
    q.addBindValue(customer.name.trimmed());
    q.addBindValue(customer.phone.trimmed());
    q.addBindValue(customer.email.trimmed());
    q.addBindValue(customer.address.trimmed());
    Db::run(q);
    return q.lastInsertId().toLongLong();
}

void CustomerService::update(const Customer& customer) {
    if (customer.id <= 0) throw DataError(QStringLiteral("Invalid customer."));
    validate(customer);
    QSqlQuery q = Db::prepare("UPDATE customers SET name = ?, phone = ?, email = ?, address = ? WHERE id = ?");
    q.addBindValue(customer.name.trimmed());
    q.addBindValue(customer.phone.trimmed());
    q.addBindValue(customer.email.trimmed());
    q.addBindValue(customer.address.trimmed());
    q.addBindValue(customer.id);
    Db::run(q);
    if (q.numRowsAffected() != 1) throw DataError(QStringLiteral("This customer no longer exists."));
}

void CustomerService::remove(qint64 id) {
    Transaction tx;
    if (Db::scalar("SELECT COUNT(*) FROM sales WHERE customer_id = ?", {id}) > 0)
        throw DataError(QStringLiteral(
            "This customer has purchase history, so the record is kept for accurate reports."));
    QSqlQuery q = Db::prepare("DELETE FROM customers WHERE id = ?");
    q.addBindValue(id);
    Db::run(q);
    if (q.numRowsAffected() != 1) throw DataError(QStringLiteral("This customer no longer exists."));
    tx.commit();
}
