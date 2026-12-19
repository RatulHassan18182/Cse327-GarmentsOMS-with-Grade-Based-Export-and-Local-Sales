#include "orders/InvoiceRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value, int places) {
        char text[40];
        snprintf(text, sizeof text, "%.*f", places, value);
        return text;
    }

    const string INVOICE_SQL =
        "SELECT i.invoice_id, i.invoice_no, i.status, i.currency, i.amount, "
        "(SELECT COALESCE(SUM(p.amount), 0) FROM export_payments p WHERE p.invoice_id = i.invoice_id AND p.status = 'Confirmed'), "
        "DATE_FORMAT(i.issued_at, '%Y-%m-%d'), COALESCE(DATE_FORMAT(i.due_date, '%Y-%m-%d'), ''), "
        "po.po_id, po.po_number, s.style_no, inq.style_name, d.garment, d.color_name, d.color_hex, "
        "b.buyer_id, b.name, COALESCE(b.country, ''), COALESCE(b.address, ''), "
        "COALESCE(DATE_FORMAT(sh.ship_date, '%Y-%m-%d'), ''), COALESCE(sh.mode, ''), COALESCE(sh.carrier, ''), "
        "COALESCE(sh.tracking_no, ''), COALESCE(sh.destination, ''), "
        "(SELECT COUNT(*) FROM cartons c JOIN packing_lists pl ON pl.packing_list_id = c.packing_list_id "
        "   WHERE pl.shipment_id = sh.shipment_id), "
        "(SELECT COALESCE(SUM(p.amount), 0) FROM export_payments p WHERE p.invoice_id = i.invoice_id AND p.status = 'Pending') "
        "FROM invoices i "
        "JOIN shipments sh ON sh.shipment_id = i.shipment_id "
        "JOIN purchase_orders po ON po.po_id = sh.po_id "
        "JOIN po_styles s ON s.po_id = po.po_id "
        "JOIN inquiries inq ON inq.inquiry_id = po.inquiry_id "
        "JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id "
        "JOIN buyers b ON b.buyer_id = po.buyer_id "
        "WHERE i.market = 'EXPORT' ";

    Invoice toInvoice(const vector<string>& row) {
        Invoice v;
        v.id           = stoll(row[0]);
        v.invoiceNo    = row[1];
        v.status       = row[2];
        v.currency     = row[3];
        v.amount       = stod(row[4]);
        v.paid         = stod(row[5]);
        v.issuedOn     = row[6];
        v.dueDate      = row[7];
        v.poId         = stoll(row[8]);
        v.poNumber     = row[9];
        v.styleNo      = row[10];
        v.styleName    = row[11];
        v.garment      = row[12];
        v.colorName    = row[13];
        v.colorHex     = row[14];
        v.buyerId      = stoll(row[15]);
        v.buyerName    = row[16];
        v.buyerCountry = row[17];
        v.buyerAddress = row[18];
        v.shipDate     = row[19];
        v.mode         = row[20];
        v.carrier      = row[21];
        v.trackingNo   = row[22];
        v.destination  = row[23];
        v.cartons      = stoll(row[24]);
        v.pending      = stod(row[25]);
        return v;
    }
}

string InvoiceRepository::numberOf(long long id) {
    char text[24];
    snprintf(text, sizeof text, "INV-%04lld", id);
    return text;
}

vector<Invoice> InvoiceRepository::list(long long buyerId) {
    vector<Invoice> list;
    auto rows = buyerId == 0
        ? Database::instance().query(INVOICE_SQL + "ORDER BY i.invoice_id DESC")
        : Database::instance().query(INVOICE_SQL + "AND po.buyer_id = ? ORDER BY i.invoice_id DESC", {to_string(buyerId)});
    for (const auto& row : rows) list.push_back(toInvoice(row));
    return list;
}

namespace {
    void fillDetails(InvoiceRepository& repo, Invoice& invoice) {
        invoice.lines = repo.shippedLines(invoice.poId);
        auto rows = Database::instance().query(
            "SELECT p.export_payment_id, p.amount, p.method, p.bank_ref, COALESCE(p.bank_name, ''), "
            "DATE_FORMAT(p.received_on, '%Y-%m-%d'), COALESCE(p.note, ''), p.status, p.source, u.full_name, "
            "COALESCE(d.full_name, ''), COALESCE(DATE_FORMAT(p.decided_at, '%Y-%m-%d %H:%i'), ''), COALESCE(p.reject_reason, ''), "
            "COALESCE(p.from_account, '') "
            "FROM export_payments p JOIN users u ON u.user_id = p.recorded_by "
            "LEFT JOIN users d ON d.user_id = p.decided_by "
            "WHERE p.invoice_id = ? ORDER BY p.received_on, p.export_payment_id",
            {to_string(invoice.id)});
        for (const auto& row : rows) {
            ExportPayment p;
            p.id = stoll(row[0]);
            p.amount = stod(row[1]);
            p.method = row[2];
            p.bankRef = row[3];
            p.bankName = row[4];
            p.receivedOn = row[5];
            p.note = row[6];
            p.status = row[7];
            p.source = row[8];
            p.recordedBy = row[9];
            p.decidedBy = row[10];
            p.decidedAt = row[11];
            p.rejectReason = row[12];
            p.fromAccount = row[13];
            invoice.payments.push_back(p);
        }
    }
}

