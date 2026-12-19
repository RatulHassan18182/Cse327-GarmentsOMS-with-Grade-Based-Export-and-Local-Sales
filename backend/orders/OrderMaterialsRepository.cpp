#include "orders/OrderMaterialsRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value, int places) {
        char text[40];
        snprintf(text, sizeof text, "%.*f", places, value);
        return text;
    }

    const string ROW_SQL =
        "SELECT s.po_id, m.material_id, m.name, m.unit, m.category, m.is_active, bi.qty_per_piece, bi.wastage_pct, "
        "(SELECT COALESCE(SUM(pi.quantity + pi.extra_qty), 0) FROM po_items pi WHERE pi.style_id = s.style_id), "
        "COALESCE(st.qty_on_hand, 0), "
        "(SELECT COALESCE(SUM(i.quantity), 0) FROM procurement_items i "
        "   JOIN procurements p ON p.procurement_id = i.procurement_id "
        "   WHERE i.material_id = m.material_id AND p.status = 'Ordered'), "
        "(SELECT COALESCE(SUM(t.quantity), 0) FROM stock_transactions t "
        "   WHERE t.po_id = s.po_id AND t.material_id = m.material_id AND t.txn_type = 'OUT') "
        "FROM bom_items bi "
        "JOIN boms b ON b.bom_id = bi.bom_id "
        "JOIN po_styles s ON s.style_id = b.style_id "
        "JOIN materials m ON m.material_id = bi.material_id "
        "LEFT JOIN store_stock st ON st.material_id = m.material_id ";

    OrderMaterialRow toRow(const vector<string>& row) {
        OrderMaterialRow r;
        r.poId        = stoll(row[0]);
        r.materialId  = stoll(row[1]);
        r.name        = row[2];
        r.unit        = row[3];
        r.category    = row[4];
        r.isActive    = row[5] == "1";
        r.qtyPerPiece = stod(row[6]);
        r.wastagePct  = stod(row[7]);
        r.pieces      = stoll(row[8]);
        r.onHand      = stod(row[9]);
        r.onOrder     = stod(row[10]);
        r.issued      = stod(row[11]);
        return r;
    }
}

vector<OrderMaterialRow> OrderMaterialsRepository::rows(long long poId) {
    vector<OrderMaterialRow> list;
    string order = "ORDER BY s.po_id, FIELD(m.category, 'Fabric', 'Trim', 'Packaging', 'Other'), m.name";
    auto rows = poId == 0
        ? Database::instance().query(ROW_SQL + order)
        : Database::instance().query(ROW_SQL + "WHERE s.po_id = ? " + order, {to_string(poId)});
    for (const auto& row : rows) list.push_back(toRow(row));
    return list;
}

vector<OrderMaterialRow> OrderMaterialsRepository::issuedOffList(long long poId) {
    vector<OrderMaterialRow> list;
    auto rows = Database::instance().query(
        "SELECT m.material_id, m.name, m.unit, SUM(t.quantity) FROM stock_transactions t "
        "JOIN materials m ON m.material_id = t.material_id "
        "WHERE t.po_id = ? AND t.txn_type = 'OUT' AND t.material_id NOT IN ("
        "  SELECT bi.material_id FROM bom_items bi JOIN boms b ON b.bom_id = bi.bom_id "
        "  JOIN po_styles s ON s.style_id = b.style_id WHERE s.po_id = ?) "
        "GROUP BY m.material_id, m.name, m.unit",
        {to_string(poId), to_string(poId)});
    for (const auto& row : rows) {
        OrderMaterialRow r;
        r.poId = poId;
        r.materialId = stoll(row[0]);
        r.name = row[1];
        r.unit = row[2];
        r.issued = stod(row[3]);
        list.push_back(r);
    }
    return list;
}

long long OrderMaterialsRepository::styleIdOf(long long poId) {
    auto rows = Database::instance().query("SELECT style_id FROM po_styles WHERE po_id = ? ORDER BY style_id LIMIT 1",
                                           {to_string(poId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

long long OrderMaterialsRepository::bomIdOf(long long styleId) {
    auto rows = Database::instance().query("SELECT bom_id FROM boms WHERE style_id = ? ORDER BY version DESC LIMIT 1",
                                           {to_string(styleId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

long long OrderMaterialsRepository::createBom(long long styleId) {
    return Database::instance().execute("INSERT INTO boms (style_id, version, created_on) VALUES (?, 1, CURDATE())",
                                        {to_string(styleId)});
}

void OrderMaterialsRepository::replaceLines(long long bomId, const vector<BomLine>& lines) {
    Database& db = Database::instance();
    db.execute("DELETE FROM bom_items WHERE bom_id = ?", {to_string(bomId)});
    for (const BomLine& line : lines)
        db.execute("INSERT INTO bom_items (bom_id, material_id, qty_per_piece, wastage_pct) VALUES (?, ?, ?, ?)",
                   {to_string(bomId), to_string(line.materialId), number(line.qtyPerPiece, 4),
                    number(line.wastagePct, 2)});
}
