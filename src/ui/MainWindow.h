#pragma once

#include <QMainWindow>

class QListWidget;
class QLabel;
class QStackedWidget;
class DashboardPage;
class SalesPage;
class ProductsPage;
class InventoryPage;
class CustomersPage;
class ReportsPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString& dbPath, QWidget* parent = nullptr);

public slots:
    void refreshAll();

private:
    void backup();
    void restore();
    void reset();
    void openSettings();
    void applyTheme();

    QListWidget* m_nav = nullptr;
    QLabel* m_title = nullptr;
    QStackedWidget* m_pages = nullptr;
    DashboardPage* m_dashboard = nullptr;
    SalesPage* m_sales = nullptr;
    ProductsPage* m_products = nullptr;
    InventoryPage* m_inventory = nullptr;
    CustomersPage* m_customers = nullptr;
    ReportsPage* m_reports = nullptr;
    QString m_settingsPath;
};
