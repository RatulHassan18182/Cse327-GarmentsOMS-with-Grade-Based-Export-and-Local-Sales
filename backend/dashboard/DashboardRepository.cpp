#include "dashboard/DashboardRepository.h"

#include "core/Database.h"

using namespace std;

namespace {
    string since(int days) {
        return "CURDATE() - INTERVAL " + to_string(days - 1) + " DAY";
    }

    map<string, long long> counts(const string& sql) {
        map<string, long long> result;
        for (const auto& r : Database::instance().query(sql))
            if (!r[0].empty()) result[r[0]] = r[1].empty() ? 0 : stoll(r[1]);
        return result;
    }
}

vector<EndingQuote> DashboardRepository::quotesEndingWithin(int hours) {
    vector<EndingQuote> list;
    auto rows = Database::instance().query(
        "SELECT q.quotation_id, q.inquiry_id, i.style_name, b.name, DATE_FORMAT(q.valid_until, '%Y-%m-%d %H:%i'), "
        "TIMESTAMPDIFF(MINUTE, NOW(), q.valid_until) "
        "FROM quotations q JOIN inquiries i ON i.inquiry_id = q.inquiry_id JOIN buyers b ON b.buyer_id = i.buyer_id "
        "WHERE q.status = 'Sent' AND q.valid_until >= NOW() AND q.valid_until < NOW() + INTERVAL " +
        to_string(hours) + " HOUR ORDER BY q.valid_until");
    for (const auto& r : rows)
        list.push_back({stoll(r[0]), stoll(r[1]), r[2], r[3], r[4], stoll(r[5])});
    return list;
}

map<string, long long> DashboardRepository::stockMovesSince(int days) {
    return counts("SELECT txn_type, COUNT(*) FROM stock_transactions WHERE txn_date >= " + since(days) + " GROUP BY txn_type");
}

vector<RecentMove> DashboardRepository::latestMoves(int days, int limit) {
    vector<RecentMove> list;
    auto rows = Database::instance().query(
        "SELECT m.material_id, m.name, t.txn_type, t.quantity, m.unit, COALESCE(t.note, ''), "
        "DATE_FORMAT(t.txn_date, '%Y-%m-%d %H:%i') "
        "FROM stock_transactions t JOIN materials m ON m.material_id = t.material_id "
        "WHERE t.txn_date >= " + since(days) + " ORDER BY t.txn_id DESC LIMIT " + to_string(limit));
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1], r[2], stod(r[3]), r[4], r[5], r[6]});
    return list;
}

vector<ActiveLine> DashboardRepository::activeLines() {
    vector<ActiveLine> list;
    for (const auto& r : Database::instance().query(
             "SELECT line_id, line_no FROM production_lines WHERE is_active = TRUE ORDER BY line_no"))
        list.push_back({stoll(r[0]), r[1]});
    return list;
}

map<string, long long> DashboardRepository::piecesRecordedToday() {
    return counts("SELECT stage, SUM(qty_done) FROM production_records WHERE record_date = CURDATE() GROUP BY stage");
}

map<string, long long> DashboardRepository::gradesSince(int days) {
    return counts("SELECT g.grade_code, COUNT(*) FROM graded_items g JOIN inspections i ON i.inspection_id = g.inspection_id "
                  "WHERE i.inspected_on >= " + since(days) + " GROUP BY g.grade_code");
}

map<string, long long> DashboardRepository::gradesAllTime() {
    return counts("SELECT grade_code, COUNT(*) FROM graded_items GROUP BY grade_code");
}

vector<DefectCount> DashboardRepository::topDefectsSince(int days, int limit) {
    vector<DefectCount> list;
    auto rows = Database::instance().query(
        "SELECT d.name, d.severity, COUNT(*) FROM item_defects x "
        "JOIN defect_types d ON d.defect_type_id = x.defect_type_id "
        "JOIN graded_items g ON g.item_id = x.item_id JOIN inspections i ON i.inspection_id = g.inspection_id "
        "WHERE i.inspected_on >= " + since(days) + " GROUP BY d.name, d.severity ORDER BY COUNT(*) DESC, d.name "
        "LIMIT " + to_string(limit));
    for (const auto& r : rows) list.push_back({r[0], r[1], stoll(r[2])});
    return list;
}

namespace {
    DashboardRepository::PerDay perDay(const string& sql) {
        DashboardRepository::PerDay result;
        for (const auto& r : Database::instance().query(sql))
            if (!r[0].empty() && !r[1].empty()) result[r[0]][r[1]] = r[2].empty() ? 0 : stoll(r[2]);
        return result;
    }
}

vector<string> DashboardRepository::lastDays(int days) {
    vector<string> list;
    auto rows = Database::instance().query(
        "WITH RECURSIVE d AS (SELECT " + since(days) + " AS day UNION ALL "
        "SELECT day + INTERVAL 1 DAY FROM d WHERE day < CURDATE()) SELECT DATE_FORMAT(day, '%Y-%m-%d') FROM d");
    for (const auto& r : rows) list.push_back(r[0]);
    return list;
}

DashboardRepository::PerDay DashboardRepository::inquiriesPerDay(int days) {
    return perDay("SELECT DATE_FORMAT(created_at, '%Y-%m-%d'), 'all', COUNT(*) FROM inquiries "
                  "WHERE created_at >= " + since(days) + " GROUP BY 1");
}

DashboardRepository::PerDay DashboardRepository::stockMovesPerDay(int days) {
    return perDay("SELECT DATE_FORMAT(txn_date, '%Y-%m-%d'), txn_type, COUNT(*) FROM stock_transactions "
                  "WHERE txn_date >= " + since(days) + " GROUP BY 1, 2");
}

DashboardRepository::PerDay DashboardRepository::piecesPerDay(int days) {
    return perDay("SELECT DATE_FORMAT(record_date, '%Y-%m-%d'), stage, SUM(qty_done) FROM production_records "
                  "WHERE record_date >= " + since(days) + " GROUP BY 1, 2");
}

DashboardRepository::PerDay DashboardRepository::gradesPerDay(int days) {
    return perDay("SELECT DATE_FORMAT(i.inspected_on, '%Y-%m-%d'), g.grade_code, COUNT(*) FROM graded_items g "
                  "JOIN inspections i ON i.inspection_id = g.inspection_id "
                  "WHERE i.inspected_on >= " + since(days) + " GROUP BY 1, 2");
}
