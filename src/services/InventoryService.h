#pragma once

#include <QList>
#include <QString>

struct InventoryMovement {
    qint64 id = 0;
    QString productCode;
    QString productName;
    int change = 0;
    int balanceAfter = 0;
    QString reason;
    QString reference;
    QString createdAt;
};

namespace InventoryService {
// Applies a signed stock change in its own transaction. Stock below zero is rejected.
void adjust(qint64 productId, int change, const QString& reason, const QString& note = {});

// Writes an audit row. Must be called inside an open Transaction.
void recordMovement(qint64 productId, int change, int balanceAfter,
                    const QString& reason, const QString& reference);

QList<InventoryMovement> history(qint64 productId = 0, int limit = 300);
}
