#include "store/StoreRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value, int places) {
        char text[40];
        snprintf(text, sizeof text, "%.*f", places, value);
        return text;
    }

    const string MATERIAL_SQL =
        "SELECT m.material_id, m.name, m.category, m.unit, m.unit_price, COALESCE(m.supplier_id, 0), "
        "COALESCE(s.name, ''), m.is_active, COALESCE(st.qty_on_hand, 0), COALESCE(st.reorder_level, 0), "
        "(SELECT COALESCE(SUM(i.quantity), 0) FROM procurement_items i "
        "   JOIN procurements p ON p.procurement_id = i.procurement_id "
        "   WHERE i.material_id = m.material_id AND p.status = 'Ordered') "
        "FROM materials m "
        "LEFT JOIN suppliers s ON s.supplier_id = m.supplier_id "
        "LEFT JOIN store_stock st ON st.material_id = m.material_id ";

    Material toMaterial(const vector<string>& row) {
        Material m;
        m.id           = stoll(row[0]);
        m.name         = row[1];
        m.category     = row[2];
        m.unit         = row[3];
        m.unitPrice    = stod(row[4]);
        m.supplierId   = stoll(row[5]);
        m.supplierName = row[6];
        m.isActive     = row[7] == "1";
        m.onHand       = stod(row[8]);
        m.reorderLevel = stod(row[9]);
        m.onOrder      = stod(row[10]);
        return m;
    }

    const string SUPPLIER_SQL =
        "SELECT s.supplier_id, s.name, COALESCE(s.contact, ''), COALESCE(s.phone, ''), COALESCE(s.address, ''), "
        "s.is_active, (SELECT COUNT(*) FROM materials m WHERE m.supplier_id = s.supplier_id) "
        "FROM suppliers s ";

    Supplier toSupplier(const vector<string>& row) {
        return {stoll(row[0]), row[1], row[2], row[3], row[4], row[5] == "1", stoll(row[6])};
    }
}

vector<Material> StoreRepository::materials() {
    vector<Material> list;
    auto rows = Database::instance().query(MATERIAL_SQL +
        "ORDER BY FIELD(m.category, 'Fabric', 'Trim', 'Packaging', 'Other'), m.name");
    for (const auto& row : rows) list.push_back(toMaterial(row));
    return list;
}

optional<Material> StoreRepository::findMaterial(long long id) {
    auto rows = Database::instance().query(MATERIAL_SQL + "WHERE m.material_id = ?", {to_string(id)});
    if (rows.empty()) return nullopt;
    return toMaterial(rows[0]);
}

vector<Material> StoreRepository::materialsOfSupplier(long long supplierId) {
    vector<Material> list;
    auto rows = Database::instance().query(MATERIAL_SQL + "WHERE m.supplier_id = ? ORDER BY m.name",
                                           {to_string(supplierId)});
    for (const auto& row : rows) list.push_back(toMaterial(row));
    return list;
}

bool StoreRepository::materialNameTaken(const string& name, long long exceptId) {
    // The table's collation ignores upper/lower case, so "Polybag" = "polybag"
    auto rows = Database::instance().query("SELECT 1 FROM materials WHERE name = ? AND material_id <> ? LIMIT 1",
                                           {name, to_string(exceptId)});
    return !rows.empty();
}

long long StoreRepository::createMaterial(const MaterialForm& form) {
    Database& db = Database::instance();
    long long id = db.execute(
        "INSERT INTO materials (supplier_id, name, category, unit, unit_price, is_active) "
        "VALUES (NULLIF(?, '0'), ?, ?, ?, ?, ?)",
        {to_string(form.supplierId), form.name, form.category, form.unit, number(form.unitPrice, 2),
         form.isActive ? "1" : "0"});
    db.execute("INSERT INTO store_stock (material_id, qty_on_hand, reorder_level) VALUES (?, 0, ?)",
               {to_string(id), number(form.reorderLevel, 3)});
    return id;
}

