#include "admin/AdminRepository.h"

#include <cstdio>
#include <stdexcept>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value) {
        char text[32];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }

    long long count(const string& sql, const vector<string>& params = {}) {
        auto rows = Database::instance().query(sql, params);
        return rows.empty() || rows[0][0].empty() ? 0 : stoll(rows[0][0]);
    }

    double amount(const string& sql) {
        auto rows = Database::instance().query(sql);
        return rows.empty() || rows[0][0].empty() ? 0 : stod(rows[0][0]);
    }

    const string USER_SQL =
        "SELECT u.user_id, u.username, u.full_name, COALESCE(u.email, ''), COALESCE(u.phone, ''), COALESCE(u.address, ''), "
        "r.name, u.is_active, u.approval_status = 'Waiting', DATE_FORMAT(u.created_at, '%Y-%m-%d %H:%i'), "
        "COALESCE(b.name, ''), "
        "CASE r.name WHEN 'Buyer' THEN (SELECT COUNT(*) FROM purchase_orders po WHERE po.buyer_id = b.buyer_id) "
        "            WHEN 'Customer' THEN (SELECT COUNT(*) FROM local_orders lo WHERE lo.customer_id = c.customer_id) "
        "            ELSE 0 END, COALESCE(u.photo, '') "
        "FROM users u JOIN roles r ON r.role_id = u.role_id "
        "LEFT JOIN buyers b ON b.user_id = u.user_id "
        "LEFT JOIN customers c ON c.user_id = u.user_id ";

    AdminUser toUser(const vector<string>& r) {
        AdminUser u;
        u.id = stoll(r[0]);
        u.username = r[1];
        u.fullName = r[2];
        u.email = r[3];
        u.phone = r[4];
        u.address = r[5];
        u.role = r[6];
        u.isActive = r[7] == "1";
        u.waiting = r[8] == "1";
        u.createdAt = r[9];
        u.company = r[10];
        u.orders = r[11].empty() ? 0 : stoll(r[11]);
        u.photo = r[12];
        return u;
    }
}

vector<AdminUser> AdminRepository::users() {
    vector<AdminUser> list;
    for (const auto& r : Database::instance().query(USER_SQL + "ORDER BY u.created_at DESC, u.user_id DESC")) list.push_back(toUser(r));
    return list;
}

optional<AdminUser> AdminRepository::findUser(long long id) {
    auto rows = Database::instance().query(USER_SQL + "WHERE u.user_id = ?", {to_string(id)});
    if (rows.empty()) return nullopt;
    return toUser(rows[0]);
}

void AdminRepository::approve(long long id) {
    Database::instance().execute("UPDATE users SET approval_status = 'Approved' WHERE user_id = ?", {to_string(id)});
}

void AdminRepository::deleteWaiting(long long id) {
    // Sessions, reset codes and notifications go with it (ON DELETE CASCADE)
    Database::instance().execute("DELETE FROM users WHERE user_id = ? AND approval_status = 'Waiting'", {to_string(id)});
}

void AdminRepository::setActive(long long id, bool active) {
    Database::instance().execute("UPDATE users SET is_active = ? WHERE user_id = ?", {active ? "1" : "0", to_string(id)});
}

void AdminRepository::logOutEverywhere(long long id) {
    Database::instance().execute("DELETE FROM sessions WHERE user_id = ?", {to_string(id)});
}

optional<int> AdminRepository::roleId(const string& role) {
    auto rows = Database::instance().query("SELECT role_id FROM roles WHERE name = ?", {role});
    if (rows.empty()) return nullopt;
    return stoi(rows[0][0]);
}

void AdminRepository::setRole(long long id, int roleId) {
    Database::instance().execute("UPDATE users SET role_id = ? WHERE user_id = ?", {to_string(roleId), to_string(id)});
}

vector<ProductionLineRow> AdminRepository::lines() {
    vector<ProductionLineRow> list;
    auto rows = Database::instance().query(
        "SELECT l.line_id, l.line_no, l.is_active, "
        "(SELECT COUNT(*) FROM production_plans pp JOIN po_styles s ON s.style_id = pp.style_id "
        "   JOIN purchase_orders po ON po.po_id = s.po_id "
        "   WHERE pp.line_id = l.line_id AND po.status IN ('Confirmed', 'Sampling', 'In Production')), "
        "(SELECT COUNT(*) FROM production_plans pp WHERE pp.line_id = l.line_id) "
        "FROM production_lines l ORDER BY l.line_no");
    for (const auto& r : rows)
        list.push_back({stoll(r[0]), r[1], r[2] == "1", stoll(r[3]), stoll(r[4])});
    return list;
}

