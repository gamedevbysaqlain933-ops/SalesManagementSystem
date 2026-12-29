#pragma once

#include "core/Money.h"

#include <QVector>
#include <QWidget>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

class SalesPage : public QWidget {
    Q_OBJECT
public:
    explicit SalesPage(QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void dataChanged();

private:
    struct CartItem {
        qint64 productId = 0;
        QString name;
        int quantity = 0;
        Money::Cents unitPrice = 0;
    };

    void addToCart();
    void removeFromCart();
    void clearCart();
    void checkout();
    void showDetails();
    void exportSelectedInvoice();
    void printSelectedInvoice();
    void exportInvoice(qint64 saleId);
    void printInvoice(qint64 saleId);
    void refreshCart();
    void updateTotals();
    void reloadProducts();
    void reloadCustomers();
    void refreshHistory();
    bool discountValue(Money::Cents& out) const;
    Money::Cents cartSubtotal() const;

    QVector<CartItem> m_cart;
    QString m_token;  // one per checkout attempt; a repeated token cannot create a second sale

    QComboBox* m_product = nullptr;
    QSpinBox* m_quantity = nullptr;
    QTableWidget* m_cartTable = nullptr;
    QComboBox* m_customer = nullptr;
    QLineEdit* m_discount = nullptr;
    QLabel* m_subtotal = nullptr;
    QLabel* m_total = nullptr;
    QPushButton* m_checkout = nullptr;

    QLineEdit* m_historySearch = nullptr;
    QDateEdit* m_from = nullptr;
    QDateEdit* m_to = nullptr;
    QTableWidget* m_history = nullptr;
};
