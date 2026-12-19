#include "grading/InspectionRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string decimal(double value) {
        char text[32];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }

    const string PIECE_TO_ORDER =
        "FROM graded_items g "
        "JOIN po_items pi ON pi.po_item_id = g.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id ";

    const size_t ROWS_PER_INSERT = 500;
}

vector<Grade> InspectionRepository::grades() {
    vector<Grade> list;
    auto rows = Database::instance().query(
        "SELECT g.grade_code, COALESCE(g.description, ''), g.destination, COALESCE(p.price_percent, 100) "
        "FROM grades g LEFT JOIN pricing_rules p ON p.grade_code = g.grade_code ORDER BY g.grade_code");
    for (const auto& row : rows) list.push_back({row[0], row[1], row[2], stod(row[3])});
    return list;
}

vector<DefectType> InspectionRepository::activeDefectTypes() {
    vector<DefectType> list;
    auto rows = Database::instance().query(
        "SELECT defect_type_id, name, severity, suggested_grade FROM defect_types WHERE is_active = TRUE "
        "ORDER BY FIELD(severity, 'Minor', 'Major', 'Critical'), name");
    for (const auto& row : rows) list.push_back({stoll(row[0]), row[1], row[2], row[3]});
    return list;
}

map<long long, long long> InspectionRepository::gradedCountsByOrder() {
    map<long long, long long> counts;
    for (const auto& row : Database::instance().query("SELECT s.po_id, COUNT(*) " + PIECE_TO_ORDER + "GROUP BY s.po_id"))
        counts[stoll(row[0])] = stoll(row[1]);
    return counts;
}

