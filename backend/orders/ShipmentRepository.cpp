#include "orders/ShipmentRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string number(double value, int places) {
        char text[40];
        snprintf(text, sizeof text, "%.*f", places, value);
        return text;
    }

    const string SHIPMENT_SQL =
        "SELECT sh.shipment_id, sh.po_id, sh.status, COALESCE(sh.mode, ''), COALESCE(sh.carrier, ''), "
        "COALESCE(sh.tracking_no, ''), COALESCE(sh.destination, ''), "
        "COALESCE(DATE_FORMAT(sh.ship_date, '%Y-%m-%d'), ''), COALESCE(DATE_FORMAT(sh.delivered_date, '%Y-%m-%d'), ''), "
        "cu.full_name, COALESCE(su.full_name, ''), "
        "COALESCE(pl.packing_list_id, 0), COALESCE(pl.pcs_per_carton, 0), COALESCE(pl.kg_per_piece, 0) "
        "FROM shipments sh "
        "JOIN users cu ON cu.user_id = sh.created_by "
        "LEFT JOIN users su ON su.user_id = sh.shipped_by "
        "LEFT JOIN packing_lists pl ON pl.shipment_id = sh.shipment_id ";

    Shipment toShipment(const vector<string>& row) {
        Shipment s;
        s.id            = stoll(row[0]);
        s.poId          = stoll(row[1]);
        s.status        = row[2];
        s.mode          = row[3];
        s.carrier       = row[4];
        s.trackingNo    = row[5];
        s.destination   = row[6];
        s.shipDate      = row[7];
        s.deliveredDate = row[8];
        s.createdBy     = row[9];
        s.shippedBy     = row[10];
        s.packingListId = stoll(row[11]);
        s.pcsPerCarton  = stoll(row[12]);
        s.kgPerPiece    = stod(row[13]);
        return s;
    }
}

vector<ExportSize> ShipmentRepository::exportSizes(long long poId) {
    vector<ExportSize> list;
    auto rows = Database::instance().query(
        "SELECT pi.po_item_id, pi.size, pi.quantity, "
        "(SELECT COUNT(*) FROM graded_items g WHERE g.po_item_id = pi.po_item_id AND g.destination = 'EXPORT'), "
        "(SELECT COUNT(*) FROM graded_items g WHERE g.po_item_id = pi.po_item_id AND g.destination = 'SURPLUS') "
        "FROM po_items pi JOIN po_styles s ON s.style_id = pi.style_id "
        "WHERE s.po_id = ? ORDER BY pi.po_item_id",
        {to_string(poId)});
    for (const auto& row : rows) {
        // row[3] = all A1 pieces; the buyer gets at most what they ordered, the rest are spare
        long long ordered = stoll(row[2]), a1 = stoll(row[3]);
        long long toShip = a1 < ordered ? a1 : ordered;
        list.push_back({stoll(row[0]), row[1], ordered, toShip, stoll(row[4]), a1 - toShip});
    }
    return list;
}

optional<Shipment> ShipmentRepository::findByOrder(long long poId) {
    Database& db = Database::instance();
    auto rows = db.query(SHIPMENT_SQL + "WHERE sh.po_id = ?", {to_string(poId)});
    if (rows.empty()) return nullopt;
    Shipment shipment = toShipment(rows[0]);
    if (shipment.packingListId) {
        auto cartons = db.query(
            "SELECT c.carton_id, c.carton_no, ci.po_item_id, pi.size, ci.quantity, COALESCE(c.gross_weight, 0) "
            "FROM cartons c "
            "JOIN carton_items ci ON ci.carton_id = c.carton_id "
            "JOIN po_items pi ON pi.po_item_id = ci.po_item_id "
            "WHERE c.packing_list_id = ? ORDER BY c.carton_no",
            {to_string(shipment.packingListId)});
        for (const auto& row : cartons)
            shipment.cartons.push_back({stoll(row[0]), row[1], stoll(row[2]), row[3], stoll(row[4]), stod(row[5])});
    }
    return shipment;
}

