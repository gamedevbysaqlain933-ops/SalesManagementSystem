#include "ui/ProductsPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/ProductService.h"
#include "ui/Theme.h"
#include "ui/UiUtil.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

// Shows the add/edit form. Returns false when cancelled. Input is validated here for
// format (prices) and by ProductService for business rules; on a rejected save the
// caller reopens this dialog with the user's entries preserved.
bool runProductDialog(QWidget* parent, Product& product, int& openingStock, bool isNew) {
    QDialog dlg(parent);
    dlg.setWindowTitle(isNew ? QStringLiteral("Add product") : QStringLiteral("Edit product"));
    dlg.setMinimumWidth(440);

    auto* code = new QLineEdit(product.code);
    code->setMaxLength(32);
    auto* name = new QLineEdit(product.name);
    name->setMaxLength(120);

    auto* category = new QComboBox;
    category->addItem(QStringLiteral("Uncategorized"), qint64(0));
    int selectedIndex = 0;
    for (const Category& c : ProductService::categories()) {
        category->addItem(c.name, c.id);
        if (c.id == product.categoryId) selectedIndex = category->count() - 1;
    }
    category->setCurrentIndex(selectedIndex);

    auto* purchase = new QLineEdit(Money::format(product.purchasePrice));
    auto* selling = new QLineEdit(Money::format(product.sellingPrice));
    auto* minStock = new QSpinBox;
    minStock->setRange(0, 1000000);
    minStock->setValue(product.minStock);
    auto* opening = new QSpinBox;
    opening->setRange(0, 1000000);
    opening->setValue(openingStock);

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("Product code *"), code);
    form->addRow(QStringLiteral("Name *"), name);
    form->addRow(QStringLiteral("Category"), category);
    form->addRow(QStringLiteral("Purchase price"), purchase);
    form->addRow(QStringLiteral("Selling price"), selling);
    form->addRow(QStringLiteral("Minimum stock"), minStock);
    if (isNew) {
        form->addRow(QStringLiteral("Opening stock"), opening);
    } else {
        form->addRow(QStringLiteral("Current stock"),
                     new QLabel(QStringLiteral("%1  (change stock on the Inventory page)").arg(product.quantity)));
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto* layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);

    while (dlg.exec() == QDialog::Accepted) {
        Money::Cents buy = 0;
        Money::Cents sell = 0;
        if (!Money::parse(purchase->text(), buy)) {
            UiUtil::showError(&dlg, QStringLiteral("Purchase price must be a number such as 12.50."));
            continue;
        }
        if (!Money::parse(selling->text(), sell)) {
            UiUtil::showError(&dlg, QStringLiteral("Selling price must be a number such as 15.00."));
            continue;
        }
        product.code = code->text().trimmed();
        product.name = name->text().trimmed();
        product.categoryId = category->currentData().toLongLong();
        product.purchasePrice = buy;
        product.sellingPrice = sell;
        product.minStock = minStock->value();
        openingStock = opening->value();
        return true;
    }
    return false;
}

}  // namespace

ProductsPage::ProductsPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(14);

    auto* bar = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("Search by code or name..."));
    m_search->setClearButtonEnabled(true);
    m_category = new QComboBox;
    UiUtil::compactCombo(m_category);
    m_lowOnly = new QCheckBox(QStringLiteral("Low stock only"));

    auto* categoryBtn = new QPushButton(QStringLiteral("New category"));
    categoryBtn->setObjectName(QStringLiteral("secondary"));
    auto* editBtn = new QPushButton(QStringLiteral("Edit"));
    editBtn->setObjectName(QStringLiteral("secondary"));
    auto* deleteBtn = new QPushButton(QStringLiteral("Delete"));
    deleteBtn->setObjectName(QStringLiteral("danger"));
    auto* addBtn = new QPushButton(QStringLiteral("Add product"));

    bar->addWidget(m_search, 1);
    bar->addWidget(m_category);
    bar->addWidget(m_lowOnly);
    root->addLayout(bar);

    auto* actions = new QHBoxLayout;
    actions->addStretch();
    actions->addWidget(categoryBtn);
    actions->addWidget(editBtn);
    actions->addWidget(deleteBtn);
    actions->addWidget(addBtn);
    root->addLayout(actions);

    m_table = new QTableWidget;
    UiUtil::setupTable(m_table, {"Code", "Name", "Category", "Purchase", "Selling", "In stock", "Min stock", "Status"});
    root->addWidget(m_table, 1);

    m_countLabel = new QLabel;
    m_countLabel->setObjectName(QStringLiteral("muted"));
    root->addWidget(m_countLabel);

    connect(m_search, &QLineEdit::textChanged, this, &ProductsPage::applyFilters);
    connect(m_category, &QComboBox::currentIndexChanged, this, &ProductsPage::applyFilters);
    connect(m_lowOnly, &QCheckBox::toggled, this, &ProductsPage::applyFilters);
    connect(addBtn, &QPushButton::clicked, this, &ProductsPage::addProduct);
    connect(editBtn, &QPushButton::clicked, this, &ProductsPage::editSelected);
    connect(deleteBtn, &QPushButton::clicked, this, &ProductsPage::deleteSelected);
    connect(categoryBtn, &QPushButton::clicked, this, &ProductsPage::addCategory);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) { editSelected(); });

    refresh();
}

