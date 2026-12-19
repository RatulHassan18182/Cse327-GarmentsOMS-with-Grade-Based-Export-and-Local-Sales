#include "orders/InquiryRepository.h"

#include <cstdio>
#include <map>

#include "core/Database.h"

using namespace std;

namespace {
    string decimal(double value) {
        char text[32];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }
}

long long InquiryRepository::create(const NewInquiry& inquiry) {
    Database& db = Database::instance();
    const DesignChoice& design = inquiry.design;

    long long inquiryId = db.execute(
        "INSERT INTO inquiries (buyer_id, created_by, style_name, quantity, target_price) "
        "VALUES (?, ?, ?, ?, NULLIF(?, ''))",
        {to_string(inquiry.buyerId), to_string(inquiry.createdBy), inquiry.styleName,
         to_string(inquiry.price.quantity), inquiry.targetPrice});
    string id = to_string(inquiryId);

    db.execute(
        "INSERT INTO inquiry_designs (inquiry_id, garment, fabric, color_name, color_hex, print_method, "
        "est_unit_price, est_total, wanted_delivery, design_file, design_file_name) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, NULLIF(?, ''), NULLIF(?, ''), NULLIF(?, ''))",
        {id, design.garment, design.fabric, design.colorName, design.colorHex, design.printMethod,
         decimal(inquiry.price.unitPrice), decimal(inquiry.price.total), design.wantedDelivery,
         design.designFile, design.designFileName});

    for (const PrintChoice& print : design.prints) {
        db.execute(
            "INSERT INTO inquiry_prints (inquiry_id, position, kind, print_text, logo) "
            "VALUES (?, ?, ?, NULLIF(?, ''), NULLIF(?, ''))",
            {id, print.position, print.kind, print.text, print.logo});
    }

    for (const auto& [size, count] : design.sizes) {
        if (count == 0) continue;
        db.execute("INSERT INTO inquiry_sizes (inquiry_id, size, quantity) VALUES (?, ?, ?)",
                   {id, size, to_string(count)});
    }

    return inquiryId;
}

namespace {
    const string SUMMARY_SQL =
        "SELECT i.inquiry_id, i.buyer_id, b.name, COALESCE(b.country, ''), i.style_name, i.status, DATE_FORMAT(i.created_at, '%Y-%m-%d %H:%i'), "
        "i.quantity, COALESCE(i.target_price, ''), d.garment, d.fabric, d.color_name, d.color_hex, "
        "d.print_method, d.est_unit_price, d.est_total, COALESCE(DATE_FORMAT(d.wanted_delivery, '%Y-%m-%d'), ''), "
        "(SELECT COUNT(*) FROM inquiry_prints p WHERE p.inquiry_id = i.inquiry_id) "
        "FROM inquiries i JOIN inquiry_designs d ON d.inquiry_id = i.inquiry_id "
        "JOIN buyers b ON b.buyer_id = i.buyer_id ";

    InquirySummary toSummary(const vector<string>& row) {
        InquirySummary item;
        item.id             = stoll(row[0]);
        item.buyerId        = stoll(row[1]);
        item.buyerName      = row[2];
        item.buyerCountry   = row[3];
        item.styleName      = row[4];
        item.status         = row[5];
        item.createdAt      = row[6];
        item.quantity       = stoll(row[7]);
        item.targetPrice    = row[8];
        item.garment        = row[9];
        item.fabric         = row[10];
        item.colorName      = row[11];
        item.colorHex       = row[12];
        item.printMethod    = row[13];
        item.estUnitPrice   = stod(row[14]);
        item.estTotal       = stod(row[15]);
        item.wantedDelivery = row[16];
        item.printCount     = stoi(row[17]);
        return item;
    }
}

vector<InquirySummary> InquiryRepository::listForBuyer(long long buyerId) {
    vector<InquirySummary> list;
    auto rows = Database::instance().query(
        SUMMARY_SQL + "WHERE i.buyer_id = ? ORDER BY i.inquiry_id DESC", {to_string(buyerId)});
    for (const auto& row : rows) list.push_back(toSummary(row));
    return list;
}

optional<InquirySummary> InquiryRepository::findForBuyer(long long buyerId, long long inquiryId) {
    auto rows = Database::instance().query(
        SUMMARY_SQL + "WHERE i.buyer_id = ? AND i.inquiry_id = ?",
        {to_string(buyerId), to_string(inquiryId)});
    if (rows.empty()) return nullopt;
    return toSummary(rows[0]);
}

vector<InquirySummary> InquiryRepository::listAll(const string& status) {
    vector<InquirySummary> list;
    auto rows = status.empty()
        ? Database::instance().query(SUMMARY_SQL + "ORDER BY i.inquiry_id DESC")
        : Database::instance().query(SUMMARY_SQL + "WHERE i.status = ? ORDER BY i.inquiry_id DESC", {status});
    for (const auto& row : rows) list.push_back(toSummary(row));
    return list;
}

optional<InquirySummary> InquiryRepository::findById(long long inquiryId) {
    auto rows = Database::instance().query(SUMMARY_SQL + "WHERE i.inquiry_id = ?", {to_string(inquiryId)});
    if (rows.empty()) return nullopt;
    return toSummary(rows[0]);
}

void InquiryRepository::updateStatus(long long inquiryId, const string& status) {
    Database::instance().execute("UPDATE inquiries SET status = ? WHERE inquiry_id = ?",
                                 {status, to_string(inquiryId)});
}

vector<SavedPrint> InquiryRepository::printsOf(long long inquiryId) {
    auto rows = Database::instance().query(
        "SELECT position, kind, COALESCE(print_text, ''), COALESCE(logo, '') FROM inquiry_prints "
        "WHERE inquiry_id = ? ORDER BY FIELD(position, 'left_chest', 'front_center', 'back_center', 'sleeve', "
        "'front_thigh', 'back_pocket', 'side_leg')",
        {to_string(inquiryId)});
    vector<SavedPrint> prints;
    for (const auto& row : rows) prints.push_back({row[0], row[1], row[2], row[3]});
    return prints;
}

vector<SavedSize> InquiryRepository::sizesOf(long long inquiryId) {
    auto rows = Database::instance().query(
        "SELECT size, quantity FROM inquiry_sizes WHERE inquiry_id = ? "
        "ORDER BY FIELD(size, 'XS', 'S', 'M', 'L', 'XL', '2XL', '3XL', '28', '30', '32', '34', '36', '38', '40')",
        {to_string(inquiryId)});
    vector<SavedSize> sizes;
    for (const auto& row : rows) sizes.push_back({row[0], stoll(row[1])});
    return sizes;
}

string InquiryRepository::designFileNameOf(long long inquiryId) {
    auto rows = Database::instance().query(
        "SELECT COALESCE(design_file_name, 'design') FROM inquiry_designs "
        "WHERE inquiry_id = ? AND design_file IS NOT NULL AND OCTET_LENGTH(design_file) > 0",
        {to_string(inquiryId)});
    return rows.empty() ? "" : rows[0][0];
}

SavedDesignFile InquiryRepository::designFileOf(long long inquiryId) {
    auto rows = Database::instance().query(
        "SELECT COALESCE(design_file_name, ''), COALESCE(design_file, '') FROM inquiry_designs WHERE inquiry_id = ?",
        {to_string(inquiryId)});
    if (rows.empty()) return {};
    return {rows[0][0], rows[0][1]};
}
