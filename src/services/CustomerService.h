#pragma once

#include "core/Money.h"

#include <QList>
#include <QString>

struct Customer {
    qint64 id = 0;
    QString name;
    QString phone;
    QString email;
    QString address;
    int purchaseCount = 0;        // computed from sales
    Money::Cents totalSpent = 0;  // computed from sales
};

namespace CustomerService {
QList<Customer> list(const QString& search = {});
Customer get(qint64 id);
qint64 create(const Customer& customer);
void update(const Customer& customer);
void remove(qint64 id);  // blocked when the customer has purchase history
}
