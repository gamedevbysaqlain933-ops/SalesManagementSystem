#include "core/Database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>

QString Database::s_filePath;

namespace {

const char* const kSchema[] = {
    "PRAGMA foreign_keys = ON",

    R"SQL(CREATE TABLE IF NOT EXISTS categories (
        id   INTEGER PRIMARY KEY AUTOINCREMENT,
        name TEXT NOT NULL UNIQUE COLLATE NOCASE CHECK (length(trim(name)) > 0)
    ))SQL",

    R"SQL(CREATE TABLE IF NOT EXISTS products (
        id                   INTEGER PRIMARY KEY AUTOINCREMENT,
        product_code         TEXT    NOT NULL UNIQUE COLLATE NOCASE CHECK (length(trim(product_code)) > 0),
        name                 TEXT    NOT NULL CHECK (length(trim(name)) > 0),
        category_id          INTEGER REFERENCES categories(id) ON DELETE SET NULL,
        purchase_price_cents INTEGER NOT NULL CHECK (purchase_price_cents >= 0),
        selling_price_cents  INTEGER NOT NULL CHECK (selling_price_cents >= 0),
        quantity             INTEGER NOT NULL DEFAULT 0 CHECK (quantity >= 0),
        min_stock            INTEGER NOT NULL DEFAULT 0 CHECK (min_stock >= 0),
        created_at           TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
        updated_at           TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
    ))SQL",

    R"SQL(CREATE TABLE IF NOT EXISTS customers (
        id         INTEGER PRIMARY KEY AUTOINCREMENT,
        name       TEXT NOT NULL CHECK (length(trim(name)) > 0),
        phone      TEXT NOT NULL DEFAULT '',
        email      TEXT NOT NULL DEFAULT '',
        address    TEXT NOT NULL DEFAULT '',
        created_at TEXT NOT NULL DEFAULT (datetime('now','localtime'))
    ))SQL",

    R"SQL(CREATE TABLE IF NOT EXISTS sales (
        id             INTEGER PRIMARY KEY AUTOINCREMENT,
        invoice_no     TEXT    NOT NULL UNIQUE,
        client_token   TEXT    NOT NULL UNIQUE,
        customer_id    INTEGER REFERENCES customers(id) ON DELETE RESTRICT,
        sale_date      TEXT    NOT NULL,
        subtotal_cents INTEGER NOT NULL CHECK (subtotal_cents >= 0),
        discount_cents INTEGER NOT NULL DEFAULT 0 CHECK (discount_cents >= 0),
        total_cents    INTEGER NOT NULL CHECK (total_cents >= 0),
        created_at     TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
        CHECK (discount_cents <= subtotal_cents AND total_cents = subtotal_cents - discount_cents)
    ))SQL",

    R"SQL(CREATE TABLE IF NOT EXISTS sale_items (
        id               INTEGER PRIMARY KEY AUTOINCREMENT,
        sale_id          INTEGER NOT NULL REFERENCES sales(id) ON DELETE CASCADE,
        product_id       INTEGER NOT NULL REFERENCES products(id) ON DELETE RESTRICT,
        product_name     TEXT    NOT NULL,
        quantity         INTEGER NOT NULL CHECK (quantity > 0),
        unit_price_cents INTEGER NOT NULL CHECK (unit_price_cents >= 0),
        unit_cost_cents  INTEGER NOT NULL CHECK (unit_cost_cents >= 0),
        line_total_cents INTEGER NOT NULL CHECK (line_total_cents = quantity * unit_price_cents)
    ))SQL",

    R"SQL(CREATE TABLE IF NOT EXISTS inventory_transactions (
        id            INTEGER PRIMARY KEY AUTOINCREMENT,
        product_id    INTEGER NOT NULL REFERENCES products(id) ON DELETE RESTRICT,
        change_qty    INTEGER NOT NULL CHECK (change_qty <> 0),
        balance_after INTEGER NOT NULL CHECK (balance_after >= 0),
        reason        TEXT    NOT NULL,
        reference     TEXT    NOT NULL DEFAULT '',
        created_at    TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
    ))SQL",

    "CREATE INDEX IF NOT EXISTS idx_products_category ON products(category_id)",
    "CREATE INDEX IF NOT EXISTS idx_sales_date ON sales(sale_date)",
    "CREATE INDEX IF NOT EXISTS idx_sales_customer ON sales(customer_id)",
    "CREATE INDEX IF NOT EXISTS idx_sale_items_sale ON sale_items(sale_id)",
    "CREATE INDEX IF NOT EXISTS idx_sale_items_product ON sale_items(product_id)",
    "CREATE INDEX IF NOT EXISTS idx_inventory_product ON inventory_transactions(product_id)",
    "INSERT OR IGNORE INTO categories (name) VALUES ('General')",
};

