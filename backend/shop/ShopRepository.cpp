#include "shop/ShopRepository.h"

#include "core/Database.h"

using namespace std;

namespace {
    const string PIECE_JOINS =
        "FROM graded_items g "
        "JOIN po_items pi ON pi.po_item_id = g.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id "
        "JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id ";

    // Pieces the shop can sell right now: A2/B/C pieces, and A1 pieces nobody will ship: the spares of an
    // order that has shipped (the buyer got what they ordered), or every A1 piece of a cancelled order.
    const string FOR_SALE =
        "g.status = 'AVAILABLE' AND (g.destination = 'SURPLUS' OR po.status IN ('Shipped', 'Closed', 'Cancelled')) ";
}

vector<ShopProduct> ShopRepository::products() {
    vector<ShopProduct> list;
    auto rows = Database::instance().query(
        "SELECT s.style_id, g.grade_code, COALESCE(gr.description, ''), d.garment, d.fabric, d.color_name, d.color_hex, "
        "MIN(g.final_price), MAX(g.base_price), COUNT(*) " + PIECE_JOINS +
        "JOIN grades gr ON gr.grade_code = g.grade_code "
        "WHERE " + FOR_SALE +
        "GROUP BY s.style_id, g.grade_code, gr.description, d.garment, d.fabric, d.color_name, d.color_hex "
        "ORDER BY MIN(g.item_id) DESC");
    for (const auto& r : rows)
        list.push_back({stoll(r[0]), r[1], r[2], r[3], r[4], r[5], r[6], stod(r[7]), stod(r[8]), stoll(r[9])});
    return list;
}

vector<ShopProduct> ShopRepository::productsOfOrder(long long poId) {
    vector<ShopProduct> list;
    auto rows = Database::instance().query(
        "SELECT s.style_id, g.grade_code, COALESCE(gr.description, ''), d.garment, d.fabric, d.color_name, d.color_hex, "
        "MIN(g.final_price), MAX(g.base_price), COUNT(*) " + PIECE_JOINS +
        "JOIN grades gr ON gr.grade_code = g.grade_code "
        "WHERE po.po_id = ? AND " + FOR_SALE +
        "GROUP BY s.style_id, g.grade_code, gr.description, d.garment, d.fabric, d.color_name, d.color_hex "
        "ORDER BY g.grade_code", {to_string(poId)});
    for (const auto& r : rows)
        list.push_back({stoll(r[0]), r[1], r[2], r[3], r[4], r[5], r[6], stod(r[7]), stod(r[8]), stoll(r[9])});
    return list;
}

map<string, double> ShopRepository::gradePercents() {
    map<string, double> list;
    for (const auto& r : Database::instance().query("SELECT grade_code, price_percent FROM pricing_rules"))
        list[r[0]] = stod(r[1]);
    return list;
}

vector<ShopSize> ShopRepository::sizes() {
    vector<ShopSize> list;
    auto rows = Database::instance().query(
        "SELECT s.style_id, g.grade_code, pi.po_item_id, pi.size, COUNT(*) " + PIECE_JOINS +
        "WHERE " + FOR_SALE +
        "GROUP BY s.style_id, g.grade_code, pi.po_item_id, pi.size ORDER BY pi.po_item_id");
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1], stoll(r[2]), r[3], stoll(r[4])});
    return list;
}

vector<ShopDefect> ShopRepository::defects(long long styleId, const string& grade) {
    vector<ShopDefect> list;
    auto rows = Database::instance().query(
        "SELECT dt.name, dt.severity, COUNT(*) FROM item_defects idf "
        "JOIN defect_types dt ON dt.defect_type_id = idf.defect_type_id "
        "JOIN graded_items g ON g.item_id = idf.item_id "
        "JOIN po_items pi ON pi.po_item_id = g.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id JOIN purchase_orders po ON po.po_id = s.po_id "
        "WHERE pi.style_id = ? AND g.grade_code = ? AND " + FOR_SALE +
        "GROUP BY dt.name, dt.severity ORDER BY COUNT(*) DESC",
        {to_string(styleId), grade});
    for (const auto& r : rows) list.push_back({r[0], r[1], stoll(r[2])});
    return list;
}

long long ShopRepository::customerIdOf(long long userId) {
    auto rows = Database::instance().query("SELECT customer_id FROM customers WHERE user_id = ?", {to_string(userId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

long long ShopRepository::cartIdOf(long long customerId) {
    Database& db = Database::instance();
    auto rows = db.query("SELECT cart_id FROM carts WHERE customer_id = ?", {to_string(customerId)});
    if (!rows.empty()) return stoll(rows[0][0]);
    return db.execute("INSERT INTO carts (customer_id) VALUES (?)", {to_string(customerId)});
}

vector<CartPiece> ShopRepository::cartPieces(long long cartId) {
    vector<CartPiece> list;
    auto rows = Database::instance().query(
        "SELECT g.item_id, g.status, s.style_id, g.grade_code, pi.po_item_id, pi.size, d.garment, d.fabric, "
        "d.color_name, d.color_hex, g.final_price, g.base_price "
        "FROM cart_items ci JOIN graded_items g ON g.item_id = ci.item_id "
        "JOIN po_items pi ON pi.po_item_id = g.po_item_id "
        "JOIN po_styles s ON s.style_id = pi.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id "
        "JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id "
        "WHERE ci.cart_id = ? ORDER BY ci.added_at, ci.cart_item_id",
        {to_string(cartId)});
    for (const auto& r : rows) {
        CartPiece p;
        p.itemId = stoll(r[0]);
        p.status = r[1];
        p.styleId = stoll(r[2]);
        p.grade = r[3];
        p.poItemId = stoll(r[4]);
        p.size = r[5];
        p.garment = r[6];
        p.fabric = r[7];
        p.colorName = r[8];
        p.colorHex = r[9];
        p.price = stod(r[10]);
        p.regularPrice = stod(r[11]);
        list.push_back(p);
    }
    return list;
}

vector<long long> ShopRepository::pickAvailable(long long poItemId, const string& grade, long long cartId,
                                                     long long count) {
    vector<long long> ids;
    auto rows = Database::instance().query(
        "SELECT g.item_id " + PIECE_JOINS +
        "WHERE g.po_item_id = ? AND g.grade_code = ? AND " + FOR_SALE +
        "AND g.item_id NOT IN (SELECT item_id FROM cart_items WHERE cart_id = ?) "
        "ORDER BY g.item_id LIMIT " + to_string(count),
        {to_string(poItemId), grade, to_string(cartId)});
    for (const auto& r : rows) ids.push_back(stoll(r[0]));
    return ids;
}

void ShopRepository::addToCart(long long cartId, long long itemId) {
    Database::instance().execute("INSERT IGNORE INTO cart_items (cart_id, item_id) VALUES (?, ?)",
                                 {to_string(cartId), to_string(itemId)});
}

void ShopRepository::removeFromCart(long long cartId, long long itemId) {
    Database::instance().execute("DELETE FROM cart_items WHERE cart_id = ? AND item_id = ?",
                                 {to_string(cartId), to_string(itemId)});
}
