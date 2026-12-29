#pragma once

#include <QChar>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtGlobal>

// One selectable currency. The symbol is printed before the amount, so include a
// trailing space when the symbol is a word (for example "Rs ").
struct CurrencyOption {
    const char* label;
    QString symbol;
};

// Money is stored as integer minor units (cents). Floating point is used only for charts.
namespace Money {

using Cents = qint64;

// Index into currencyOptions(). Saved in settings.ini. Default: Pakistani Rupee.
inline int currencyIndex = 0;

inline QList<CurrencyOption> currencyOptions() {
    return {
        {"Pakistani Rupee (Rs)", QStringLiteral("Rs ")},
        {"US Dollar ($)", QStringLiteral("$")},
        {"Indian Rupee (INR)", QString(QChar(0x20B9))},
        {"Euro (EUR)", QString(QChar(0x20AC))},
        {"British Pound (GBP)", QString(QChar(0x00A3))},
        {"UAE Dirham (AED)", QStringLiteral("AED ")},
        {"Saudi Riyal (SAR)", QStringLiteral("SAR ")},
    };
}

inline QString currencySymbol() {
    const QList<CurrencyOption> options = currencyOptions();
    return options.at(qBound(0, currencyIndex, static_cast<int>(options.size()) - 1)).symbol;
}

// 1250.5 -> "1,250.50"
inline QString format(Cents amount) {
    const bool negative = amount < 0;
    const qint64 absolute = negative ? -amount : amount;

    const QString whole = QString::number(absolute / 100);
    QString grouped;
    int count = 0;
    for (int i = whole.size() - 1; i >= 0; --i) {
        grouped.prepend(whole.at(i));
        if (++count % 3 == 0 && i > 0) grouped.prepend(QLatin1Char(','));
    }

    return QStringLiteral("%1%2.%3")
        .arg(negative ? QStringLiteral("-") : QString())
        .arg(grouped)
        .arg(absolute % 100, 2, 10, QLatin1Char('0'));
}

inline QString withCurrency(Cents amount) { return currencySymbol() + format(amount); }

inline double toDouble(Cents amount) { return static_cast<double>(amount) / 100.0; }

// Parses "12", "12.5" or "1,250.00" into cents without floating point.
inline bool parse(const QString& text, Cents& out) {
    QString t = text.trimmed();
    t.remove(QLatin1Char(','));
    bool negative = false;
    if (t.startsWith(QLatin1Char('-'))) {
        negative = true;
        t.remove(0, 1);
    }
    if (t.isEmpty()) return false;

    const QStringList parts = t.split(QLatin1Char('.'));
    if (parts.size() > 2) return false;

    bool ok = false;
    const QString wholeText = parts[0].isEmpty() ? QStringLiteral("0") : parts[0];
    const qint64 whole = wholeText.toLongLong(&ok);
    if (!ok || whole < 0) return false;

    qint64 fraction = 0;
    if (parts.size() == 2) {
        QString frac = parts[1];
        if (frac.size() > 2) return false;
        while (frac.size() < 2) frac.append(QLatin1Char('0'));
        fraction = frac.toLongLong(&ok);
        if (!ok || fraction < 0) return false;
    }

    out = whole * 100 + fraction;
    if (negative) out = -out;
    return true;
}

}  // namespace Money
