#include "services/ProductService.h"

#include "core/Database.h"
#include "services/InventoryService.h"

#include <QVariant>

namespace {

const QString kProductSelect = QStringLiteral(
    "SELECT p.id, p.product_code, p.name, COALESCE(p.category_id, 0), "
    "COALESCE(c.name, 'Uncategorized'), p.purchase_price_cents, p.selling_price_cents, "
    "p.quantity, p.min_stock "
    "FROM products p LEFT JOIN categories c ON c.id = p.category_id");

QList<Product> queryProducts(const QString& tail, const QVariantList& binds) {
    QSqlQuery q = Db::prepare(kProductSelect + tail);
    for (const QVariant& v : binds) q.addBindValue(v);
    Db::run(q);

    QList<Product> out;
    while (q.next()) {
        Product p;
        p.id = q.value(0).toLongLong();
        p.code = q.value(1).toString();
        p.name = q.value(2).toString();
        p.categoryId = q.value(3).toLongLong();
        p.categoryName = q.value(4).toString();
        p.purchasePrice = q.value(5).toLongLong();
        p.sellingPrice = q.value(6).toLongLong();
        p.quantity = q.value(7).toInt();
        p.minStock = q.value(8).toInt();
        out.append(p);
    }
    return out;
}

void validate(const Product& p) {
    const QString code = p.code.trimmed();
    if (code.isEmpty()) throw DataError(QStringLiteral("Product code is required."));
    if (code.size() > 32) throw DataError(QStringLiteral("Product code must be 32 characters or fewer."));
    if (p.name.trimmed().isEmpty()) throw DataError(QStringLiteral("Product name is required."));
    if (p.purchasePrice < 0 || p.sellingPrice < 0)
        throw DataError(QStringLiteral("Prices cannot be negative."));
    if (p.minStock < 0) throw DataError(QStringLiteral("Minimum stock cannot be negative."));

    if (Db::scalar("SELECT COUNT(*) FROM products WHERE product_code = ? AND id <> ?", {code, p.id}) > 0)
        throw DataError(QStringLiteral("Product code \"%1\" is already in use.").arg(code));
}

}  // namespace

QList<Category> ProductService::categories() {
    QSqlQuery q = Db::prepare("SELECT id, name FROM categories ORDER BY name COLLATE NOCASE");
    Db::run(q);
    QList<Category> out;
    while (q.next()) {
        Category c;
        c.id = q.value(0).toLongLong();
        c.name = q.value(1).toString();
        out.append(c);
    }
    return out;
}

qint64 ProductService::addCategory(const QString& name) {
    const QString clean = name.trimmed();
    if (clean.isEmpty()) throw DataError(QStringLiteral("Category name is required."));
    if (Db::scalar("SELECT COUNT(*) FROM categories WHERE name = ?", {clean}) > 0)
        throw DataError(QStringLiteral("That category already exists."));

    QSqlQuery q = Db::prepare("INSERT INTO categories (name) VALUES (?)");
    q.addBindValue(clean);
    Db::run(q);
    return q.lastInsertId().toLongLong();
}

QList<Product> ProductService::list(const QString& search, qint64 categoryId, bool lowStockOnly) {
    QStringList where;
    QVariantList binds;

    const QString term = search.trimmed();
    if (!term.isEmpty()) {
        const QString like = QStringLiteral("%") + term + QStringLiteral("%");
        where << QStringLiteral("(p.product_code LIKE ? OR p.name LIKE ?)");
        binds << like << like;
    }
    if (categoryId > 0) {
        where << QStringLiteral("p.category_id = ?");
        binds << categoryId;
    }
    if (lowStockOnly) where << QStringLiteral("p.quantity <= p.min_stock");

    QString tail;
    if (!where.isEmpty()) tail = QStringLiteral(" WHERE ") + where.join(QStringLiteral(" AND "));
    tail += QStringLiteral(" ORDER BY p.name COLLATE NOCASE");
    return queryProducts(tail, binds);
}

Product ProductService::get(qint64 id) {
    const QList<Product> rows = queryProducts(QStringLiteral(" WHERE p.id = ?"), {id});
    if (rows.isEmpty()) throw DataError(QStringLiteral("Product not found."));
    return rows.first();
}

qint64 ProductService::create(const Product& product, int openingStock) {
    validate(product);
    if (openingStock < 0) throw DataError(QStringLiteral("Opening stock cannot be negative."));

    Transaction tx;
    QSqlQuery q = Db::prepare(
        "INSERT INTO products (product_code, name, category_id, purchase_price_cents, "
        "selling_price_cents, quantity, min_stock) VALUES (?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(product.code.trimmed());
    q.addBindValue(product.name.trimmed());
    q.addBindValue(product.categoryId > 0 ? QVariant(product.categoryId) : QVariant());
    q.addBindValue(product.purchasePrice);
    q.addBindValue(product.sellingPrice);
    q.addBindValue(openingStock);
    q.addBindValue(product.minStock);
    Db::run(q);

    const qint64 id = q.lastInsertId().toLongLong();
    if (openingStock > 0)
        InventoryService::recordMovement(id, openingStock, openingStock, QStringLiteral("Opening stock"), QString());
    tx.commit();
    return id;
}

void ProductService::update(const Product& product) {
    if (product.id <= 0) throw DataError(QStringLiteral("Invalid product."));
    validate(product);

    Transaction tx;
    QSqlQuery q = Db::prepare(
        "UPDATE products SET product_code = ?, name = ?, category_id = ?, purchase_price_cents = ?, "
        "selling_price_cents = ?, min_stock = ?, updated_at = datetime('now','localtime') WHERE id = ?");
    q.addBindValue(product.code.trimmed());
    q.addBindValue(product.name.trimmed());
    q.addBindValue(product.categoryId > 0 ? QVariant(product.categoryId) : QVariant());
    q.addBindValue(product.purchasePrice);
    q.addBindValue(product.sellingPrice);
    q.addBindValue(product.minStock);
    q.addBindValue(product.id);
    Db::run(q);
    if (q.numRowsAffected() != 1) throw DataError(QStringLiteral("This product no longer exists."));
    tx.commit();
}

void ProductService::remove(qint64 id) {
    Transaction tx;
    if (Db::scalar("SELECT COUNT(*) FROM sale_items WHERE product_id = ?", {id}) > 0)
        throw DataError(QStringLiteral(
            "This product appears on past invoices, so it cannot be deleted. "
            "Its sales history must be kept for accurate reports."));

    QSqlQuery history = Db::prepare("DELETE FROM inventory_transactions WHERE product_id = ?");
    history.addBindValue(id);
    Db::run(history);

    QSqlQuery q = Db::prepare("DELETE FROM products WHERE id = ?");
    q.addBindValue(id);
    Db::run(q);
    if (q.numRowsAffected() != 1) throw DataError(QStringLiteral("This product no longer exists."));
    tx.commit();
}

qint64 ProductService::countProducts() {
    return Db::scalar("SELECT COUNT(*) FROM products");
}

qint64 ProductService::countLowStock() {
    return Db::scalar("SELECT COUNT(*) FROM products WHERE quantity <= min_stock");
}

Money::Cents ProductService::inventoryValueAtCost() {
    return Db::scalar("SELECT COALESCE(SUM(quantity * purchase_price_cents), 0) FROM products");
}
