#include "ui/MainWindow.h"

#include "core/AppSettings.h"
#include "core/Database.h"
#include "core/Money.h"
#include "ui/Theme.h"
#include "ui/CustomersPage.h"
#include "ui/DashboardPage.h"
#include "ui/InventoryPage.h"
#include "ui/ProductsPage.h"
#include "ui/ReportsPage.h"
#include "ui/SalesPage.h"
#include "ui/UiUtil.h"

#include <QDate>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QCoreApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QProcess>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QStatusBar>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {
// Every page scrolls instead of being squeezed when the window is small.
QScrollArea* scrollable(QWidget* page) {
    auto* area = new QScrollArea;
    area->setWidget(page);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    return area;
}
}  // namespace

MainWindow::MainWindow(const QString& dbPath, QWidget* parent) : QMainWindow(parent) {
    m_settingsPath = QFileInfo(dbPath).absolutePath() + QStringLiteral("/settings.ini");
    setWindowTitle(QStringLiteral("Sales Management System"));
    resize(1280, 800);
    setMinimumSize(960, 600);

    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("central"));
    setCentralWidget(central);
    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Sidebar navigation
    auto* sidebar = new QFrame;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(230);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 16);
    auto* brand = new QLabel(QStringLiteral("SalesHub"));
    brand->setObjectName(QStringLiteral("brand"));
    sideLayout->addWidget(brand);

    m_nav = new QListWidget;
    m_nav->setObjectName(QStringLiteral("nav"));
    m_nav->setFrameShape(QFrame::NoFrame);
    m_nav->addItems({"Dashboard", "Sales", "Products", "Inventory", "Customers", "Reports"});
    sideLayout->addWidget(m_nav, 1);
    root->addWidget(sidebar);

    // Top bar and page stack
    auto* right = new QVBoxLayout;
    right->setSpacing(0);

    auto* topbar = new QFrame;
    topbar->setObjectName(QStringLiteral("topbar"));
    topbar->setFixedHeight(64);
    auto* topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(24, 0, 24, 0);
    m_title = new QLabel;
    m_title->setObjectName(QStringLiteral("pageTitle"));
    topLayout->addWidget(m_title);
    topLayout->addStretch();
    auto* backupBtn = new QPushButton(QStringLiteral("Backup database"));
    backupBtn->setObjectName(QStringLiteral("secondary"));
    auto* restoreBtn = new QPushButton(QStringLiteral("Restore database"));
    restoreBtn->setObjectName(QStringLiteral("secondary"));
    auto* settingsBtn = new QPushButton(QStringLiteral("Settings"));
    settingsBtn->setObjectName(QStringLiteral("secondary"));
    auto* resetBtn = new QPushButton(QStringLiteral("Reset data"));
    resetBtn->setObjectName(QStringLiteral("danger"));
    topLayout->addWidget(backupBtn);
    topLayout->addWidget(restoreBtn);
    topLayout->addWidget(settingsBtn);
    topLayout->addWidget(resetBtn);
    right->addWidget(topbar);

    m_pages = new QStackedWidget;
    m_dashboard = new DashboardPage;
    m_sales = new SalesPage;
    m_products = new ProductsPage;
    m_inventory = new InventoryPage;
    m_customers = new CustomersPage;
    m_reports = new ReportsPage;
    m_pages->addWidget(scrollable(m_dashboard));   // order must match the navigation list
    m_pages->addWidget(scrollable(m_sales));
    m_pages->addWidget(scrollable(m_products));
    m_pages->addWidget(scrollable(m_inventory));
    m_pages->addWidget(scrollable(m_customers));
    m_pages->addWidget(scrollable(m_reports));
    right->addWidget(m_pages, 1);
    root->addLayout(right, 1);

    // Any page that changes data refreshes every page, so dashboards stay current.
    connect(m_sales, &SalesPage::dataChanged, this, &MainWindow::refreshAll);
    connect(m_products, &ProductsPage::dataChanged, this, &MainWindow::refreshAll);
    connect(m_inventory, &InventoryPage::dataChanged, this, &MainWindow::refreshAll);
    connect(m_customers, &CustomersPage::dataChanged, this, &MainWindow::refreshAll);

    connect(m_nav, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0) return;
        m_pages->setCurrentIndex(row);
        m_title->setText(m_nav->item(row)->text());
        refreshAll();
    });
    connect(backupBtn, &QPushButton::clicked, this, &MainWindow::backup);
    connect(restoreBtn, &QPushButton::clicked, this, &MainWindow::restore);
    connect(resetBtn, &QPushButton::clicked, this, &MainWindow::reset);
    connect(settingsBtn, &QPushButton::clicked, this, &MainWindow::openSettings);

    statusBar()->showMessage(QStringLiteral("Database: %1").arg(dbPath));
    m_nav->setCurrentRow(0);
    refreshAll();
}

