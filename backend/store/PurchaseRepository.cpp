#include "store/PurchaseRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value, int places) {
        char text[40];
        snprintf(text, sizeof text, "%.*f", places, value);
        return text;
    }

    const string PURCHASE_SQL =
        "SELECT p.procurement_id, p.supplier_id, s.name, COALESCE(po.po_number, ''), "
        "DATE_FORMAT(p.order_date, '%Y-%m-%d'), COALESCE(DATE_FORMAT(p.expected_date, '%Y-%m-%d'), ''), "
        "COALESCE(DATE_FORMAT(p.received_date, '%Y-%m-%d'), ''), p.status, COALESCE(p.note, ''), "
        "cu.full_name, COALESCE(ru.full_name, ''), "
        "(SELECT COALESCE(SUM(i.quantity * i.unit_price), 0) FROM procurement_items i WHERE i.procurement_id = p.procurement_id), "
        "(SELECT COUNT(*) FROM procurement_items i WHERE i.procurement_id = p.procurement_id), "
        "(SELECT COALESCE(GROUP_CONCAT(m.name ORDER BY i.proc_item_id SEPARATOR ', '), '') "
        "   FROM procurement_items i JOIN materials m ON m.material_id = i.material_id WHERE i.procurement_id = p.procurement_id), "
        "COALESCE(p.po_id, 0) "
        "FROM procurements p "
        "JOIN suppliers s ON s.supplier_id = p.supplier_id "
        "JOIN users cu ON cu.user_id = p.created_by "
        "LEFT JOIN users ru ON ru.user_id = p.received_by "
        "LEFT JOIN purchase_orders po ON po.po_id = p.po_id ";

    Purchase toPurchase(const vector<string>& row) {
        Purchase p;
        p.id            = stoll(row[0]);
        p.number        = PurchaseRepository::numberOf(p.id);
        p.supplierId    = stoll(row[1]);
        p.supplierName  = row[2];
        p.poNumber      = row[3];
        p.orderDate     = row[4];
        p.expectedDate  = row[5];
        p.receivedDate  = row[6];
        p.status        = row[7];
        p.note          = row[8];
        p.createdBy     = row[9];
        p.receivedBy    = row[10];
        p.total         = stod(row[11]);
        p.lineCount     = stoll(row[12]);
        p.materialsText = row[13];
        p.poId          = stoll(row[14]);
        return p;
    }
}

string PurchaseRepository::numberOf(long long id) {
    char text[24];
    snprintf(text, sizeof text, "PUR-%04lld", id);
    return text;
}

vector<Purchase> PurchaseRepository::list() {
    vector<Purchase> purchases;
    for (const auto& row : Database::instance().query(PURCHASE_SQL + "ORDER BY p.procurement_id DESC"))
        purchases.push_back(toPurchase(row));
    return purchases;
}

optional<Purchase> PurchaseRepository::findById(long long id) {
    Database& db = Database::instance();
    auto rows = db.query(PURCHASE_SQL + "WHERE p.procurement_id = ?", {to_string(id)});
    if (rows.empty()) return nullopt;
    Purchase purchase = toPurchase(rows[0]);

    auto lines = db.query(
        "SELECT i.material_id, m.name, m.unit, i.quantity, i.unit_price "
        "FROM procurement_items i JOIN materials m ON m.material_id = i.material_id "
        "WHERE i.procurement_id = ? ORDER BY i.proc_item_id",
        {to_string(id)});
    for (const auto& row : lines)
        purchase.lines.push_back({stoll(row[0]), row[1], row[2], stod(row[3]), stod(row[4])});
    return purchase;
}

long long PurchaseRepository::create(const NewPurchase& purchase) {
    Database& db = Database::instance();
    long long id = db.execute(
        "INSERT INTO procurements (po_id, supplier_id, order_date, expected_date, status, note, created_by) "
        "VALUES (NULLIF(?, '0'), ?, CURDATE(), NULLIF(?, ''), 'Ordered', NULLIF(?, ''), ?)",
        {to_string(purchase.poId), to_string(purchase.supplierId), purchase.expectedDate, purchase.note,
         to_string(purchase.createdBy)});
    for (const PurchaseLine& line : purchase.lines)
        db.execute("INSERT INTO procurement_items (procurement_id, material_id, quantity, unit_price) VALUES (?, ?, ?, ?)",
                   {to_string(id), to_string(line.materialId), number(line.quantity, 3), number(line.unitPrice, 2)});
    return id;
}

string PurchaseRepository::lockStatus(long long id) {
    auto rows = Database::instance().query(
        "SELECT status FROM procurements WHERE procurement_id = ? FOR UPDATE", {to_string(id)});
    return rows.empty() ? "" : rows[0][0];
}

void PurchaseRepository::markReceived(long long id, const string& receivedDate, long long userId) {
    Database::instance().execute(
        "UPDATE procurements SET status = 'Received', received_date = ?, received_by = ? WHERE procurement_id = ?",
        {receivedDate, to_string(userId), to_string(id)});
}

void PurchaseRepository::markCancelled(long long id) {
    Database::instance().execute(
        "UPDATE procurements SET status = 'Cancelled' WHERE procurement_id = ?", {to_string(id)});
}