bool AdminRepository::lineNameTaken(const string& name, long long exceptId) {
    return count("SELECT COUNT(*) FROM production_lines WHERE line_no = ? AND line_id <> ?", {name, to_string(exceptId)}) > 0;
}

long long AdminRepository::addLine(const string& name) {
    return Database::instance().execute("INSERT INTO production_lines (line_no) VALUES (?)", {name});
}

void AdminRepository::updateLine(long long id, const string& name, bool isActive) {
    Database::instance().execute("UPDATE production_lines SET line_no = ?, is_active = ? WHERE line_id = ?",
                                 {name, isActive ? "1" : "0", to_string(id)});
}

vector<DefectTypeRow> AdminRepository::defectTypes() {
    vector<DefectTypeRow> list;
    auto rows = Database::instance().query(
        "SELECT d.defect_type_id, d.name, d.severity, d.suggested_grade, d.is_active, "
        "(SELECT COUNT(*) FROM item_defects x WHERE x.defect_type_id = d.defect_type_id) "
        "FROM defect_types d ORDER BY FIELD(d.severity, 'Minor', 'Major', 'Critical'), d.name");
    for (const auto& r : rows)
        list.push_back({stoll(r[0]), r[1], r[2], r[3], r[4] == "1", stoll(r[5])});
    return list;
}

bool AdminRepository::defectNameTaken(const string& name, long long exceptId) {
    return count("SELECT COUNT(*) FROM defect_types WHERE name = ? AND defect_type_id <> ?", {name, to_string(exceptId)}) > 0;
}

long long AdminRepository::addDefectType(const string& name, const string& severity, const string& grade) {
    return Database::instance().execute(
        "INSERT INTO defect_types (name, severity, suggested_grade) VALUES (?, ?, ?)", {name, severity, grade});
}

void AdminRepository::updateDefectType(long long id, const string& name, const string& severity,
                                       const string& grade, bool isActive) {
    Database::instance().execute(
        "UPDATE defect_types SET name = ?, severity = ?, suggested_grade = ?, is_active = ? WHERE defect_type_id = ?",
        {name, severity, grade, isActive ? "1" : "0", to_string(id)});
}

vector<GradePrice> AdminRepository::gradePrices() {
    vector<GradePrice> list;
    auto rows = Database::instance().query(
        "SELECT g.grade_code, COALESCE(g.description, ''), g.destination, COALESCE(p.price_percent, 100) "
        "FROM grades g LEFT JOIN pricing_rules p ON p.grade_code = g.grade_code ORDER BY g.grade_code");
    for (const auto& r : rows) list.push_back({r[0], r[1], r[2], stod(r[3])});
    return list;
}

void AdminRepository::setGradePrice(const string& code, double percent) {
    Database::instance().execute("UPDATE pricing_rules SET price_percent = ? WHERE grade_code = ?", {number(percent), code});
}

