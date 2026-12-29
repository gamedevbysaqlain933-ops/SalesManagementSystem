#include "services/InventoryService.h"

#include "core/Database.h"

void InventoryService::recordMovement(qint64 productId, int change, int balanceAfter,
                                      const QString& reason, const QString& reference) {
    QSqlQuery q = Db::prepare(
        "INSERT INTO inventory_transactions (product_id, change_qty, balance_after, reason, reference) "
        "VALUES (?, ?, ?, COALESCE(?, ''), COALESCE(?, ''))");
    // A null QString binds as SQL NULL, which violates NOT NULL columns. Normalise to "".
    const QString safeReason = reason.isNull() ? QStringLiteral("") : reason;
    const QString safeReference = reference.isNull() ? QStringLiteral("") : reference;

    q.addBindValue(productId);
    q.addBindValue(change);
    q.addBindValue(balanceAfter);
    q.addBindValue(safeReason);
    q.addBindValue(safeReference);
    Db::run(q);
}

void InventoryService::adjust(qint64 productId, int change, const QString& reason, const QString& note) {
    if (change == 0) throw DataError(QStringLiteral("The quantity change cannot be zero."));
    if (reason.trimmed().isEmpty()) throw DataError(QStringLiteral("Choose a reason for the stock change."));

    Transaction tx;

    QSqlQuery current = Db::prepare("SELECT quantity FROM products WHERE id = ?");
    current.addBindValue(productId);
    Db::run(current);
    if (!current.next()) throw DataError(QStringLiteral("Product not found."));
    const int available = current.value(0).toInt();
    current.finish();

    if (available + change < 0)
        throw DataError(QStringLiteral("Stock cannot go below zero. Available: %1, requested reduction: %2.")
                            .arg(available).arg(-change));

    QSqlQuery update = Db::prepare(
        "UPDATE products SET quantity = quantity + ?, updated_at = datetime('now','localtime') "
        "WHERE id = ? AND quantity + ? >= 0");
    update.addBindValue(change);
    update.addBindValue(productId);
    update.addBindValue(change);
    Db::run(update);
    if (update.numRowsAffected() != 1)
        throw DataError(QStringLiteral("Stock changed while updating. Please try again."));

    recordMovement(productId, change, available + change, reason.trimmed(), note.trimmed());
    tx.commit();
}

QList<InventoryMovement> InventoryService::history(qint64 productId, int limit) {
    QString sql = QStringLiteral(
        "SELECT t.id, p.product_code, p.name, t.change_qty, t.balance_after, t.reason, t.reference, t.created_at "
        "FROM inventory_transactions t JOIN products p ON p.id = t.product_id");
    QVariantList binds;
    if (productId > 0) {
        sql += QStringLiteral(" WHERE t.product_id = ?");
        binds << productId;
    }
    sql += QStringLiteral(" ORDER BY t.id DESC LIMIT ") + QString::number(limit);

    QSqlQuery q = Db::prepare(sql);
    for (const QVariant& v : binds) q.addBindValue(v);
    Db::run(q);

    QList<InventoryMovement> out;
    while (q.next()) {
        InventoryMovement m;
        m.id = q.value(0).toLongLong();
        m.productCode = q.value(1).toString();
        m.productName = q.value(2).toString();
        m.change = q.value(3).toInt();
        m.balanceAfter = q.value(4).toInt();
        m.reason = q.value(5).toString();
        m.reference = q.value(6).toString();
        m.createdAt = q.value(7).toString();
        out.append(m);
    }
    return out;
}
