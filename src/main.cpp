#include <QApplication>
#include <QDir>
#include <QHash>
#include <QMessageBox>
#include <QStandardPaths>

#include "core/AppSettings.h"
#include "core/Database.h"
#include "services/CustomerService.h"
#include "services/ProductService.h"
#include "services/SalesService.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

namespace {

// Loads demo records into an empty database. Run with: SalesManagementSystem --sample-data
void loadSampleData() {
    if (!ProductService::list().isEmpty()) return;

    ProductService::addCategory(QStringLiteral("Beverages"));
    ProductService::addCategory(QStringLiteral("Groceries"));
    ProductService::addCategory(QStringLiteral("Stationery"));

    qint64 beverages = 0, groceries = 0, stationery = 0;
    for (const Category& c : ProductService::categories()) {
        if (c.name == QLatin1String("Beverages")) beverages = c.id;
        if (c.name == QLatin1String("Groceries")) groceries = c.id;
        if (c.name == QLatin1String("Stationery")) stationery = c.id;
    }

    struct Seed {
        const char* code;
        const char* name;
        qint64 category;
        Money::Cents cost;
        Money::Cents price;
        int stock;
        int minStock;
    };
    const Seed seeds[] = {
        {"BEV-001", "Mineral water 1 L", beverages, 60, 100, 120, 20},
        {"BEV-002", "Orange juice 1 L", beverages, 180, 250, 40, 10},
        {"GRO-001", "Basmati rice 5 kg", groceries, 1200, 1550, 25, 5},
        {"GRO-002", "Cooking oil 1 L", groceries, 450, 580, 8, 10},   // deliberately low stock
        {"GRO-003", "Sugar 1 kg", groceries, 140, 180, 60, 15},
        {"STA-001", "Ballpoint pens (box of 10)", stationery, 250, 350, 30, 8},
        {"STA-002", "A4 notebook", stationery, 90, 140, 4, 10},        // deliberately low stock
    };

    QHash<QString, qint64> ids;
    for (const Seed& s : seeds) {
        Product p;
        p.code = QString::fromUtf8(s.code);
        p.name = QString::fromUtf8(s.name);
        p.categoryId = s.category;
        p.purchasePrice = s.cost;
        p.sellingPrice = s.price;
        p.minStock = s.minStock;
        ids.insert(p.code, ProductService::create(p, s.stock));
    }

    Customer acme;
    acme.name = QStringLiteral("Acme Retail");
    acme.phone = QStringLiteral("555-0100");
    acme.email = QStringLiteral("orders@acme.example");
    acme.address = QStringLiteral("12 Market Street");
    const qint64 acmeId = CustomerService::create(acme);

    Customer jane;
    jane.name = QStringLiteral("Jane Doe");
    jane.phone = QStringLiteral("555-0142");
    jane.email = QStringLiteral("jane@example.com");
    const qint64 janeId = CustomerService::create(jane);

    auto line = [&ids](const char* code, int qty) {
        CartLine l;
        l.productId = ids.value(QString::fromUtf8(code));
        l.quantity = qty;
        return l;
    };

    SalesService::checkout(QStringLiteral("sample-sale-1"), acmeId, 500,
                           {line("GRO-001", 4), line("BEV-001", 24)});
    SalesService::checkout(QStringLiteral("sample-sale-2"), janeId, 0,
                           {line("BEV-002", 2), line("STA-001", 3)});
    SalesService::checkout(QStringLiteral("sample-sale-3"), 0, 0,
                           {line("GRO-003", 5)});
}

}  // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SalesManagementSystem"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    const QString dbPath = QDir(dataDir).filePath(QStringLiteral("sales.db"));

    AppSettings::load(QDir(dataDir).filePath(QStringLiteral("settings.ini")));
    app.setPalette(Theme::palette());
    app.setStyleSheet(Theme::styleSheet());

    try {
        Database::open(dbPath);
        if (app.arguments().contains(QStringLiteral("--sample-data"))) loadSampleData();
    } catch (const DataError& e) {
        QMessageBox::critical(nullptr, QStringLiteral("Startup error"), e.message());
        return 1;
    }

    MainWindow window(dbPath);
    window.show();
    const int result = app.exec();
    Database::close();
    return result;
}