Overview AdminRepository::overview() {
    Database& db = Database::instance();
    Overview o;
    for (const auto& r : db.query(
             "SELECT r.name, COUNT(*) FROM users u JOIN roles r ON r.role_id = u.role_id "
             "WHERE u.is_active = TRUE AND u.approval_status = 'Approved' GROUP BY r.name"))
        o.usersByRole[r[0]] = stoll(r[1]);
    o.waitingStaff = count("SELECT COUNT(*) FROM users WHERE approval_status = 'Waiting'");
    o.switchedOff = count("SELECT COUNT(*) FROM users WHERE is_active = FALSE");

    for (const auto& r : db.query("SELECT status, COUNT(*) FROM purchase_orders GROUP BY status"))
        o.ordersByStatus[r[0]] = stoll(r[1]);
    o.openInquiries = count("SELECT COUNT(*) FROM inquiries WHERE status = 'Open'");
    o.quotesWaiting = count("SELECT COUNT(*) FROM quotations WHERE status = 'Sent' AND valid_until >= NOW()");
    o.lateOrders = count(
        "SELECT COUNT(*) FROM purchase_orders WHERE delivery_date < CURDATE() "
        "AND status IN ('Confirmed', 'Sampling', 'In Production', 'Inspected')");

    const string PAID =
        "(SELECT COALESCE(SUM(p.amount), 0) FROM export_payments p WHERE p.invoice_id = i.invoice_id AND p.status = 'Confirmed')";
    o.exportOwed = amount("SELECT COALESCE(SUM(i.amount - " + PAID + "), 0) FROM invoices i "
                          "WHERE i.market = 'EXPORT' AND i.status = 'Issued'");
    o.overdueInvoices = count("SELECT COUNT(*) FROM invoices i WHERE i.market = 'EXPORT' AND i.status = 'Issued' "
                              "AND i.due_date < CURDATE() AND i.amount - " + PAID + " > 0.005");
    o.paymentsToConfirm = count("SELECT COUNT(*) FROM export_payments WHERE status = 'Pending'");
    o.exportPaid = amount("SELECT COALESCE(SUM(p.amount), 0) FROM export_payments p JOIN invoices i ON i.invoice_id = p.invoice_id "
                          "WHERE i.market = 'EXPORT' AND p.status = 'Confirmed'");
    o.exportOverdue = amount("SELECT COALESCE(SUM(i.amount - " + PAID + "), 0) FROM invoices i "
                             "WHERE i.market = 'EXPORT' AND i.status = 'Issued' AND i.due_date < CURDATE()");

    for (const auto& r : Database::instance().query(
             "WITH RECURSIVE d AS (SELECT CURDATE() - INTERVAL 13 DAY AS day UNION ALL "
             "SELECT day + INTERVAL 1 DAY FROM d WHERE day < CURDATE()) "
             "SELECT DATE_FORMAT(d.day, '%Y-%m-%d'), COALESCE(SUM(lo.total), 0) FROM d "
             "LEFT JOIN local_orders lo ON DATE(lo.order_date) = d.day AND lo.status IN ('Paid', 'Completed') "
             "GROUP BY d.day ORDER BY d.day"))
        o.shopSalesDaily.push_back({r[0], r[1].empty() ? 0 : stod(r[1])});

    for (const auto& r : Database::instance().query("SELECT grade_code, COUNT(*) FROM graded_items GROUP BY grade_code"))
        o.gradesAllTime[r[0]] = stoll(r[1]);

    const string THIS_MONTH = "DATE_FORMAT(lo.order_date, '%Y-%m') = DATE_FORMAT(CURDATE(), '%Y-%m')";
    o.shopSalesMonth = amount("SELECT COALESCE(SUM(lo.total), 0) FROM local_orders lo "
                              "WHERE lo.status IN ('Paid', 'Completed') AND " + THIS_MONTH);
    o.shopOrdersMonth = count("SELECT COUNT(*) FROM local_orders lo WHERE lo.status <> 'Cancelled' AND " + THIS_MONTH);
    o.shopToSend = count(
        "SELECT COUNT(*) FROM local_orders lo JOIN payment_methods pm ON pm.method_id = lo.payment_method_id "
        "WHERE lo.delivery_status = 'Pending' AND (lo.status = 'Paid' OR (lo.status = 'Pending' AND pm.name = 'COD'))");
    o.piecesInShop = count(
        "SELECT COUNT(*) FROM graded_items g JOIN po_items pi ON pi.po_item_id = g.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id JOIN purchase_orders po ON po.po_id = s.po_id "
        "WHERE g.status = 'AVAILABLE' AND (g.destination = 'SURPLUS' OR po.status IN ('Shipped', 'Closed', 'Cancelled'))");

    o.lowStock = count(
        "SELECT COUNT(*) FROM store_stock st JOIN materials m ON m.material_id = st.material_id "
        "WHERE m.is_active = TRUE AND st.reorder_level > 0 AND st.qty_on_hand < st.reorder_level");
    o.linesActive = count("SELECT COUNT(*) FROM production_lines WHERE is_active = TRUE");
    o.linesBusy = count(
        "SELECT COUNT(DISTINCT pp.line_id) FROM production_plans pp JOIN po_styles s ON s.style_id = pp.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id WHERE po.status = 'In Production'");
    return o;
}

void AdminRepository::log(long long adminId, const string& adminName, const string& area,
                          const string& action, const string& details) {
    Database::instance().execute(
        "INSERT INTO admin_log (admin_id, admin_name, area, action, details) VALUES (?, ?, ?, ?, ?)",
        {to_string(adminId), adminName, area, action, details.substr(0, 255)});
}

double AdminRepository::exchangeRate() {
    auto rows = Database::instance().query("SELECT usd_to_bdt FROM exchange_rates WHERE id = 1");
    if (rows.empty()) throw runtime_error("Exchange rate not configured");
    return stod(rows[0][0]);
}

void AdminRepository::setExchangeRate(double rate) {
    Database::instance().execute("UPDATE exchange_rates SET usd_to_bdt = ? WHERE id = 1", {number(rate)});
}

vector<LogEntry> AdminRepository::logEntries(int limit) {
    vector<LogEntry> list;
    auto rows = Database::instance().query(
        "SELECT log_id, admin_name, area, action, details, DATE_FORMAT(created_at, '%Y-%m-%d %H:%i') "
        "FROM admin_log ORDER BY log_id DESC LIMIT " + to_string(limit));
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1], r[2], r[3], r[4], r[5]});
    return list;
}
