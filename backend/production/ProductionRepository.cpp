#include "production/ProductionRepository.h"

#include "core/Database.h"

using namespace std;

namespace {
    const string PLAN_SQL =
        "SELECT pp.plan_id, pp.style_id, pp.line_id, l.line_no, "
        "DATE_FORMAT(pp.start_date, '%Y-%m-%d'), DATE_FORMAT(pp.deadline, '%Y-%m-%d'), s.po_id "
        "FROM production_plans pp "
        "JOIN production_lines l ON l.line_id = pp.line_id "
        "JOIN po_styles s ON s.style_id = pp.style_id ";

    ProductionPlan toPlan(const vector<string>& row) {
        return {stoll(row[0]), stoll(row[1]), stoll(row[2]), row[3], row[4], row[5]};
    }

    void addStage(StageTotals& totals, const string& stage, long long quantity) {
        if (stage == "Cutting") totals.cutting = quantity;
        else if (stage == "Sewing") totals.sewing = quantity;
        else if (stage == "Finishing") totals.finishing = quantity;
    }
}

vector<ProductionLine> ProductionRepository::lines() {
    vector<ProductionLine> list;
    for (const auto& row : Database::instance().query("SELECT line_id, line_no, is_active FROM production_lines ORDER BY line_no"))
        list.push_back({stoll(row[0]), row[1], row[2] == "1"});
    return list;
}

long long ProductionRepository::styleIdOf(long long poId) {
    auto rows = Database::instance().query("SELECT style_id FROM po_styles WHERE po_id = ? ORDER BY style_id LIMIT 1",
                                           {to_string(poId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

optional<ProductionPlan> ProductionRepository::planForOrder(long long poId) {
    auto rows = Database::instance().query(PLAN_SQL + "WHERE s.po_id = ? LIMIT 1", {to_string(poId)});
    if (rows.empty()) return nullopt;
    return toPlan(rows[0]);
}

map<long long, ProductionPlan> ProductionRepository::plansByOrder() {
    map<long long, ProductionPlan> plans;
    for (const auto& row : Database::instance().query(PLAN_SQL))
        plans[stoll(row[6])] = toPlan(row);
    return plans;
}

map<long long, StageTotals> ProductionRepository::totalsByOrder() {
    map<long long, StageTotals> totals;
    auto rows = Database::instance().query(
        "SELECT s.po_id, r.stage, SUM(r.qty_done) FROM production_records r "
        "JOIN production_plans pp ON pp.plan_id = r.plan_id "
        "JOIN po_styles s ON s.style_id = pp.style_id "
        "GROUP BY s.po_id, r.stage");
    for (const auto& row : rows) addStage(totals[stoll(row[0])], row[1], stoll(row[2]));
    return totals;
}

StageTotals ProductionRepository::totalsOf(long long planId) {
    StageTotals totals;
    auto rows = Database::instance().query(
        "SELECT stage, SUM(qty_done) FROM production_records WHERE plan_id = ? GROUP BY stage",
        {to_string(planId)});
    for (const auto& row : rows) addStage(totals, row[0], stoll(row[1]));
    return totals;
}

vector<ProductionRecord> ProductionRepository::recordsOf(long long planId) {
    vector<ProductionRecord> list;
    auto rows = Database::instance().query(
        "SELECT r.record_id, r.stage, r.qty_done, DATE_FORMAT(r.record_date, '%Y-%m-%d'), u.full_name "
        "FROM production_records r JOIN users u ON u.user_id = r.recorded_by "
        "WHERE r.plan_id = ? ORDER BY r.record_date DESC, r.record_id DESC",
        {to_string(planId)});
    for (const auto& row : rows) list.push_back({stoll(row[0]), row[1], stoll(row[2]), row[3], row[4]});
    return list;
}

string ProductionRepository::firstRecordDate(long long planId) {
    auto rows = Database::instance().query(
        "SELECT COALESCE(DATE_FORMAT(MIN(record_date), '%Y-%m-%d'), '') FROM production_records WHERE plan_id = ?",
        {to_string(planId)});
    return rows.empty() ? "" : rows[0][0];
}

long long ProductionRepository::finishedCount(long long poId) {
    auto rows = Database::instance().query(
        "SELECT COALESCE(SUM(r.qty_done), 0) FROM production_records r "
        "JOIN production_plans pp ON pp.plan_id = r.plan_id "
        "JOIN po_styles s ON s.style_id = pp.style_id "
        "WHERE s.po_id = ? AND r.stage = 'Finishing'",
        {to_string(poId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

optional<LineBooking> ProductionRepository::clash(long long lineId, const string& startDate,
                                                       const string& deadline, long long exceptPlanId) {
    // Two date ranges overlap when each one starts before the other ends
    auto rows = Database::instance().query(
        "SELECT po.po_number, i.style_name, DATE_FORMAT(pp.start_date, '%Y-%m-%d'), DATE_FORMAT(pp.deadline, '%Y-%m-%d') "
        "FROM production_plans pp "
        "JOIN po_styles s ON s.style_id = pp.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id "
        "JOIN inquiries i ON i.inquiry_id = po.inquiry_id "
        "WHERE pp.line_id = ? AND pp.plan_id <> ? "
        "AND po.status IN ('Confirmed', 'Sampling', 'In Production') "
        "AND pp.start_date <= ? AND pp.deadline >= ? "
        "ORDER BY pp.start_date LIMIT 1",
        {to_string(lineId), to_string(exceptPlanId), deadline, startDate});
    if (rows.empty()) return nullopt;
    return LineBooking{rows[0][0], rows[0][1], rows[0][2], rows[0][3]};
}

long long ProductionRepository::createPlan(long long styleId, long long lineId,
                                           const string& startDate, const string& deadline) {
    return Database::instance().execute(
        "INSERT INTO production_plans (style_id, line_id, start_date, deadline) VALUES (?, ?, ?, ?)",
        {to_string(styleId), to_string(lineId), startDate, deadline});
}

void ProductionRepository::updatePlan(long long planId, long long lineId,
                                      const string& startDate, const string& deadline) {
    Database::instance().execute(
        "UPDATE production_plans SET line_id = ?, start_date = ?, deadline = ? WHERE plan_id = ?",
        {to_string(lineId), startDate, deadline, to_string(planId)});
}

void ProductionRepository::linkBatches(long long planId, long long styleId) {
    Database::instance().execute(
        "UPDATE batches SET plan_id = ? WHERE style_id = ? AND plan_id IS NULL",
        {to_string(planId), to_string(styleId)});
}

long long ProductionRepository::addRecord(long long planId, const string& stage, long long quantity,
                                          const string& recordDate, long long userId) {
    return Database::instance().execute(
        "INSERT INTO production_records (plan_id, stage, qty_done, record_date, recorded_by) VALUES (?, ?, ?, ?, ?)",
        {to_string(planId), stage, to_string(quantity), recordDate, to_string(userId)});
}
