#pragma once

#include <QWidget>

class QLabel;
class QTableWidget;
class QListWidget;

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(QWidget* parent = nullptr);

public slots:
    void refresh();

private:
    QLabel* m_revenue = nullptr;
    QLabel* m_profit = nullptr;
    QLabel* m_transactions = nullptr;
    QLabel* m_products = nullptr;
    QLabel* m_inventory = nullptr;
    QLabel* m_lowStock = nullptr;
    QWidget* m_dailyHost = nullptr;
    QWidget* m_monthlyHost = nullptr;
    QWidget* m_bestHost = nullptr;
    QTableWidget* m_recent = nullptr;
    QListWidget* m_alerts = nullptr;
};
