#include "ui/SalesPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/CustomerService.h"
#include "services/DocumentService.h"
#include "services/ProductService.h"
#include "services/SalesService.h"
#include "ui/UiUtil.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>

namespace {

QString newToken() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

}  // namespace

SalesPage::SalesPage(QWidget* parent) : QWidget(parent), m_token(newToken()) {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(16);

    // ---- Left: point of sale ----
    auto* saleCard = new QFrame;
    saleCard->setObjectName(QStringLiteral("card"));
    auto* sale = new QVBoxLayout(saleCard);
    sale->setContentsMargins(18, 18, 18, 18);
    sale->setSpacing(10);

    auto* heading = new QLabel(QStringLiteral("New sale"));
    heading->setObjectName(QStringLiteral("sectionTitle"));
    sale->addWidget(heading);

    auto* pick = new QHBoxLayout;
    m_product = new QComboBox;
    UiUtil::compactCombo(m_product);
    m_quantity = new QSpinBox;
    m_quantity->setRange(1, 100000);
    m_quantity->setValue(1);
    auto* addBtn = new QPushButton(QStringLiteral("Add to cart"));
    pick->addWidget(m_product, 1);
    pick->addWidget(m_quantity);
    pick->addWidget(addBtn);
    sale->addLayout(pick);

    m_cartTable = new QTableWidget;
    UiUtil::setupTable(m_cartTable, {"Product", "Qty", "Unit price", "Line total"});
    sale->addWidget(m_cartTable, 1);

    auto* cartButtons = new QHBoxLayout;
    auto* removeBtn = new QPushButton(QStringLiteral("Remove selected"));
    removeBtn->setObjectName(QStringLiteral("secondary"));
    auto* clearBtn = new QPushButton(QStringLiteral("Clear cart"));
    clearBtn->setObjectName(QStringLiteral("secondary"));
    cartButtons->addWidget(removeBtn);
    cartButtons->addWidget(clearBtn);
    cartButtons->addStretch();
    sale->addLayout(cartButtons);

    auto* form = new QFormLayout;
    m_customer = new QComboBox;
    UiUtil::compactCombo(m_customer);
    m_discount = new QLineEdit;
    m_discount->setPlaceholderText(QStringLiteral("0.00"));
    form->addRow(QStringLiteral("Customer"), m_customer);
    form->addRow(QStringLiteral("Discount"), m_discount);
    sale->addLayout(form);

    m_subtotal = new QLabel;
    m_subtotal->setObjectName(QStringLiteral("muted"));
    m_total = new QLabel;
    m_total->setObjectName(QStringLiteral("kpiValue"));
    m_checkout = new QPushButton(QStringLiteral("Complete sale"));
    m_checkout->setMinimumHeight(42);
    sale->addWidget(m_subtotal);
    sale->addWidget(m_total);
    sale->addWidget(m_checkout);

    // ---- Right: sales history ----
    auto* historyCard = new QFrame;
    historyCard->setObjectName(QStringLiteral("card"));
    auto* hist = new QVBoxLayout(historyCard);
    hist->setContentsMargins(18, 18, 18, 18);
    hist->setSpacing(10);

    auto* histHeading = new QLabel(QStringLiteral("Sales history"));
    histHeading->setObjectName(QStringLiteral("sectionTitle"));
    hist->addWidget(histHeading);

    auto* filters = new QHBoxLayout;
    m_historySearch = new QLineEdit;
    m_historySearch->setPlaceholderText(QStringLiteral("Search invoice or customer..."));
    m_historySearch->setClearButtonEnabled(true);
    m_from = new QDateEdit(QDate::currentDate().addDays(-30));
    m_to = new QDateEdit(QDate::currentDate());
    for (QDateEdit* d : {m_from, m_to}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat(QStringLiteral("dd MMM yyyy"));
        d->setMinimumWidth(120);
    }
    filters->addWidget(m_historySearch, 1);
    filters->addWidget(new QLabel(QStringLiteral("From")));
    filters->addWidget(m_from);
    filters->addWidget(new QLabel(QStringLiteral("To")));
    filters->addWidget(m_to);
    hist->addLayout(filters);

    m_history = new QTableWidget;
    UiUtil::setupTable(m_history, {"Invoice", "Date", "Customer", "Items", "Total"});
    hist->addWidget(m_history, 1);

    auto* histButtons = new QHBoxLayout;
    auto* viewBtn = new QPushButton(QStringLiteral("View"));
    viewBtn->setObjectName(QStringLiteral("secondary"));
    auto* pdfBtn = new QPushButton(QStringLiteral("Export PDF"));
    pdfBtn->setObjectName(QStringLiteral("secondary"));
    auto* printBtn = new QPushButton(QStringLiteral("Print"));
    printBtn->setObjectName(QStringLiteral("secondary"));
    histButtons->addWidget(viewBtn);
    histButtons->addWidget(pdfBtn);
    histButtons->addWidget(printBtn);
    histButtons->addStretch();
    hist->addLayout(histButtons);

    root->addWidget(saleCard, 5);
    root->addWidget(historyCard, 6);

    connect(addBtn, &QPushButton::clicked, this, &SalesPage::addToCart);
    connect(removeBtn, &QPushButton::clicked, this, &SalesPage::removeFromCart);
    connect(clearBtn, &QPushButton::clicked, this, &SalesPage::clearCart);
    connect(m_discount, &QLineEdit::textChanged, this, &SalesPage::updateTotals);
    connect(m_checkout, &QPushButton::clicked, this, &SalesPage::checkout);
    connect(m_historySearch, &QLineEdit::textChanged, this, &SalesPage::refreshHistory);
    connect(m_from, &QDateEdit::dateChanged, this, &SalesPage::refreshHistory);
    connect(m_to, &QDateEdit::dateChanged, this, &SalesPage::refreshHistory);
    connect(viewBtn, &QPushButton::clicked, this, &SalesPage::showDetails);
    connect(pdfBtn, &QPushButton::clicked, this, &SalesPage::exportSelectedInvoice);
    connect(printBtn, &QPushButton::clicked, this, &SalesPage::printSelectedInvoice);
    connect(m_history, &QTableWidget::cellDoubleClicked, this, [this](int, int) { showDetails(); });

    refresh();
    refreshCart();
}

