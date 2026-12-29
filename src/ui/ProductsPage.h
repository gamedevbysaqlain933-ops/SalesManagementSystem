#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;

class ProductsPage : public QWidget {
    Q_OBJECT
public:
    explicit ProductsPage(QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void dataChanged();

private:
    void refreshCategories();
    void applyFilters();
    void addProduct();
    void editSelected();
    void deleteSelected();
    void addCategory();

    QLineEdit* m_search = nullptr;
    QComboBox* m_category = nullptr;
    QCheckBox* m_lowOnly = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_countLabel = nullptr;
};
