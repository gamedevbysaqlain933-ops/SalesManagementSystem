#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QTableWidget;

class CustomersPage : public QWidget {
    Q_OBJECT
public:
    explicit CustomersPage(QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void dataChanged();

private:
    void addCustomer();
    void editSelected();
    void deleteSelected();
    void loadHistory();

    QLineEdit* m_search = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_countLabel = nullptr;
    QTableWidget* m_history = nullptr;
};
