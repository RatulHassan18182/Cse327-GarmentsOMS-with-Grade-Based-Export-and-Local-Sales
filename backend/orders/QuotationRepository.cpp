#include "orders/QuotationRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string decimal(double value) {
        char text[32];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }
}

long long QuotationRepository::createCostSheet(long long inquiryId, const CostSheet& cost) {
    return Database::instance().execute(
        "INSERT INTO cost_sheets (inquiry_id, fabric_cost, trims_cost, cm_cost, overhead, margin_pct) "
        "VALUES (?, ?, ?, ?, ?, ?)",
        {to_string(inquiryId), decimal(cost.fabricCost), decimal(cost.trimsCost),
         decimal(cost.cmCost), decimal(cost.overhead), decimal(cost.marginPct)});
}

double QuotationRepository::quotedPriceOf(long long costId) {
    auto rows = Database::instance().query(
        "SELECT quoted_price FROM cost_sheets WHERE cost_id = ?", {to_string(costId)});
    return rows.empty() ? 0 : stod(rows[0][0]);
}

long long QuotationRepository::createQuotation(long long inquiryId, long long costId, double price,
                                               int validHours) {
    return Database::instance().execute(
        "INSERT INTO quotations (inquiry_id, cost_id, price, valid_until, status) "
        "VALUES (?, ?, ?, NOW() + INTERVAL " + to_string(validHours) + " HOUR, 'Sent')",
        {to_string(inquiryId), to_string(costId), decimal(price)});
}

string QuotationRepository::validUntilOf(long long quotationId) {
    auto rows = Database::instance().query(
        "SELECT COALESCE(DATE_FORMAT(valid_until, '%Y-%m-%d %H:%i'), '') FROM quotations WHERE quotation_id = ?",
        {to_string(quotationId)});
    return rows.empty() ? "" : rows[0][0];
}

optional<Quotation> QuotationRepository::latestFor(long long inquiryId) {
    auto rows = Database::instance().query(
        "SELECT q.quotation_id, q.price, COALESCE(DATE_FORMAT(q.valid_until, '%Y-%m-%d %H:%i'), ''), "
        "IF(q.status = 'Sent' AND q.valid_until < NOW(), 'Expired', q.status), "
        "DATE_FORMAT(q.created_at, '%Y-%m-%d %H:%i'), "
        "COALESCE(c.fabric_cost, 0), COALESCE(c.trims_cost, 0), COALESCE(c.cm_cost, 0), "
        "COALESCE(c.overhead, 0), COALESCE(c.margin_pct, 0) "
        "FROM quotations q LEFT JOIN cost_sheets c ON c.cost_id = q.cost_id "
        "WHERE q.inquiry_id = ? ORDER BY q.quotation_id DESC LIMIT 1",
        {to_string(inquiryId)});
    if (rows.empty()) return nullopt;

    const auto& row = rows[0];
    Quotation quote;
    quote.id              = stoll(row[0]);
    quote.price           = stod(row[1]);
    quote.validUntil      = row[2];
    quote.status          = row[3];
    quote.createdAt       = row[4];
    quote.cost.fabricCost = stod(row[5]);
    quote.cost.trimsCost  = stod(row[6]);
    quote.cost.cmCost     = stod(row[7]);
    quote.cost.overhead   = stod(row[8]);
    quote.cost.marginPct  = stod(row[9]);
    return quote;
}

namespace {
    // A "Sent" quotation whose 24 hours have passed is shown as "Expired"
    const string BUYER_QUOTE_SQL =
        "SELECT q.quotation_id, q.inquiry_id, i.style_name, d.garment, d.color_name, d.color_hex, i.quantity, "
        "q.price, COALESCE(DATE_FORMAT(q.valid_until, '%Y-%m-%d %H:%i'), ''), "
        "IF(q.status = 'Sent' AND q.valid_until < NOW(), 'Expired', q.status), "
        "DATE_FORMAT(q.created_at, '%Y-%m-%d %H:%i'), COALESCE(i.target_price, ''), d.est_unit_price, "
        "i.status, COALESCE(po.po_number, '') "
        "FROM quotations q "
        "JOIN inquiries i ON i.inquiry_id = q.inquiry_id "
        "JOIN inquiry_designs d ON d.inquiry_id = q.inquiry_id "
        "LEFT JOIN purchase_orders po ON po.quotation_id = q.quotation_id ";

    BuyerQuote toBuyerQuote(const vector<string>& row) {
        BuyerQuote quote;
        quote.id            = stoll(row[0]);
        quote.inquiryId     = stoll(row[1]);
        quote.styleName     = row[2];
        quote.garment       = row[3];
        quote.colorName     = row[4];
        quote.colorHex      = row[5];
        quote.quantity      = stoll(row[6]);
        quote.price         = stod(row[7]);
        quote.validUntil    = row[8];
        quote.status        = row[9];
        quote.createdAt     = row[10];
        quote.targetPrice   = row[11];
        quote.estUnitPrice  = stod(row[12]);
        quote.inquiryStatus = row[13];
        quote.poNumber      = row[14];
        return quote;
    }
}

vector<BuyerQuote> QuotationRepository::listForBuyer(long long buyerId) {
    vector<BuyerQuote> list;
    auto rows = Database::instance().query(
        BUYER_QUOTE_SQL + "WHERE i.buyer_id = ? ORDER BY q.quotation_id DESC", {to_string(buyerId)});
    for (const auto& row : rows) list.push_back(toBuyerQuote(row));
    return list;
}

optional<BuyerQuote> QuotationRepository::findForBuyer(long long buyerId, long long quotationId) {
    auto rows = Database::instance().query(
        BUYER_QUOTE_SQL + "WHERE i.buyer_id = ? AND q.quotation_id = ?",
        {to_string(buyerId), to_string(quotationId)});
    if (rows.empty()) return nullopt;
    return toBuyerQuote(rows[0]);
}

void QuotationRepository::updateStatus(long long quotationId, const string& status) {
    Database::instance().execute("UPDATE quotations SET status = ? WHERE quotation_id = ?",
                                 {status, to_string(quotationId)});
}
