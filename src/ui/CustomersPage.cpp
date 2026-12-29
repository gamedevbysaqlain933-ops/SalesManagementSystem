#include "ui/CustomersPage.h"

#include "core/Database.h"
#include "core/Money.h"
#include "services/CustomerService.h"
#include "services/ReportService.h"
#include "services/SalesService.h"
#include "ui/UiUtil.h"

#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

bool runCustomerDialog(QWidget* parent, Customer& c) {
    QDialog dlg(parent);
    dlg.setWindowTitle(c.id > 0 ? QStringLiteral("Edit customer") : QStringLiteral("Add customer"));
    dlg.setMinimumWidth(420);

    auto* name = new QLineEdit(c.name);
    auto* phone = new QLineEdit(c.phone);
    auto* email = new QLineEdit(c.email);
    auto* address = new QLineEdit(c.address);

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("Full name *"), name);
    form->addRow(QStringLiteral("Phone"), phone);
    form->addRow(QStringLiteral("Email"), email);
    form->addRow(QStringLiteral("Address"), address);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto* layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted) return false;
    c.name = name->text().trimmed();
    c.phone = phone->text().trimmed();
    c.email = email->text().trimmed();
    c.address = address->text().trimmed();
    return true;
}

}  // namespace

CustomersPage::CustomersPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(14);

    auto* bar = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("Search by name, phone or email..."));
    m_search->setClearButtonEnabled(true);
    auto* editBtn = new QPushButton(QStringLiteral("Edit"));
    editBtn->setObjectName(QStringLiteral("secondary"));
    auto* deleteBtn = new QPushButton(QStringLiteral("Delete"));
    deleteBtn->setObjectName(QStringLiteral("danger"));
    auto* addBtn = new QPushButton(QStringLiteral("Add customer"));
    bar->addWidget(m_search, 1);
    bar->addWidget(editBtn);
    bar->addWidget(deleteBtn);
    bar->addWidget(addBtn);
    root->addLayout(bar);

    m_table = new QTableWidget;
    UiUtil::setupTable(m_table, {"Name", "Phone", "Email", "Purchases", "Total spent"});
    root->addWidget(m_table, 2);

    m_countLabel = new QLabel;
    m_countLabel->setObjectName(QStringLiteral("muted"));
    root->addWidget(m_countLabel);

    auto* historyCard = new QFrame;
    historyCard->setObjectName(QStringLiteral("card"));
    auto* hist = new QVBoxLayout(historyCard);
    hist->setContentsMargins(18, 18, 18, 18);
    auto* heading = new QLabel(QStringLiteral("Purchase history - selected customer"));
    heading->setObjectName(QStringLiteral("sectionTitle"));
    hist->addWidget(heading);
    m_history = new QTableWidget;
    UiUtil::setupTable(m_history, {"Invoice", "Date", "Items", "Total"});
    hist->addWidget(m_history);
    root->addWidget(historyCard, 1);

    connect(m_search, &QLineEdit::textChanged, this, &CustomersPage::refresh);
    connect(addBtn, &QPushButton::clicked, this, &CustomersPage::addCustomer);
    connect(editBtn, &QPushButton::clicked, this, &CustomersPage::editSelected);
    connect(deleteBtn, &QPushButton::clicked, this, &CustomersPage::deleteSelected);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &CustomersPage::loadHistory);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) { editSelected(); });

    refresh();
}

void CustomersPage::refresh() {
    try {
        const qint64 selected = UiUtil::selectedId(m_table);
        const QList<Customer> customers = CustomerService::list(m_search->text());

        m_table->setRowCount(customers.size());
        for (int r = 0; r < customers.size(); ++r) {
            const Customer& c = customers[r];
            m_table->setItem(r, 0, UiUtil::cell(c.name, false, c.id));
            m_table->setItem(r, 1, UiUtil::cell(c.phone));
            m_table->setItem(r, 2, UiUtil::cell(c.email));
            m_table->setItem(r, 3, UiUtil::cell(QString::number(c.purchaseCount), true));
            m_table->setItem(r, 4, UiUtil::cell(Money::withCurrency(c.totalSpent), true));
        }
        UiUtil::selectRowById(m_table, selected);
        m_countLabel->setText(QStringLiteral("%1 customer(s)").arg(customers.size()));
        loadHistory();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void CustomersPage::loadHistory() {
    m_history->setRowCount(0);
    const qint64 id = UiUtil::selectedId(m_table);
    if (id <= 0) return;
    try {
        const QList<SaleSummaryRow> rows = SalesService::history(
            ReportService::earliestDate(), ReportService::latestDate(), QString(), id);
        m_history->setRowCount(rows.size());
        for (int r = 0; r < rows.size(); ++r) {
            const SaleSummaryRow& s = rows[r];
            m_history->setItem(r, 0, UiUtil::cell(s.invoiceNo));
            m_history->setItem(r, 1, UiUtil::cell(QDate::fromString(s.saleDate, Qt::ISODate).toString(QStringLiteral("dd MMM yyyy"))));
            m_history->setItem(r, 2, UiUtil::cell(QString::number(s.itemCount), true));
            m_history->setItem(r, 3, UiUtil::cell(Money::withCurrency(s.total), true));
        }
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void CustomersPage::addCustomer() {
    Customer c;
    while (runCustomerDialog(this, c)) {
        try {
            CustomerService::create(c);
            emit dataChanged();
            return;
        } catch (const DataError& e) {
            UiUtil::showError(this, e.message());
        }
    }
}

void CustomersPage::editSelected() {
    const qint64 id = UiUtil::selectedId(m_table);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a customer to edit."));
        return;
    }
    try {
        Customer c = CustomerService::get(id);
        while (runCustomerDialog(this, c)) {
            try {
                CustomerService::update(c);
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

void CustomersPage::deleteSelected() {
    const qint64 id = UiUtil::selectedId(m_table);
    if (id <= 0) {
        UiUtil::showError(this, QStringLiteral("Select a customer to delete."));
        return;
    }
    const QString name = m_table->item(m_table->currentRow(), 0)->text();
    if (!UiUtil::confirm(this, QStringLiteral("Delete customer \"%1\"?").arg(name))) return;
    try {
        CustomerService::remove(id);
        emit dataChanged();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}
