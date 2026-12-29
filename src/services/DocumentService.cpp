#include "services/DocumentService.h"

#include "core/Database.h"
#include "core/Money.h"

#include <QDate>
#include <QDialog>
#include <QFileInfo>
#include <QPageSize>
#include <QPrintDialog>
#include <QPrinter>
#include <QTextDocument>

namespace {

QString documentStyle() {
    return QString::fromUtf8(R"CSS(
        body { font-family: Arial, Helvetica, sans-serif; color: #1f2937; font-size: 10pt; }
        h1 { color: #1e3a8a; font-size: 18pt; margin-bottom: 2px; }
        h3 { color: #1e3a8a; margin-top: 18px; margin-bottom: 6px; }
        .muted { color: #6b7280; }
        th { background-color: #1e3a8a; color: #ffffff; padding: 6px; text-align: left; }
        td { padding: 6px; border-bottom: 1px solid #e5e7eb; }
    )CSS");
}

}  // namespace

QString DocumentService::invoiceHtml(const SaleDetail& sale) {
    QString rows;
    int lineNo = 1;
    for (const SaleItem& item : sale.items) {
        rows += QString::fromUtf8(R"HTML(<tr><td>%1</td><td>%2</td><td align="right">%3</td>)HTML"
                                  R"HTML(<td align="right">%4</td><td align="right">%5</td></tr>)HTML")
                    .arg(lineNo++)
                    .arg(item.productName.toHtmlEscaped())
                    .arg(item.quantity)
                    .arg(Money::withCurrency(item.unitPrice))
                    .arg(Money::withCurrency(item.lineTotal));
    }

    const SaleSummaryRow& h = sale.header;
    const QString date = QDate::fromString(h.saleDate, Qt::ISODate).toString(QStringLiteral("dd MMM yyyy"));
    const QString customer = h.customerName.toHtmlEscaped();
    const QString phone = sale.customerPhone.toHtmlEscaped();
    const QString address = sale.customerAddress.toHtmlEscaped();

    return QString::fromUtf8(R"HTML(<html><head><meta charset="utf-8"><style>%1</style></head><body>
<table width="100%" cellspacing="0"><tr>
<td><h1>%2</h1><span class="muted">Sales invoice</span></td>
<td align="right"><b>Invoice:</b> %3<br><span class="muted">Date: %4</span></td>
</tr></table>
<p><b>Bill to</b><br>%5<br>%6<br>%7</p>
<table width="100%" cellspacing="0">
<tr><th>#</th><th>Product</th><th align="right">Qty</th><th align="right">Unit price</th><th align="right">Amount</th></tr>
%8
</table>
<table width="45%" align="right" cellspacing="0">
<tr><td>Subtotal</td><td align="right">%9</td></tr>
<tr><td>Discount</td><td align="right">%10</td></tr>
<tr><td><b>Total</b></td><td align="right"><b>%11</b></td></tr>
</table>
<p class="muted">Thank you for your business.</p>
</body></html>)HTML")
        .arg(documentStyle())
        .arg(kBusinessName.toHtmlEscaped())
        .arg(h.invoiceNo.toHtmlEscaped())
        .arg(date)
        .arg(customer)
        .arg(phone)
        .arg(address)
        .arg(rows)
        .arg(Money::withCurrency(h.subtotal))
        .arg(Money::withCurrency(h.discount))
        .arg(Money::withCurrency(h.total));
}

QString DocumentService::reportHtml(const QString& title, const QString& period, const SalesTotals& t,
                                    const QList<ProductSalesRow>& products,
                                    const QList<CustomerSalesRow>& customers) {
    QString productRows;
    for (const ProductSalesRow& r : products) {
        productRows += QString::fromUtf8(R"HTML(<tr><td>%1</td><td>%2</td><td align="right">%3</td>)HTML"
                                         R"HTML(<td align="right">%4</td><td align="right">%5</td>)HTML"
                                         R"HTML(<td align="right">%6</td></tr>)HTML")
                           .arg(r.code.toHtmlEscaped())
                           .arg(r.name.toHtmlEscaped())
                           .arg(r.quantity)
                           .arg(Money::withCurrency(r.revenue))
                           .arg(Money::withCurrency(r.cogs))
                           .arg(Money::withCurrency(r.grossProfit()));
    }

    QString customerRows;
    for (const CustomerSalesRow& r : customers) {
        customerRows += QString::fromUtf8(R"HTML(<tr><td>%1</td><td align="right">%2</td>)HTML"
                                          R"HTML(<td align="right">%3</td></tr>)HTML")
                            .arg(r.name.toHtmlEscaped())
                            .arg(r.purchases)
                            .arg(Money::withCurrency(r.total));
    }

    return QString::fromUtf8(R"HTML(<html><head><meta charset="utf-8"><style>%1</style></head><body>
<h1>%2</h1>
<p class="muted">%3 &nbsp;|&nbsp; %4</p>
<h3>Summary</h3>
<table width="100%" cellspacing="0">
<tr><td>Sales transactions</td><td align="right">%5</td></tr>
<tr><td>Gross revenue (before discounts)</td><td align="right">%6</td></tr>
<tr><td>Discounts</td><td align="right">%7</td></tr>
<tr><td>Net revenue</td><td align="right">%8</td></tr>
<tr><td>Cost of goods sold</td><td align="right">%9</td></tr>
<tr><td><b>Gross profit (net revenue minus COGS)</b></td><td align="right"><b>%10</b></td></tr>
</table>
<p class="muted">Net profit is not calculated because operating expenses are not recorded in this system.</p>
<h3>Best-selling products</h3>
<table width="100%" cellspacing="0">
<tr><th>Code</th><th>Product</th><th align="right">Qty</th><th align="right">Revenue</th><th align="right">COGS</th><th align="right">Gross profit</th></tr>
%11
</table>
<h3>Sales by customer</h3>
<table width="100%" cellspacing="0">
<tr><th>Customer</th><th align="right">Purchases</th><th align="right">Total</th></tr>
%12
</table>
</body></html>)HTML")
        .arg(documentStyle())
        .arg(title.toHtmlEscaped())
        .arg(period.toHtmlEscaped())
        .arg(kBusinessName.toHtmlEscaped())
        .arg(t.salesCount)
        .arg(Money::withCurrency(t.grossRevenue))
        .arg(Money::withCurrency(t.discounts))
        .arg(Money::withCurrency(t.netRevenue))
        .arg(Money::withCurrency(t.costOfGoodsSold))
        .arg(Money::withCurrency(t.grossProfit()))
        .arg(productRows)
        .arg(customerRows);
}

void DocumentService::savePdf(const QString& html, const QString& path) {
    QTextDocument doc;
    doc.setHtml(html);

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageSize(QPageSize(QPageSize::A4));
    doc.print(&printer);

    if (!QFileInfo::exists(path))
        throw DataError(QStringLiteral("The PDF could not be created. Check that the file is not open "
                                       "in another program and that the folder is writable."));
}

void DocumentService::printHtml(const QString& html, QWidget* parent) {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer, parent);
    if (dialog.exec() != QDialog::Accepted) return;

    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&printer);
}
