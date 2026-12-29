#include "ui/InventoryPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/InventoryService.h"
#include "services/ProductService.h"
#include "ui/Theme.h"
#include "ui/UiUtil.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

InventoryPage::InventoryPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(14);

    // Summary strip
    auto* summary = new QHBoxLayout;
    m_valuation = new QLabel;
    m_valuation->setObjectName(QStringLiteral("kpiValue"));
    m_lowCount = new QLabel;
    m_lowCount->setObjectName(QStringLiteral("muted"));
    summary->addWidget(m_valuation);
    summary->addStretch();
    summary->addWidget(m_lowCount);
    root->addLayout(summary);

    // Middle row: stock table and adjustment form
    auto* middle = new QHBoxLayout;
    middle->setSpacing(16);

    auto* stockCard = new QFrame;
    stockCard->setObjectName(QStringLiteral("card"));
    auto* stockLayout = new QVBoxLayout(stockCard);
    stockLayout->setContentsMargins(18, 18, 18, 18);
    auto* stockHeader = new QHBoxLayout;
    auto* stockTitle = new QLabel(QStringLiteral("Stock levels"));
    stockTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_lowOnly = new QCheckBox(QStringLiteral("Low stock only"));
    stockHeader->addWidget(stockTitle);
    stockHeader->addStretch();
    stockHeader->addWidget(m_lowOnly);
    stockLayout->addLayout(stockHeader);
    m_stock = new QTableWidget;
    UiUtil::setupTable(m_stock, {"Code", "Name", "On hand", "Min stock", "Value at cost", "Status"});
    stockLayout->addWidget(m_stock);
    middle->addWidget(stockCard, 3);

    auto* adjustCard = new QFrame;
    adjustCard->setObjectName(QStringLiteral("card"));
    auto* adjustLayout = new QVBoxLayout(adjustCard);
    adjustLayout->setContentsMargins(18, 18, 18, 18);
    adjustLayout->setSpacing(10);
    auto* adjustTitle = new QLabel(QStringLiteral("Adjust stock"));
    adjustTitle->setObjectName(QStringLiteral("sectionTitle"));
    adjustLayout->addWidget(adjustTitle);

    m_adjustProduct = new QComboBox;
    UiUtil::compactCombo(m_adjustProduct);
    m_change = new QSpinBox;
    m_change->setRange(-1000000, 1000000);
    m_change->setValue(1);
    m_reason = new QComboBox;
    UiUtil::compactCombo(m_reason);
    m_reason->addItems({"Replenishment", "Stock correction", "Damaged or expired", "Returned to supplier", "Other"});
    m_note = new QLineEdit;
    m_note->setPlaceholderText(QStringLiteral("Supplier, reference or note (optional)"));

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("Product"), m_adjustProduct);
    form->addRow(QStringLiteral("Change"), m_change);
    form->addRow(QStringLiteral("Reason"), m_reason);
    form->addRow(QStringLiteral("Note"), m_note);
    adjustLayout->addLayout(form);

    auto* hint = new QLabel(QStringLiteral("Use a positive number to add stock and a negative number to remove it. "
                                           "Stock can never drop below zero."));
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);
    adjustLayout->addWidget(hint);

    auto* applyBtn = new QPushButton(QStringLiteral("Apply adjustment"));
    adjustLayout->addWidget(applyBtn);
    adjustLayout->addStretch();
    middle->addWidget(adjustCard, 2);
    root->addLayout(middle, 2);

    // Bottom: audit log
    auto* historyCard = new QFrame;
    historyCard->setObjectName(QStringLiteral("card"));
    auto* histLayout = new QVBoxLayout(historyCard);
    histLayout->setContentsMargins(18, 18, 18, 18);
    auto* histTitle = new QLabel(QStringLiteral("Inventory history (latest 300 movements)"));
    histTitle->setObjectName(QStringLiteral("sectionTitle"));
    histLayout->addWidget(histTitle);
    m_history = new QTableWidget;
    UiUtil::setupTable(m_history, {"When", "Product", "Change", "Balance after", "Reason", "Reference"});
    histLayout->addWidget(m_history);
    root->addWidget(historyCard, 2);

    connect(m_lowOnly, &QCheckBox::toggled, this, &InventoryPage::refresh);
    connect(applyBtn, &QPushButton::clicked, this, &InventoryPage::applyAdjustment);

    refresh();
}