void SalesPage::refresh() {
    reloadProducts();
    reloadCustomers();
    refreshHistory();
}

void SalesPage::reloadProducts() {
    try {
        const qint64 current = m_product->currentData().toLongLong();
        QSignalBlocker blocker(m_product);
        m_product->clear();
        int restore = -1;
        for (const Product& p : ProductService::list()) {
            if (p.quantity <= 0) continue;  // sold-out items cannot be added to a cart
            const QString label = QStringLiteral("%1 - %2  |  %3 in stock  |  %4")
                                      .arg(p.code)
                                      .arg(p.name)
                                      .arg(p.quantity)
                                      .arg(Money::withCurrency(p.sellingPrice));
            m_product->addItem(label, p.id);
            if (p.id == current) restore = m_product->count() - 1;
        }
        if (restore >= 0) m_product->setCurrentIndex(restore);
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::reloadCustomers() {
    try {
        const qint64 current = m_customer->currentData().toLongLong();
        QSignalBlocker blocker(m_customer);
        m_customer->clear();
        m_customer->addItem(QStringLiteral("Walk-in customer (no details)"), qint64(0));
        int restore = 0;
        for (const Customer& c : CustomerService::list()) {
            const QString label = c.phone.isEmpty() ? c.name : QStringLiteral("%1 (%2)").arg(c.name, c.phone);
            m_customer->addItem(label, c.id);
            if (c.id == current) restore = m_customer->count() - 1;
        }
        m_customer->setCurrentIndex(restore);
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::addToCart() {
    const qint64 productId = m_product->currentData().toLongLong();
    if (productId <= 0) {
        UiUtil::showError(this, QStringLiteral("There are no products in stock to sell. Add stock first."));
        return;
    }
    try {
        const Product product = ProductService::get(productId);
        const int requested = m_quantity->value();

        int inCart = 0;
        for (const CartItem& item : m_cart)
            if (item.productId == productId) inCart += item.quantity;

        if (inCart + requested > product.quantity) {
            UiUtil::showError(this, QStringLiteral("Only %1 unit(s) of \"%2\" are in stock (%3 already in the cart).")
                                        .arg(product.quantity)
                                        .arg(product.name)
                                        .arg(inCart));
            return;
        }

        bool merged = false;
        for (CartItem& item : m_cart) {
            if (item.productId == productId) {
                item.quantity += requested;
                merged = true;
                break;
            }
        }
        if (!merged) {
            CartItem item;
            item.productId = productId;
            item.name = product.name;
            item.quantity = requested;
            item.unitPrice = product.sellingPrice;
            m_cart.append(item);
        }
        m_quantity->setValue(1);
        refreshCart();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::removeFromCart() {
    const int row = m_cartTable->currentRow();
    if (row < 0 || row >= m_cart.size()) return;
    m_cart.removeAt(row);
    refreshCart();
}

void SalesPage::clearCart() {
    if (m_cart.isEmpty()) return;
    if (!UiUtil::confirm(this, QStringLiteral("Clear all items from the cart?"))) return;
    m_cart.clear();
    refreshCart();
}

void SalesPage::refreshCart() {
    m_cartTable->setRowCount(m_cart.size());
    for (int r = 0; r < m_cart.size(); ++r) {
        const CartItem& item = m_cart[r];
        m_cartTable->setItem(r, 0, UiUtil::cell(item.name, false, item.productId));
        m_cartTable->setItem(r, 1, UiUtil::cell(QString::number(item.quantity), true));
        m_cartTable->setItem(r, 2, UiUtil::cell(Money::withCurrency(item.unitPrice), true));
        m_cartTable->setItem(r, 3, UiUtil::cell(Money::withCurrency(item.unitPrice * item.quantity), true));
    }
    updateTotals();
}

Money::Cents SalesPage::cartSubtotal() const {
    Money::Cents subtotal = 0;
    for (const CartItem& item : m_cart) subtotal += item.unitPrice * item.quantity;
    return subtotal;
}

bool SalesPage::discountValue(Money::Cents& out) const {
    const QString text = m_discount->text().trimmed();
    if (text.isEmpty()) {
        out = 0;
        return true;
    }
    return Money::parse(text, out);
}

void SalesPage::updateTotals() {
    const Money::Cents subtotal = cartSubtotal();
    Money::Cents discount = 0;
    const bool parsed = discountValue(discount);
    const bool valid = parsed && discount >= 0 && discount <= subtotal;

    m_subtotal->setText(QStringLiteral("Subtotal: %1").arg(Money::withCurrency(subtotal)));
    m_total->setText(valid ? QStringLiteral("Total: %1").arg(Money::withCurrency(subtotal - discount))
                           : QStringLiteral("Check the discount amount"));
    m_checkout->setEnabled(!m_cart.isEmpty() && valid);
}

void SalesPage::checkout() {
    if (m_cart.isEmpty()) {
        UiUtil::showError(this, QStringLiteral("The cart is empty."));
        return;
    }
    Money::Cents discount = 0;
    const Money::Cents subtotal = cartSubtotal();
    if (!discountValue(discount) || discount < 0 || discount > subtotal) {
        UiUtil::showError(this, QStringLiteral("Enter a valid discount that does not exceed the subtotal."));
        return;
    }
    const Money::Cents total = subtotal - discount;
    if (!UiUtil::confirm(this, QStringLiteral("Complete this sale for %1?").arg(Money::withCurrency(total))))
        return;

    QList<CartLine> lines;
    for (const CartItem& item : m_cart) {
        CartLine line;
        line.productId = item.productId;
        line.quantity = item.quantity;
        lines.append(line);
    }

    try {
        const SaleResult result = SalesService::checkout(
            m_token, m_customer->currentData().toLongLong(), discount, lines);

        if (result.duplicate) {
            UiUtil::showInfo(this, QStringLiteral("This sale was already saved as invoice %1.").arg(result.invoiceNo));
        } else {
            UiUtil::showInfo(this, QStringLiteral("Sale saved. Invoice %1 for %2.")
                                       .arg(result.invoiceNo)
                                       .arg(Money::withCurrency(result.total)));
        }

        // A new checkout gets a new token; the saved sale can never be recorded twice.
        m_token = newToken();
        m_cart.clear();
        m_discount->clear();
        m_customer->setCurrentIndex(0);
        refreshCart();
        emit dataChanged();

        if (!result.duplicate && UiUtil::confirm(this, QStringLiteral("Export this invoice as PDF now?")))
            exportInvoice(result.saleId);
    } catch (const DataError& e) {
        // The token is kept, so retrying after fixing the cause is safe.
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::refreshHistory() {
    try {
        const qint64 selected = UiUtil::selectedId(m_history);
        const QList<SaleSummaryRow> rows = SalesService::history(m_from->date(), m_to->date(), m_historySearch->text());

        m_history->setRowCount(rows.size());
        for (int r = 0; r < rows.size(); ++r) {
            const SaleSummaryRow& s = rows[r];
            m_history->setItem(r, 0, UiUtil::cell(s.invoiceNo, false, s.id));
            m_history->setItem(r, 1, UiUtil::cell(QDate::fromString(s.saleDate, Qt::ISODate).toString(QStringLiteral("dd MMM yyyy"))));
            m_history->setItem(r, 2, UiUtil::cell(s.customerName));
            m_history->setItem(r, 3, UiUtil::cell(QString::number(s.itemCount), true));
            m_history->setItem(r, 4, UiUtil::cell(Money::withCurrency(s.total), true));
        }
        UiUtil::selectRowById(m_history, selected);
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::showDetails() {
    const qint64 id = UiUtil::selectedId(m_history);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a sale in the history first."));
        return;
    }
    try {
        const SaleDetail sale = SalesService::detail(id);

        QDialog dlg(this);
        dlg.setWindowTitle(QStringLiteral("Invoice %1").arg(sale.header.invoiceNo));
        dlg.resize(580, 440);
        auto* layout = new QVBoxLayout(&dlg);

        auto* info = new QLabel(QStringLiteral(
            "<b>Invoice:</b> %1<br><b>Date:</b> %2<br><b>Customer:</b> %3<br>%4<br>"
            "<b>Subtotal:</b> %5 &nbsp; <b>Discount:</b> %6 &nbsp; <b>Total:</b> %7")
            .arg(sale.header.invoiceNo.toHtmlEscaped())
            .arg(QDate::fromString(sale.header.saleDate, Qt::ISODate).toString(QStringLiteral("dd MMM yyyy")))
            .arg(sale.header.customerName.toHtmlEscaped())
            .arg(sale.customerPhone.toHtmlEscaped())
            .arg(Money::withCurrency(sale.header.subtotal))
            .arg(Money::withCurrency(sale.header.discount))
            .arg(Money::withCurrency(sale.header.total)));
        info->setTextFormat(Qt::RichText);
        layout->addWidget(info);

        auto* items = new QTableWidget;
        UiUtil::setupTable(items, {"Product", "Qty", "Unit price", "Line total"});
        items->setRowCount(sale.items.size());
        for (int r = 0; r < sale.items.size(); ++r) {
            const SaleItem& it = sale.items[r];
            items->setItem(r, 0, UiUtil::cell(it.productName));
            items->setItem(r, 1, UiUtil::cell(QString::number(it.quantity), true));
            items->setItem(r, 2, UiUtil::cell(Money::withCurrency(it.unitPrice), true));
            items->setItem(r, 3, UiUtil::cell(Money::withCurrency(it.lineTotal), true));
        }
        layout->addWidget(items, 1);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        auto* pdf = buttons->addButton(QStringLiteral("Export PDF"), QDialogButtonBox::ActionRole);
        auto* print = buttons->addButton(QStringLiteral("Print"), QDialogButtonBox::ActionRole);
        connect(pdf, &QPushButton::clicked, this, [this, id] { exportInvoice(id); });
        connect(print, &QPushButton::clicked, this, [this, id] { printInvoice(id); });
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        layout->addWidget(buttons);

        dlg.exec();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::exportSelectedInvoice() {
    const qint64 id = UiUtil::selectedId(m_history);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a sale in the history first."));
        return;
    }
    exportInvoice(id);
}

void SalesPage::printSelectedInvoice() {
    const qint64 id = UiUtil::selectedId(m_history);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a sale in the history first."));
        return;
    }
    printInvoice(id);
}

void SalesPage::exportInvoice(qint64 saleId) {
    try {
        const SaleDetail sale = SalesService::detail(saleId);
        QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save invoice"),
                                                    sale.header.invoiceNo + QStringLiteral(".pdf"),
                                                    QStringLiteral("PDF files (*.pdf)"));
        if (path.isEmpty()) return;
        if (!path.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) path += QStringLiteral(".pdf");
        DocumentService::savePdf(DocumentService::invoiceHtml(sale), path);
        UiUtil::showInfo(this, QStringLiteral("Invoice saved to:\n%1").arg(path));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void SalesPage::printInvoice(qint64 saleId) {
    try {
        const SaleDetail sale = SalesService::detail(saleId);
        DocumentService::printHtml(DocumentService::invoiceHtml(sale), this);
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
