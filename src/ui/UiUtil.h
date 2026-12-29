#pragma once

#include <QComboBox>
#include <QHeaderView>
#include <QMessageBox>
#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QVariant>

namespace UiUtil {

inline void showError(QWidget* parent, const QString& message) {
    QMessageBox::critical(parent, QStringLiteral("Error"), message);
}

inline void showInfo(QWidget* parent, const QString& message) {
    QMessageBox::information(parent, QStringLiteral("Success"), message);
}

inline bool confirm(QWidget* parent, const QString& question) {
    return QMessageBox::question(parent, QStringLiteral("Please confirm"), question,
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

// Stops a combo box from widening its layout to fit its longest item.
inline void compactCombo(QComboBox* combo) {
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(18);
    combo->setMinimumWidth(130);
}

// Column headers that hold numbers are right-aligned, matching the cell values.
inline bool isNumericHeader(const QString& header) {
    static const QStringList numeric = {
        "Purchase", "Selling", "In stock", "Min stock", "On hand", "Qty", "Quantity sold",
        "Change", "Balance after", "Items", "Purchases", "Revenue", "COGS", "Gross profit",
        "Unit price", "Line total", "Total", "Total spent", "Value at cost"};
    return numeric.contains(header);
}

inline void setupTable(QTableWidget* table, const QStringList& headers) {
    table->setColumnCount(headers.size());
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    for (int c = 0; c < headers.size(); ++c) {
        auto* item = new QTableWidgetItem(headers.at(c));
        item->setTextAlignment(isNumericHeader(headers.at(c))
                                   ? (Qt::AlignRight | Qt::AlignVCenter)
                                   : (Qt::AlignLeft | Qt::AlignVCenter));
        table->setHorizontalHeaderItem(c, item);
    }
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->setVisible(false);
    // Size each column to its content; the last column absorbs the spare width.
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
}

inline QTableWidgetItem* cell(const QString& text, bool alignRight = false, const QVariant& data = {}) {
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(alignRight ? (Qt::AlignRight | Qt::AlignVCenter)
                                      : (Qt::AlignLeft | Qt::AlignVCenter));
    if (data.isValid()) item->setData(Qt::UserRole, data);
    return item;
}

// Returns the id stored on the current row (column 0), or 0 when nothing is selected.
inline qint64 selectedId(const QTableWidget* table) {
    const int row = table->currentRow();
    if (row < 0) return 0;
    const QTableWidgetItem* item = table->item(row, 0);
    return item ? item->data(Qt::UserRole).toLongLong() : 0;
}

inline void selectRowById(QTableWidget* table, qint64 id) {
    if (id <= 0) return;
    for (int r = 0; r < table->rowCount(); ++r) {
        const QTableWidgetItem* item = table->item(r, 0);
        if (item && item->data(Qt::UserRole).toLongLong() == id) {
            table->selectRow(r);
            return;
        }
    }
}

}  // namespace UiUtil
