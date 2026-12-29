#pragma once

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QVariantList>
#include <stdexcept>

// Errors raised by the data layer. The UI shows message() to the user.
class DataError : public std::runtime_error {
public:
    explicit DataError(const QString& message)
        : std::runtime_error(message.toStdString()), m_message(message) {}
    QString message() const { return m_message; }

private:
    QString m_message;
};

class Database {
public:
    static constexpr const char* kConnectionName = "sms_main";

    static void open(const QString& filePath);  // creates file and schema if needed
    static void close();
    static bool isOpen();
    static QSqlDatabase connection();
    static QString filePath();
    static void backupTo(const QString& destinationPath);
    static void restoreFrom(const QString& backupPath);
    static void resetAll();

private:
    static void applySchema();
    static QString s_filePath;
};

// Prepared-statement helpers. Every SQL statement in the application goes through these.
namespace Db {
QSqlQuery prepare(const QString& sql);
void run(QSqlQuery& query);
qint64 scalar(const QString& sql, const QVariantList& binds = {});
}

// All-or-nothing write scope. Rolls back unless commit() is called.
class Transaction {
public:
    Transaction();
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    void commit();

private:
    QSqlDatabase m_db;
    bool m_finished = false;
};