void ProductsPage::refresh() {
    refreshCategories();
    applyFilters();
}

void ProductsPage::refreshCategories() {
    try {
        const qint64 current = m_category->currentData().toLongLong();
        QSignalBlocker blocker(m_category);
        m_category->clear();
        m_category->addItem(QStringLiteral("All categories"), qint64(0));
        int restore = 0;
        for (const Category& c : ProductService::categories()) {
            m_category->addItem(c.name, c.id);
            if (c.id == current) restore = m_category->count() - 1;
        }
        m_category->setCurrentIndex(restore);
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ProductsPage::applyFilters() {
    try {
        const qint64 selected = UiUtil::selectedId(m_table);
        const QList<Product> products = ProductService::list(
            m_search->text(), m_category->currentData().toLongLong(), m_lowOnly->isChecked());

        m_table->setRowCount(products.size());
        for (int r = 0; r < products.size(); ++r) {
            const Product& p = products[r];
            m_table->setItem(r, 0, UiUtil::cell(p.code, false, p.id));
            m_table->setItem(r, 1, UiUtil::cell(p.name));
            m_table->setItem(r, 2, UiUtil::cell(p.categoryName));
            m_table->setItem(r, 3, UiUtil::cell(Money::withCurrency(p.purchasePrice), true));
            m_table->setItem(r, 4, UiUtil::cell(Money::withCurrency(p.sellingPrice), true));
            m_table->setItem(r, 5, UiUtil::cell(QString::number(p.quantity), true));
            m_table->setItem(r, 6, UiUtil::cell(QString::number(p.minStock), true));
            auto* status = UiUtil::cell(p.isLowStock() ? QStringLiteral("Low stock") : QStringLiteral("In stock"));
            status->setForeground(p.isLowStock() ? QColor(Theme::colors().bad) : QColor(Theme::colors().good));
            m_table->setItem(r, 7, status);
        }
        UiUtil::selectRowById(m_table, selected);
        m_countLabel->setText(QStringLiteral("%1 product(s) shown").arg(products.size()));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ProductsPage::addProduct() {
    Product p;
    int opening = 0;
    while (runProductDialog(this, p, opening, true)) {
        try {
            ProductService::create(p, opening);
            emit dataChanged();
            return;
        } catch (const DataError& e) {
            UiUtil::showError(this, e.message());
        }
    }
}

void ProductsPage::editSelected() {
    const qint64 id = UiUtil::selectedId(m_table);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a product to edit."));
        return;
    }
    try {
        Product p = ProductService::get(id);
        int ignored = 0;
        while (runProductDialog(this, p, ignored, false)) {
            try {
                ProductService::update(p);
                emit dataChanged();
                return;
            } catch (const DataError& e) {
                UiUtil::showError(this, e.message());
            }
        }
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ProductsPage::deleteSelected() {
    const qint64 id = UiUtil::selectedId(m_table);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a product to delete."));
        return;
    }
    const QString name = m_table->item(m_table->currentRow(), 1)->text();
    if (!UiUtil::confirm(this, QStringLiteral(
            "Delete product \"%1\"?\n\nIts stock history will also be removed. "
            "Products that appear on past invoices cannot be deleted.").arg(name)))
        return;
    try {
        ProductService::remove(id);
        emit dataChanged();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void ProductsPage::addCategory() {
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("New category"),
                                               QStringLiteral("Category name:"), QLineEdit::Normal,
                                               QString(), &ok);
    if (!ok) return;
    try {
        ProductService::addCategory(name);
        refreshCategories();
        emit dataChanged();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
