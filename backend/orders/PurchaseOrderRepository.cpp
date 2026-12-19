#include "orders/PurchaseOrderRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string decimal(double value) {
        char text[32];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }

    const string ORDER_SQL =
        "SELECT po.po_id, po.buyer_id, b.name, COALESCE(b.country, ''), po.po_number, COALESCE(po.inquiry_id, 0), s.style_no, i.style_name, "
        "d.garment, d.fabric, d.color_name, d.color_hex, DATE_FORMAT(po.order_date, '%Y-%m-%d'), "
        "COALESCE(DATE_FORMAT(po.delivery_date, '%Y-%m-%d'), ''), po.status, "
        "(SELECT COALESCE(SUM(pi.quantity), 0) FROM po_items pi WHERE pi.style_id = s.style_id), "
        "s.unit_price, po.total_amount, "
        "(SELECT COUNT(*) FROM samples sm WHERE sm.style_id = s.style_id AND sm.status = 'Submitted'), "
        "(SELECT COALESCE(SUM(pi.extra_qty), 0) FROM po_items pi WHERE pi.style_id = s.style_id), "
        "COALESCE(po.cancel_reason, ''), COALESCE(DATE_FORMAT(po.cancelled_at, '%Y-%m-%d %H:%i'), '') "
        "FROM purchase_orders po "
        "JOIN po_styles s ON s.po_id = po.po_id "
        "JOIN inquiries i ON i.inquiry_id = po.inquiry_id "
        "JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id "
        "JOIN buyers b ON b.buyer_id = po.buyer_id ";

    OrderSummary toOrderSummary(const vector<string>& row) {
        OrderSummary order;
        order.id           = stoll(row[0]);
        order.buyerId      = stoll(row[1]);
        order.buyerName    = row[2];
        order.buyerCountry = row[3];
        order.poNumber     = row[4];
        order.inquiryId    = stoll(row[5]);
        order.styleNo      = row[6];
        order.styleName    = row[7];
        order.garment      = row[8];
        order.fabric       = row[9];
        order.colorName    = row[10];
        order.colorHex     = row[11];
        order.orderDate    = row[12];
        order.deliveryDate = row[13];
        order.status       = row[14];
        order.quantity     = stoll(row[15]);
        order.unitPrice    = stod(row[16]);
        order.total        = stod(row[17]);
        order.samplesToReview = stoi(row[18]);
        order.extra        = stoll(row[19]);
        order.cancelReason = row[20];
        order.cancelledAt  = row[21];
        return order;
    }
}

long long PurchaseOrderRepository::create(const NewPurchaseOrder& order) {
    Database& db = Database::instance();

    long long pieces = 0;
    for (const OrderLine& line : order.lines) pieces += line.quantity;

    long long poId = db.execute(
        "INSERT INTO purchase_orders (buyer_id, inquiry_id, quotation_id, po_number, order_date, delivery_date, "
        "currency, total_amount, status) VALUES (?, ?, ?, ?, CURDATE(), NULLIF(?, ''), 'BDT', ?, 'Confirmed')",
        {to_string(order.buyerId), to_string(order.inquiryId), to_string(order.quotationId),
         order.poNumber, order.deliveryDate, decimal(order.unitPrice * pieces)});
    string po = to_string(poId);

    long long styleId = db.execute(
        "INSERT INTO po_styles (po_id, style_no, description, unit_price) VALUES (?, ?, ?, ?)",
        {po, order.styleNo, order.description, decimal(order.unitPrice)});

    for (const OrderLine& line : order.lines) {
        db.execute("INSERT INTO po_items (style_id, color, size, quantity, extra_qty) VALUES (?, ?, ?, ?, ?)",
                   {to_string(styleId), order.color, line.size, to_string(line.quantity),
                    to_string(line.extra)});
    }

    db.execute("INSERT INTO order_status_history (po_id, changed_by, from_status, to_status) "
               "VALUES (?, ?, NULL, 'Confirmed')",
               {po, to_string(order.createdBy)});
    return poId;
}

vector<OrderSummary> PurchaseOrderRepository::listForBuyer(long long buyerId) {
    vector<OrderSummary> list;
    auto rows = Database::instance().query(
        ORDER_SQL + "WHERE po.buyer_id = ? ORDER BY po.po_id DESC", {to_string(buyerId)});
    for (const auto& row : rows) list.push_back(toOrderSummary(row));
    return list;
}

optional<OrderSummary> PurchaseOrderRepository::findForBuyer(long long buyerId, long long poId) {
    auto rows = Database::instance().query(
        ORDER_SQL + "WHERE po.buyer_id = ? AND po.po_id = ?",
        {to_string(buyerId), to_string(poId)});
    if (rows.empty()) return nullopt;
    return toOrderSummary(rows[0]);
}

vector<OrderLine> PurchaseOrderRepository::linesOf(long long poId) {
    vector<OrderLine> lines;
    auto rows = Database::instance().query(
        "SELECT pi.size, pi.quantity, pi.extra_qty FROM po_items pi JOIN po_styles s ON s.style_id = pi.style_id "
        "WHERE s.po_id = ? ORDER BY pi.po_item_id", {to_string(poId)});
    for (const auto& row : rows) lines.push_back({row[0], stoll(row[1]), stoll(row[2])});
    return lines;
}

vector<StatusChange> PurchaseOrderRepository::historyOf(long long poId) {
    vector<StatusChange> history;
    auto rows = Database::instance().query(
        "SELECT h.to_status, DATE_FORMAT(h.changed_at, '%Y-%m-%d %H:%i'), u.full_name "
        "FROM order_status_history h JOIN users u ON u.user_id = h.changed_by "
        "WHERE h.po_id = ? ORDER BY h.changed_at, h.history_id", {to_string(poId)});
    for (const auto& row : rows) history.push_back({row[0], row[1], row[2]});
    return history;
}

vector<OrderSummary> PurchaseOrderRepository::listAll(const string& status) {
    vector<OrderSummary> list;
    auto rows = status.empty()
        ? Database::instance().query(ORDER_SQL + "ORDER BY po.po_id DESC")
        : Database::instance().query(ORDER_SQL + "WHERE po.status = ? ORDER BY po.po_id DESC", {status});
    for (const auto& row : rows) list.push_back(toOrderSummary(row));
    return list;
}

optional<OrderSummary> PurchaseOrderRepository::findById(long long poId) {
    auto rows = Database::instance().query(ORDER_SQL + "WHERE po.po_id = ?", {to_string(poId)});
    if (rows.empty()) return nullopt;
    return toOrderSummary(rows[0]);
}

void PurchaseOrderRepository::updateStatus(long long poId, const string& fromStatus,
                                           const string& toStatus, long long changedBy) {
    Database& db = Database::instance();
    db.execute("UPDATE purchase_orders SET status = ? WHERE po_id = ?", {toStatus, to_string(poId)});
    db.execute("INSERT INTO order_status_history (po_id, changed_by, from_status, to_status) VALUES (?, ?, ?, ?)",
               {to_string(poId), to_string(changedBy), fromStatus, toStatus});
}

void PurchaseOrderRepository::saveCancelReason(long long poId, const string& reason) {
    Database::instance().execute("UPDATE purchase_orders SET cancel_reason = ?, cancelled_at = NOW() WHERE po_id = ?",
                                 {reason, to_string(poId)});
}

void PurchaseOrderRepository::updateDeliveryDate(long long poId, const string& deliveryDate) {
    Database::instance().execute("UPDATE purchase_orders SET delivery_date = ? WHERE po_id = ?",
                                 {deliveryDate, to_string(poId)});
}