void InventoryPage::refresh() {
    try {
        const qint64 selectedProduct = m_adjustProduct->currentData().toLongLong();
        const QList<Product> products = ProductService::list();

        // Stock table, optionally filtered to low-stock items.
        const bool lowOnly = m_lowOnly->isChecked();
        m_stock->setRowCount(0);
        for (const Product& p : products) {
            if (lowOnly && !p.isLowStock()) continue;
            const int row = m_stock->rowCount();
            m_stock->insertRow(row);
            m_stock->setItem(row, 0, UiUtil::cell(p.code));
            m_stock->setItem(row, 1, UiUtil::cell(p.name));
            m_stock->setItem(row, 2, UiUtil::cell(QString::number(p.quantity), true));
            m_stock->setItem(row, 3, UiUtil::cell(QString::number(p.minStock), true));
            m_stock->setItem(row, 4, UiUtil::cell(Money::withCurrency(p.purchasePrice * p.quantity), true));
            auto* status = UiUtil::cell(p.isLowStock() ? QStringLiteral("Low stock") : QStringLiteral("OK"));
            status->setForeground(p.isLowStock() ? QColor(Theme::colors().bad) : QColor(Theme::colors().good));
            m_stock->setItem(row, 5, status);
        }

        // Product picker for adjustments; keep the current choice when possible.
        {
            QSignalBlocker blocker(m_adjustProduct);
            m_adjustProduct->clear();
            int restore = 0;
            for (const Product& p : products) {
                m_adjustProduct->addItem(QStringLiteral("%1 - %2 (stock %3)").arg(p.code).arg(p.name).arg(p.quantity), p.id);
                if (p.id == selectedProduct) restore = m_adjustProduct->count() - 1;
            }
            if (m_adjustProduct->count() > 0) m_adjustProduct->setCurrentIndex(restore);
        }

        // Audit log.
        const QList<InventoryMovement> moves = InventoryService::history(0, 300);
        m_history->setRowCount(moves.size());
        for (int r = 0; r < moves.size(); ++r) {
            const InventoryMovement& m = moves[r];
            const QString change = m.change > 0 ? QStringLiteral("+%1").arg(m.change) : QString::number(m.change);
            auto* changeCell = UiUtil::cell(change, true);
            changeCell->setForeground(m.change > 0 ? QColor(Theme::colors().good) : QColor(Theme::colors().bad));
            m_history->setItem(r, 0, UiUtil::cell(m.createdAt));
            m_history->setItem(r, 1, UiUtil::cell(QStringLiteral("%1 - %2").arg(m.productCode, m.productName)));
            m_history->setItem(r, 2, changeCell);
            m_history->setItem(r, 3, UiUtil::cell(QString::number(m.balanceAfter), true));
            m_history->setItem(r, 4, UiUtil::cell(m.reason));
            m_history->setItem(r, 5, UiUtil::cell(m.reference));
        }

        m_valuation->setText(QStringLiteral("Inventory value at cost: %1")
                                 .arg(Money::withCurrency(ProductService::inventoryValueAtCost())));
        m_lowCount->setText(QStringLiteral("%1 product(s) at or below minimum stock")
                                .arg(ProductService::countLowStock()));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void InventoryPage::applyAdjustment() {
    const qint64 productId = m_adjustProduct->currentData().toLongLong();
    const int change = m_change->value();
    const QString reason = m_reason->currentText();

    if (productId <= 0) {
        UiUtil::showError(this, QStringLiteral("Choose a product to adjust."));
        return;
    }
    if (change == 0) {
        UiUtil::showError(this, QStringLiteral("Enter a non-zero quantity."));
        return;
    }
    if (reason == QLatin1String("Replenishment") && change < 0) {
        UiUtil::showError(this, QStringLiteral("Replenishment adds stock, so the quantity must be positive."));
        return;
    }

    try {
        InventoryService::adjust(productId, change, reason, m_note->text());
        m_change->setValue(1);
        m_note->clear();
        emit dataChanged();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