optional<Invoice> InvoiceRepository::findById(long long id) {
    auto rows = Database::instance().query(INVOICE_SQL + "AND i.invoice_id = ?", {to_string(id)});
    if (rows.empty()) return nullopt;
    Invoice invoice = toInvoice(rows[0]);
    fillDetails(*this, invoice);
    return invoice;
}

optional<Invoice> InvoiceRepository::findByOrder(long long poId) {
    auto rows = Database::instance().query(INVOICE_SQL + "AND po.po_id = ?", {to_string(poId)});
    if (rows.empty()) return nullopt;
    Invoice invoice = toInvoice(rows[0]);
    fillDetails(*this, invoice);
    return invoice;
}

vector<InvoiceLine> InvoiceRepository::shippedLines(long long poId) {
    vector<InvoiceLine> lines;
    auto rows = Database::instance().query(
        "SELECT pi.size, SUM(ci.quantity), s.unit_price "
        "FROM carton_items ci "
        "JOIN cartons c ON c.carton_id = ci.carton_id "
        "JOIN packing_lists pl ON pl.packing_list_id = c.packing_list_id "
        "JOIN shipments sh ON sh.shipment_id = pl.shipment_id "
        "JOIN po_items pi ON pi.po_item_id = ci.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id "
        "WHERE sh.po_id = ? GROUP BY pi.po_item_id, pi.size, s.unit_price ORDER BY pi.po_item_id",
        {to_string(poId)});
    for (const auto& row : rows) lines.push_back({row[0], stoll(row[1]), stod(row[2])});
    return lines;
}

long long InvoiceRepository::create(long long shipmentId, const string& currency, double amount,
                                    const string& shipDate, int dueDays, long long userId) {
    Database& db = Database::instance();
    // The number comes from the new id, so a unique stand-in goes first
    long long id = db.execute(
        "INSERT INTO invoices (shipment_id, invoice_no, market, currency, amount, status, issued_at, due_date, created_by) "
        "VALUES (?, CONCAT('NEW-', ?), 'EXPORT', ?, ?, 'Issued', ?, DATE_ADD(?, INTERVAL ? DAY), ?)",
        {to_string(shipmentId), to_string(shipmentId), currency, number(amount, 2), shipDate, shipDate,
         to_string(dueDays), to_string(userId)});
    db.execute("UPDATE invoices SET invoice_no = ? WHERE invoice_id = ?", {numberOf(id), to_string(id)});
    return id;
}

string InvoiceRepository::lockStatus(long long id) {
    auto rows = Database::instance().query(
        "SELECT status FROM invoices WHERE invoice_id = ? AND market = 'EXPORT' FOR UPDATE", {to_string(id)});
    return rows.empty() ? "" : rows[0][0];
}

void InvoiceRepository::addPayment(const NewExportPayment& p) {
    Database::instance().execute(
        "INSERT INTO export_payments (invoice_id, amount, method, bank_ref, bank_name, from_account, received_on, note, "
        "status, source, recorded_by) VALUES (?, ?, ?, ?, NULLIF(?, ''), NULLIF(?, ''), ?, NULLIF(?, ''), ?, ?, ?)",
        {to_string(p.invoiceId), number(p.amount, 2), p.method, p.bankRef, p.bankName, p.fromAccount, p.receivedOn,
         p.note, p.status, p.source, to_string(p.userId)});
}

pair<long long, string> InvoiceRepository::lockPayment(long long paymentId) {
    auto rows = Database::instance().query(
        "SELECT invoice_id, status FROM export_payments WHERE export_payment_id = ? FOR UPDATE", {to_string(paymentId)});
    if (rows.empty()) return {0, ""};
    return {stoll(rows[0][0]), rows[0][1]};
}

void InvoiceRepository::decidePayment(long long paymentId, const string& status, long long userId,
                                      const string& reason) {
    Database::instance().execute(
        "UPDATE export_payments SET status = ?, decided_by = ?, decided_at = NOW(), reject_reason = NULLIF(?, '') "
        "WHERE export_payment_id = ?",
        {status, to_string(userId), reason, to_string(paymentId)});
}

void InvoiceRepository::markPaid(long long id) {
    Database::instance().execute("UPDATE invoices SET status = 'Paid' WHERE invoice_id = ?", {to_string(id)});
}