long long InspectionRepository::gradedCount(long long poId) {
    auto rows = Database::instance().query("SELECT COUNT(*) " + PIECE_TO_ORDER + "WHERE s.po_id = ?",
                                           {to_string(poId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

vector<SizeProgress> InspectionRepository::sizesOf(long long poId) {
    vector<SizeProgress> list;
    auto rows = Database::instance().query(
        "SELECT pi.po_item_id, pi.size, pi.quantity + pi.extra_qty, "
        "(SELECT COUNT(*) FROM graded_items g WHERE g.po_item_id = pi.po_item_id) "
        "FROM po_items pi JOIN po_styles s ON s.style_id = pi.style_id "
        "WHERE s.po_id = ? ORDER BY pi.po_item_id",
        {to_string(poId)});
    for (const auto& row : rows)
        list.push_back({stoll(row[0]), row[1], stoll(row[2]), stoll(row[3])});
    return list;
}

map<string, long long> InspectionRepository::gradeTotals(long long poId) {
    map<string, long long> totals;
    auto rows = Database::instance().query(
        "SELECT g.grade_code, COUNT(*) " + PIECE_TO_ORDER + "WHERE s.po_id = ? GROUP BY g.grade_code",
        {to_string(poId)});
    for (const auto& row : rows) totals[row[0]] = stoll(row[1]);
    return totals;
}

vector<InspectionRecord> InspectionRepository::inspectionsOf(long long poId) {
    Database& db = Database::instance();
    const string po = to_string(poId);

    vector<InspectionRecord> list;
    auto rows = db.query(
        "SELECT i.inspection_id, b.batch_no, DATE_FORMAT(i.inspected_on, '%Y-%m-%d'), u.full_name, b.quantity "
        "FROM inspections i JOIN batches b ON b.batch_id = i.batch_id "
        "JOIN po_styles s ON s.style_id = b.style_id JOIN users u ON u.user_id = i.inspector_id "
        "WHERE s.po_id = ? ORDER BY i.inspection_id DESC", {po});
    map<long long, size_t> position;
    for (const auto& row : rows) {
        InspectionRecord record;
        record.id = stoll(row[0]);
        record.batchNo = row[1];
        record.inspectedOn = row[2];
        record.inspector = row[3];
        record.pieces = stoll(row[4]);
        position[record.id] = list.size();
        list.push_back(record);
    }

    for (const auto& row : db.query("SELECT g.inspection_id, g.grade_code, COUNT(*) " + PIECE_TO_ORDER +
                                    "WHERE s.po_id = ? GROUP BY g.inspection_id, g.grade_code", {po})) {
        auto found = position.find(stoll(row[0]));
        if (found != position.end()) list[found->second].grades[row[1]] = stoll(row[2]);
    }

    for (const auto& row : db.query("SELECT g.inspection_id, d.name, COUNT(*) " + PIECE_TO_ORDER +
                                    "JOIN item_defects x ON x.item_id = g.item_id "
                                    "JOIN defect_types d ON d.defect_type_id = x.defect_type_id "
                                    "WHERE s.po_id = ? GROUP BY g.inspection_id, d.name", {po})) {
        auto found = position.find(stoll(row[0]));
        if (found != position.end()) list[found->second].defects[row[1]] = stoll(row[2]);
    }
    return list;
}

long long InspectionRepository::styleIdOf(long long poId) {
    auto rows = Database::instance().query("SELECT style_id FROM po_styles WHERE po_id = ? ORDER BY style_id LIMIT 1",
                                           {to_string(poId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

string InspectionRepository::nextBatchNo(long long styleId) {
    auto rows = Database::instance().query("SELECT COUNT(*) + 1 FROM batches WHERE style_id = ?",
                                           {to_string(styleId)});
    char text[16];
    snprintf(text, sizeof text, "B-%02lld", rows.empty() ? 1LL : stoll(rows[0][0]));
    return text;
}

long long InspectionRepository::createBatch(long long styleId, const string& batchNo, long long quantity) {
    return Database::instance().execute(
        "INSERT INTO batches (plan_id, style_id, batch_no, quantity) "
        "VALUES ((SELECT plan_id FROM production_plans WHERE style_id = ?), ?, ?, ?)",
        {to_string(styleId), to_string(styleId), batchNo, to_string(quantity)});
}

long long InspectionRepository::createInspection(long long batchId, long long inspectorId, long long sampleSize) {
    return Database::instance().execute(
        "INSERT INTO inspections (batch_id, inspector_id, inspected_on, aql_level, sample_size) "
        "VALUES (?, ?, CURDATE(), '100%', ?)",
        {to_string(batchId), to_string(inspectorId), to_string(sampleSize)});
}

void InspectionRepository::addPieces(long long inspectionId, const PieceGroup& group) {
    Database& db = Database::instance();
    const vector<string> piece = {to_string(inspectionId), to_string(group.poItemId), group.grade,
                                            group.destination, decimal(group.basePrice), decimal(group.finalPrice)};

    // Pieces with a defect: one at a time, because each needs its item_defects row
    if (group.defectTypeId != 0) {
        for (long long i = 0; i < group.count; ++i) {
            long long itemId = db.execute(
                "INSERT INTO graded_items (inspection_id, po_item_id, grade_code, destination, base_price, final_price) "
                "VALUES (?, ?, ?, ?, ?, ?)", piece);
            db.execute("INSERT INTO item_defects (item_id, defect_type_id, remarks) VALUES (?, ?, NULLIF(?, ''))",
                       {to_string(itemId), to_string(group.defectTypeId), group.remarks});
        }
        return;
    }

    // Perfect pieces: many rows per INSERT, so a 1,000-piece batch is quick
    long long left = group.count;
    while (left > 0) {
        long long now = left < static_cast<long long>(ROWS_PER_INSERT) ? left : static_cast<long long>(ROWS_PER_INSERT);
        string sql = "INSERT INTO graded_items (inspection_id, po_item_id, grade_code, destination, base_price, final_price) VALUES ";
        vector<string> params;
        for (long long i = 0; i < now; ++i) {
            sql += (i ? ", " : "") + string("(?, ?, ?, ?, ?, ?)");
            params.insert(params.end(), piece.begin(), piece.end());
        }
        db.execute(sql, params);
        left -= now;
    }
}