bool isValidBackup(const QString& path) {
    const QString checkName = QStringLiteral("sms_backup_check");
    bool valid = false;
    {
        QSqlDatabase check = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), checkName);
        check.setDatabaseName(path);
        if (check.open()) {
            QSqlQuery q(check);
            valid = q.exec("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN "
                           "('categories','products','customers','sales','sale_items','inventory_transactions')")
                    && q.next() && q.value(0).toInt() == 6;
        }
        check.close();
    }
    QSqlDatabase::removeDatabase(checkName);
    return valid;
}

}  // namespace

void Database::open(const QString& filePath) {
    close();
    QDir().mkpath(QFileInfo(filePath).absolutePath());

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kConnectionName);
    db.setDatabaseName(filePath);
    if (!db.open())
        throw DataError(QStringLiteral("Cannot open database: %1").arg(db.lastError().text()));

    s_filePath = filePath;
    applySchema();
}

void Database::close() {
    if (!QSqlDatabase::contains(kConnectionName)) return;
    {
        QSqlDatabase db = QSqlDatabase::database(kConnectionName, false);
        if (db.isOpen()) db.close();
    }
    QSqlDatabase::removeDatabase(kConnectionName);
    s_filePath.clear();
}

bool Database::isOpen() {
    return QSqlDatabase::contains(kConnectionName)
           && QSqlDatabase::database(kConnectionName, false).isOpen();
}

QSqlDatabase Database::connection() {
    if (!isOpen()) throw DataError(QStringLiteral("The database is not open."));
    return QSqlDatabase::database(kConnectionName, false);
}

QString Database::filePath() { return s_filePath; }

void Database::applySchema() {
    for (const char* sql : kSchema) {
        QSqlQuery q(connection());
        if (!q.exec(QString::fromUtf8(sql)))
            throw DataError(QStringLiteral("Schema setup failed: %1").arg(q.lastError().text()));
    }
}

void Database::backupTo(const QString& destinationPath) {
    if (!isOpen()) throw DataError(QStringLiteral("No database is open."));
    // Every write is committed in its own Transaction, so the file on disk is consistent here.
    if (QFileInfo::exists(destinationPath) && !QFile::remove(destinationPath))
        throw DataError(QStringLiteral("Cannot overwrite the backup file. Is it open in another program?"));
    if (!QFile::copy(s_filePath, destinationPath))
        throw DataError(QStringLiteral("Backup failed. Check that the destination folder is writable."));
}

void Database::restoreFrom(const QString& backupPath) {
    const QString target = s_filePath;
    if (target.isEmpty()) throw DataError(QStringLiteral("No active database to restore into."));
    if (!QFileInfo::exists(backupPath))
        throw DataError(QStringLiteral("The selected backup file does not exist."));
    if (!isValidBackup(backupPath))
        throw DataError(QStringLiteral("The selected file is not a valid backup of this application."));

    // Keep a safety copy of the current data before replacing it.
    const QString safetyCopy = target + QStringLiteral(".pre-restore");
    close();
    QFile::remove(safetyCopy);
    QFile::copy(target, safetyCopy);

    const bool replaced = QFile::remove(target) && QFile::copy(backupPath, target);
    if (!replaced) {
        QFile::remove(target);
        QFile::copy(safetyCopy, target);
        open(target);
        throw DataError(QStringLiteral("Restore failed. Your previous data was kept."));
    }
    open(target);
}

void Database::resetAll() {
    const QString target = s_filePath;
    if (target.isEmpty()) throw DataError(QStringLiteral("No active database to reset."));

    // Keep a safety copy first. If it cannot be made, nothing is deleted.
    const QString safetyCopy = target + QStringLiteral(".pre-reset");
    close();
    QFile::remove(safetyCopy);
    if (!QFile::copy(target, safetyCopy)) {
        open(target);
        throw DataError(QStringLiteral("Could not create a safety copy, so nothing was reset."));
    }
    if (!QFile::remove(target)) {
        open(target);
        throw DataError(QStringLiteral(
            "Could not delete the database file. Close other programs using it and try again."));
    }
    open(target);  // recreates an empty database with the schema and default category
}

QSqlQuery Db::prepare(const QString& sql) {
    QSqlQuery q(Database::connection());
    if (!q.prepare(sql)) throw DataError(QStringLiteral("SQL error: %1").arg(q.lastError().text()));
    return q;
}

void Db::run(QSqlQuery& query) {
    if (!query.exec()) throw DataError(query.lastError().text());
}

qint64 Db::scalar(const QString& sql, const QVariantList& binds) {
    QSqlQuery q = prepare(sql);
    for (const QVariant& v : binds) q.addBindValue(v);
    run(q);
    return q.next() ? q.value(0).toLongLong() : 0;
}

Transaction::Transaction() : m_db(Database::connection()) {
    if (!m_db.transaction())
        throw DataError(QStringLiteral("Could not start a database transaction: %1").arg(m_db.lastError().text()));
}

Transaction::~Transaction() {
    if (!m_finished) m_db.rollback();
}

void Transaction::commit() {
    m_finished = true;
    if (!m_db.commit()) {
        m_db.rollback();
        throw DataError(QStringLiteral("Could not save changes: %1").arg(m_db.lastError().text()));
    }
}
