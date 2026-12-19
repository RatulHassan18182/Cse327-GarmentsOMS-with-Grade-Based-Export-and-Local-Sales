#include "orders/SampleRepository.h"

#include "core/Database.h"

using namespace std;

namespace {
    const string SAMPLE_SQL =
        "SELECT sm.sample_id, po.po_id, po.po_number, po.status, i.style_name, d.garment, d.color_name, "
        "d.color_hex, b.name, sm.sample_type, sm.status, COALESCE(sm.remarks, ''), "
        "DATE_FORMAT(sm.created_at, '%Y-%m-%d %H:%i'), COALESCE(DATE_FORMAT(sm.submitted_on, '%Y-%m-%d'), ''), "
        "COALESCE(DATE_FORMAT(sm.approved_on, '%Y-%m-%d'), ''), COALESCE(DATE_FORMAT(sm.rejected_on, '%Y-%m-%d'), ''), "
        "po.buyer_id, COALESCE(sm.note, ''), COALESCE(sm.tracking_no, ''), COALESCE(du.full_name, ''), COALESCE(dr.name, '') "
        "FROM samples sm "
        "JOIN po_styles s ON s.style_id = sm.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id "
        "JOIN inquiries i ON i.inquiry_id = po.inquiry_id "
        "JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id "
        "JOIN buyers b ON b.buyer_id = po.buyer_id "
        "LEFT JOIN users du ON du.user_id = sm.decided_by "
        "LEFT JOIN roles dr ON dr.role_id = du.role_id ";

    Sample toSample(const vector<string>& row) {
        Sample sample;
        sample.id          = stoll(row[0]);
        sample.poId        = stoll(row[1]);
        sample.poNumber    = row[2];
        sample.orderStatus = row[3];
        sample.styleName   = row[4];
        sample.garment     = row[5];
        sample.colorName   = row[6];
        sample.colorHex    = row[7];
        sample.buyerName   = row[8];
        sample.type        = row[9];
        sample.status      = row[10];
        sample.remarks     = row[11];
        sample.createdAt   = row[12];
        sample.submittedOn = row[13];
        sample.approvedOn  = row[14];
        sample.rejectedOn  = row[15];
        sample.buyerId     = stoll(row[16]);
        sample.note        = row[17];
        sample.trackingNo  = row[18];
        sample.decidedBy   = row[19];
        sample.decidedByRole = row[20];
        return sample;
    }
}

vector<Sample> SampleRepository::listAll() {
    vector<Sample> list;
    for (const auto& row : Database::instance().query(SAMPLE_SQL + "ORDER BY sm.sample_id DESC"))
        list.push_back(toSample(row));
    return list;
}

optional<Sample> SampleRepository::findById(long long sampleId) {
    auto rows = Database::instance().query(SAMPLE_SQL + "WHERE sm.sample_id = ?", {to_string(sampleId)});
    if (rows.empty()) return nullopt;
    return toSample(rows[0]);
}

vector<Sample> SampleRepository::listForOrder(long long poId) {
    vector<Sample> list;
    auto rows = Database::instance().query(SAMPLE_SQL + "WHERE po.po_id = ? ORDER BY sm.sample_id",
                                           {to_string(poId)});
    for (const auto& row : rows) list.push_back(toSample(row));
    return list;
}

long long SampleRepository::create(long long poId, const string& type, const string& note) {
    return Database::instance().execute(
        "INSERT INTO samples (style_id, sample_type, note, status) "
        "SELECT style_id, ?, NULLIF(?, ''), 'Pending' FROM po_styles WHERE po_id = ? ORDER BY style_id LIMIT 1",
        {type, note, to_string(poId)});
}

void SampleRepository::markSubmitted(long long sampleId, const string& trackingNo) {
    Database::instance().execute(
        "UPDATE samples SET status = 'Submitted', submitted_on = CURDATE(), tracking_no = NULLIF(?, '') "
        "WHERE sample_id = ?",
        {trackingNo, to_string(sampleId)});
}

void SampleRepository::decide(long long sampleId, bool approved, const string& remarks, long long decidedBy) {
    Database::instance().execute(
        approved
            ? "UPDATE samples SET status = 'Approved', approved_on = CURDATE(), remarks = NULLIF(?, ''), decided_by = ? WHERE sample_id = ?"
            : "UPDATE samples SET status = 'Rejected', rejected_on = CURDATE(), remarks = NULLIF(?, ''), decided_by = ? WHERE sample_id = ?",
        {remarks, to_string(decidedBy), to_string(sampleId)});
}