void MainWindow::refreshAll() {
    m_dashboard->refresh();
    m_sales->refresh();
    m_products->refresh();
    m_inventory->refresh();
    m_customers->refresh();
    m_reports->refresh();
}

void MainWindow::backup() {
    const QString suggested = QStringLiteral("sales_backup_%1.db").arg(QDate::currentDate().toString(QStringLiteral("yyyyMMdd")));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save database backup"),
                                                      suggested, QStringLiteral("SQLite database (*.db)"));
    if (path.isEmpty()) return;
    try {
        Database::backupTo(path);
        UiUtil::showInfo(this, QStringLiteral("Backup saved to:\n%1").arg(path));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
    }
}

void MainWindow::restore() {
    if (!UiUtil::confirm(this, QStringLiteral(
            "Restoring replaces ALL current data with the selected backup.\n\n"
            "Your current data is kept as a .pre-restore file next to the database. Continue?")))
        return;

    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Select backup file"), QString(),
                                                      QStringLiteral("SQLite database (*.db *.sqlite);;All files (*)"));
    if (path.isEmpty()) return;
    try {
        Database::restoreFrom(path);
        refreshAll();
        UiUtil::showInfo(this, QStringLiteral("Database restored successfully."));
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
        refreshAll();
    }
}

void MainWindow::reset() {
    if (!UiUtil::confirm(this, QStringLiteral(
            "Reset will DELETE all products, customers, sales and stock history.\n\n"
            "The app will restart as if it were freshly installed. A safety copy named "
            "sales.db.pre-reset is kept next to the database.\n\nContinue?")))
        return;

    bool ok = false;
    const QString typed = QInputDialog::getText(this, QStringLiteral("Confirm reset"),
                                                QStringLiteral("Type RESET in capital letters to confirm:"),
                                                QLineEdit::Normal, QString(), &ok);
    if (!ok) return;
    if (typed.trimmed() != QLatin1String("RESET")) {
        UiUtil::showError(this, QStringLiteral("The confirmation text did not match. Nothing was reset."));
        return;
    }

    try {
        Database::resetAll();
    } catch (const DataError& e) {
        UiUtil::showError(this, e.message());
        return;
    }

    UiUtil::showInfo(this, QStringLiteral("Data has been reset. The application will now restart."));
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList());
    QCoreApplication::quit();
}

void MainWindow::openSettings() {
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Settings"));
    dlg.setMinimumWidth(380);

    auto* currency = new QComboBox;
    for (const CurrencyOption& option : Money::currencyOptions())
        currency->addItem(QString::fromUtf8(option.label));
    currency->setCurrentIndex(Money::currencyIndex);

    auto* theme = new QComboBox;
    theme->addItems({QStringLiteral("Light (white)"), QStringLiteral("Dark (black)")});
    theme->setCurrentIndex(AppSettings::darkMode ? 1 : 0);

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("Currency"), currency);
    form->addRow(QStringLiteral("Theme"), theme);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto* layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted) return;

    Money::currencyIndex = currency->currentIndex();
    AppSettings::darkMode = theme->currentIndex() == 1;
    applyTheme();
    AppSettings::save(m_settingsPath);
    refreshAll();
}

void MainWindow::applyTheme() {
    qApp->setPalette(Theme::palette());
    qApp->setStyleSheet(Theme::styleSheet());
}