map<long long, ShipmentSummary> ShipmentRepository::summaries() {
    map<long long, ShipmentSummary> list;
    auto rows = Database::instance().query(
        "SELECT sh.po_id, sh.status, "
        "(SELECT COUNT(*) FROM cartons c JOIN packing_lists pl ON pl.packing_list_id = c.packing_list_id WHERE pl.shipment_id = sh.shipment_id), "
        "(SELECT COALESCE(SUM(ci.quantity), 0) FROM carton_items ci JOIN cartons c ON c.carton_id = ci.carton_id "
        "   JOIN packing_lists pl ON pl.packing_list_id = c.packing_list_id WHERE pl.shipment_id = sh.shipment_id) "
        "FROM shipments sh");
    for (const auto& row : rows) list[stoll(row[0])] = {row[1], stoll(row[2]), stoll(row[3])};
    return list;
}

optional<Shipment> ShipmentRepository::lockByOrder(long long poId) {
    auto rows = Database::instance().query("SELECT shipment_id FROM shipments WHERE po_id = ? FOR UPDATE",
                                           {to_string(poId)});
    if (rows.empty()) return nullopt;
    return findByOrder(poId);
}

long long ShipmentRepository::createShipment(long long poId, long long userId, const string& destination) {
    return Database::instance().execute(
        "INSERT INTO shipments (po_id, destination, status, created_by) VALUES (?, NULLIF(?, ''), 'Preparing', ?)",
        {to_string(poId), destination, to_string(userId)});
}

long long ShipmentRepository::createPackingList(long long shipmentId, long long pcsPerCarton, double kgPerPiece) {
    return Database::instance().execute(
        "INSERT INTO packing_lists (shipment_id, created_on, pcs_per_carton, kg_per_piece) VALUES (?, CURDATE(), ?, ?)",
        {to_string(shipmentId), to_string(pcsPerCarton), number(kgPerPiece, 3)});
}

void ShipmentRepository::deletePackingList(long long shipmentId) {
    // Cartons and their items go with it (ON DELETE CASCADE)
    Database::instance().execute("DELETE FROM packing_lists WHERE shipment_id = ?", {to_string(shipmentId)});
}

long long ShipmentRepository::addCarton(long long packingListId, const string& cartonNo, double grossWeight) {
    return Database::instance().execute(
        "INSERT INTO cartons (packing_list_id, carton_no, gross_weight) VALUES (?, ?, ?)",
        {to_string(packingListId), cartonNo, number(grossWeight, 2)});
}

void ShipmentRepository::addCartonItem(long long cartonId, long long poItemId, long long pieces) {
    Database::instance().execute(
        "INSERT INTO carton_items (carton_id, po_item_id, quantity) VALUES (?, ?, ?)",
        {to_string(cartonId), to_string(poItemId), to_string(pieces)});
}

void ShipmentRepository::markShipped(long long shipmentId, const string& mode, const string& carrier,
                                     const string& trackingNo, const string& destination,
                                     const string& shipDate, long long userId) {
    Database::instance().execute(
        "UPDATE shipments SET status = 'Shipped', mode = ?, carrier = ?, tracking_no = NULLIF(?, ''), "
        "destination = ?, ship_date = ?, shipped_by = ? WHERE shipment_id = ?",
        {mode, carrier, trackingNo, destination, shipDate, to_string(userId), to_string(shipmentId)});
}

long long ShipmentRepository::markExportPiecesShipped(long long poId, long long shipmentId) {
    Database& db = Database::instance();
    auto packed = db.query(
        "SELECT ci.po_item_id, SUM(ci.quantity) FROM carton_items ci "
        "JOIN cartons c ON c.carton_id = ci.carton_id "
        "JOIN packing_lists pl ON pl.packing_list_id = c.packing_list_id "
        "JOIN po_items pi ON pi.po_item_id = ci.po_item_id JOIN po_styles s ON s.style_id = pi.style_id "
        "WHERE pl.shipment_id = ? AND s.po_id = ? GROUP BY ci.po_item_id",
        {to_string(shipmentId), to_string(poId)});
    long long shipped = 0;
    for (const auto& row : packed) {
        long long pieces = stoll(row[1]);
        // LIMIT takes a number we worked out ourselves (not user text)
        db.execute(
            "UPDATE graded_items SET status = 'SHIPPED' "
            "WHERE po_item_id = ? AND destination = 'EXPORT' AND status = 'AVAILABLE' "
            "ORDER BY item_id LIMIT " + to_string(pieces),
            {row[0]});
        shipped += pieces;
    }
    return shipped;
}

void ShipmentRepository::markDelivered(long long shipmentId, const string& deliveredDate) {
    Database::instance().execute(
        "UPDATE shipments SET status = 'Delivered', delivered_date = ? WHERE shipment_id = ?",
        {deliveredDate, to_string(shipmentId)});
}
