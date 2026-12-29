#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

class InventoryPage : public QWidget {
    Q_OBJECT
public:
    explicit InventoryPage(QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void dataChanged();

private:
    void applyAdjustment();

    QLabel* m_valuation = nullptr;
    QLabel* m_lowCount = nullptr;
    QCheckBox* m_lowOnly = nullptr;
    QTableWidget* m_stock = nullptr;
    QComboBox* m_adjustProduct = nullptr;
    QSpinBox* m_change = nullptr;
    QComboBox* m_reason = nullptr;
    QLineEdit* m_note = nullptr;
    QTableWidget* m_history = nullptr;
};