void StoreRepository::updateMaterial(long long id, const MaterialForm& form) {
    Database& db = Database::instance();
    db.execute(
        "UPDATE materials SET supplier_id = NULLIF(?, '0'), name = ?, category = ?, unit = ?, unit_price = ?, is_active = ? "
        "WHERE material_id = ?",
        {to_string(form.supplierId), form.name, form.category, form.unit, number(form.unitPrice, 2),
         form.isActive ? "1" : "0", to_string(id)});
    db.execute("UPDATE store_stock SET reorder_level = ? WHERE material_id = ?",
               {number(form.reorderLevel, 3), to_string(id)});
}

vector<StockMove> StoreRepository::movesOf(long long materialId, int limit) {
    vector<StockMove> list;
    auto rows = Database::instance().query(
        "SELECT t.txn_id, t.txn_type, t.quantity, COALESCE(t.note, ''), COALESCE(po.po_number, ''), "
        "DATE_FORMAT(t.txn_date, '%Y-%m-%d %H:%i'), u.full_name "
        "FROM stock_transactions t "
        "JOIN users u ON u.user_id = t.user_id "
        "LEFT JOIN purchase_orders po ON po.po_id = t.po_id "
        "WHERE t.material_id = ? ORDER BY t.txn_date DESC, t.txn_id DESC LIMIT " + to_string(limit),
        {to_string(materialId)});
    for (const auto& row : rows)
        list.push_back({stoll(row[0]), row[1], stod(row[2]), row[3], row[4], row[5], row[6]});
    return list;
}

double StoreRepository::lockStock(long long materialId) {
    auto rows = Database::instance().query(
        "SELECT qty_on_hand FROM store_stock WHERE material_id = ? FOR UPDATE", {to_string(materialId)});
    return rows.empty() ? 0 : stod(rows[0][0]);
}

void StoreRepository::addMove(long long materialId, long long poId, long long userId, const string& type,
                              double quantity, const string& note) {
    Database& db = Database::instance();
    db.execute(
        "INSERT INTO stock_transactions (material_id, po_id, user_id, txn_type, quantity, note) "
        "VALUES (?, NULLIF(?, '0'), ?, ?, ?, NULLIF(?, ''))",
        {to_string(materialId), to_string(poId), to_string(userId), type, number(quantity, 3), note});
    db.execute(string("UPDATE store_stock SET qty_on_hand = qty_on_hand ") + (type == "IN" ? "+" : "-") +
               " ? WHERE material_id = ?",
               {number(quantity, 3), to_string(materialId)});
}

vector<Supplier> StoreRepository::suppliers() {
    vector<Supplier> list;
    for (const auto& row : Database::instance().query(SUPPLIER_SQL + "ORDER BY s.is_active DESC, s.name"))
        list.push_back(toSupplier(row));
    return list;
}

optional<Supplier> StoreRepository::findSupplier(long long id) {
    auto rows = Database::instance().query(SUPPLIER_SQL + "WHERE s.supplier_id = ?", {to_string(id)});
    if (rows.empty()) return nullopt;
    return toSupplier(rows[0]);
}

bool StoreRepository::supplierNameTaken(const string& name, long long exceptId) {
    auto rows = Database::instance().query("SELECT 1 FROM suppliers WHERE name = ? AND supplier_id <> ? LIMIT 1",
                                           {name, to_string(exceptId)});
    return !rows.empty();
}

long long StoreRepository::createSupplier(const Supplier& supplier) {
    return Database::instance().execute(
        "INSERT INTO suppliers (name, contact, phone, address, is_active) "
        "VALUES (?, NULLIF(?, ''), NULLIF(?, ''), NULLIF(?, ''), ?)",
        {supplier.name, supplier.contact, supplier.phone, supplier.address, supplier.isActive ? "1" : "0"});
}

void StoreRepository::updateSupplier(const Supplier& supplier) {
    Database::instance().execute(
        "UPDATE suppliers SET name = ?, contact = NULLIF(?, ''), phone = NULLIF(?, ''), address = NULLIF(?, ''), is_active = ? "
        "WHERE supplier_id = ?",
        {supplier.name, supplier.contact, supplier.phone, supplier.address, supplier.isActive ? "1" : "0",
         to_string(supplier.id)});
}
