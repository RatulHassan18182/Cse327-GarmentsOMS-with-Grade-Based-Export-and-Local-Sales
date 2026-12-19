#include "shop/CheckoutRepository.h"

#include <cstdio>

#include "core/Database.h"

using namespace std;

namespace {
    string money(double value) {
        char text[40];
        snprintf(text, sizeof text, "%.2f", value);
        return text;
    }

    const string ORDER_SQL =
        "SELECT o.local_order_id, o.customer_id, o.recipient_name, o.phone, COALESCE(o.district, ''), o.shipping_address, "
        "DATE_FORMAT(o.order_date, '%Y-%m-%d %H:%i'), o.delivery_type, o.subtotal, o.vat, o.delivery_charge, o.express_fee, "
        "o.total, COALESCE(pm.name, ''), o.status, o.delivery_status, COALESCE(o.tracking_code, ''), "
        "COALESCE(DATE_FORMAT(o.delivered_at, '%Y-%m-%d %H:%i'), ''), COALESCE(DATE_FORMAT(o.cancelled_at, '%Y-%m-%d %H:%i'), ''), "
        "(SELECT COUNT(*) FROM local_order_items li WHERE li.local_order_id = o.local_order_id), "
        "COALESCE(o.courier, ''), COALESCE(DATE_FORMAT(o.dispatched_at, '%Y-%m-%d %H:%i'), ''), COALESCE(o.cancel_reason, ''), "
        "cu.name "
        "FROM local_orders o LEFT JOIN payment_methods pm ON pm.method_id = o.payment_method_id "
        "JOIN customers cu ON cu.customer_id = o.customer_id ";

    LocalOrder toOrder(const vector<string>& r) {
        LocalOrder o;
        o.id = stoll(r[0]);
        o.number = CheckoutRepository::numberOf(o.id);
        o.customerId = stoll(r[1]);
        o.recipientName = r[2];
        o.phone = r[3];
        o.district = r[4];
        o.address = r[5];
        o.orderedAt = r[6];
        o.deliveryType = r[7];
        o.subtotal = stod(r[8]);
        o.vat = stod(r[9]);
        o.deliveryCharge = stod(r[10]);
        o.expressFee = stod(r[11]);
        o.total = stod(r[12]);
        o.paymentMethod = r[13];
        o.status = r[14];
        o.deliveryStatus = r[15];
        o.trackingCode = r[16];
        o.deliveredAt = r[17];
        o.cancelledAt = r[18];
        o.pieces = stoll(r[19]);
        o.courier = r[20];
        o.dispatchedAt = r[21];
        o.cancelReason = r[22];
        o.customerName = r[23];
        return o;
    }
}

string CheckoutRepository::numberOf(long long id) {
    char text[24];
    snprintf(text, sizeof text, "SO-%04lld", id);
    return text;
}

optional<CustomerInfo> CheckoutRepository::customer(long long customerId) {
    auto rows = Database::instance().query(
        "SELECT customer_id, name, COALESCE(phone, ''), COALESCE(district, ''), COALESCE(address, '') "
        "FROM customers WHERE customer_id = ?", {to_string(customerId)});
    if (rows.empty()) return nullopt;
    return CustomerInfo{stoll(rows[0][0]), rows[0][1], rows[0][2], rows[0][3], rows[0][4]};
}

void CheckoutRepository::rememberDelivery(long long customerId, const string& phone, const string& district,
                                          const string& address) {
    Database::instance().execute("UPDATE customers SET phone = ?, district = ?, address = ? WHERE customer_id = ?",
                                 {phone, district, address, to_string(customerId)});
}

vector<LockedPiece> CheckoutRepository::lockCartPieces(long long cartId) {
    vector<LockedPiece> list;
    auto rows = Database::instance().query(
        "SELECT g.item_id, g.status, g.final_price FROM graded_items g "
        "JOIN cart_items ci ON ci.item_id = g.item_id "
        "WHERE ci.cart_id = ? ORDER BY g.item_id FOR UPDATE",
        {to_string(cartId)});
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1], stod(r[2])});
    return list;
}

void CheckoutRepository::removeFromCart(long long cartId, long long itemId) {
    Database::instance().execute("DELETE FROM cart_items WHERE cart_id = ? AND item_id = ?",
                                 {to_string(cartId), to_string(itemId)});
}

void CheckoutRepository::clearCart(long long cartId) {
    Database::instance().execute("DELETE FROM cart_items WHERE cart_id = ?", {to_string(cartId)});
}

int CheckoutRepository::methodId(const string& name) {
    auto rows = Database::instance().query("SELECT method_id FROM payment_methods WHERE name = ? AND is_active = TRUE", {name});
    return rows.empty() ? 0 : stoi(rows[0][0]);
}

long long CheckoutRepository::createOrder(const NewLocalOrder& o) {
    return Database::instance().execute(
        "INSERT INTO local_orders (customer_id, recipient_name, phone, shipping_address, district, delivery_type, "
        "subtotal, vat, delivery_charge, express_fee, payment_method_id, total, status, delivery_status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'Pending', 'Pending')",
        {to_string(o.customerId), o.recipientName, o.phone, o.address, o.district, o.deliveryType,
         money(o.subtotal), money(o.vat), money(o.deliveryCharge), money(o.expressFee),
         to_string(o.paymentMethodId), money(o.total)});
}

void CheckoutRepository::addOrderItem(long long orderId, long long itemId, double price) {
    // The UNIQUE(active_item_id) index refuses a piece that is in another live order
    Database::instance().execute(
        "INSERT INTO local_order_items (local_order_id, item_id, unit_price) VALUES (?, ?, ?)",
        {to_string(orderId), to_string(itemId), money(price)});
}

void CheckoutRepository::setPiecesStatus(long long orderId, const string& status) {
    Database::instance().execute(
        "UPDATE graded_items g JOIN local_order_items li ON li.item_id = g.item_id "
        "SET g.status = ? WHERE li.local_order_id = ? AND li.is_active = TRUE",
        {status, to_string(orderId)});
}

vector<LocalOrder> CheckoutRepository::ordersOf(long long customerId) {
    vector<LocalOrder> list;
    for (const auto& r : Database::instance().query(ORDER_SQL + "WHERE o.customer_id = ? ORDER BY o.local_order_id DESC",
                                                    {to_string(customerId)}))
        list.push_back(toOrder(r));
    return list;
}

optional<LocalOrder> CheckoutRepository::findForCustomer(long long customerId, long long orderId) {
    auto order = findById(orderId);
    if (!order || order->customerId != customerId) return nullopt;
    return order;
}

vector<LocalOrder> CheckoutRepository::allOrders() {
    vector<LocalOrder> list;
    for (const auto& r : Database::instance().query(ORDER_SQL + "ORDER BY o.local_order_id DESC")) list.push_back(toOrder(r));
    return list;
}

optional<LocalOrder> CheckoutRepository::findById(long long orderId) {
    Database& db = Database::instance();
    auto rows = db.query(ORDER_SQL + "WHERE o.local_order_id = ?", {to_string(orderId)});
    if (rows.empty()) return nullopt;
    LocalOrder order = toOrder(rows[0]);

    auto lines = db.query(
        "SELECT li.item_id, d.garment, d.fabric, d.color_name, d.color_hex, pi.size, g.grade_code, li.unit_price, li.is_active, "
        "po.po_number, s.style_no "
        "FROM local_order_items li JOIN graded_items g ON g.item_id = li.item_id "
        "JOIN po_items pi ON pi.po_item_id = g.po_item_id JOIN po_styles s ON s.style_id = pi.style_id "
        "JOIN purchase_orders po ON po.po_id = s.po_id JOIN inquiry_designs d ON d.inquiry_id = po.inquiry_id "
        "WHERE li.local_order_id = ? ORDER BY li.local_item_id",
        {to_string(orderId)});
    for (const auto& r : lines)
        order.lines.push_back({stoll(r[0]), r[1], r[2], r[3], r[4], r[5], r[6], stod(r[7]), r[8] == "1", r[9], r[10]});

    auto payments = db.query(
        "SELECT p.payment_id, pm.name, p.amount, COALESCE(p.txn_ref, ''), COALESCE(p.account_hint, ''), p.status, "
        "COALESCE(p.failure_reason, ''), COALESCE(DATE_FORMAT(p.paid_at, '%Y-%m-%d %H:%i'), ''), "
        "DATE_FORMAT(p.created_at, '%Y-%m-%d %H:%i') "
        "FROM payments p JOIN payment_methods pm ON pm.method_id = p.method_id "
        "WHERE p.local_order_id = ? ORDER BY p.payment_id DESC",
        {to_string(orderId)});
    for (const auto& r : payments)
        order.payments.push_back({stoll(r[0]), r[1], stod(r[2]), r[3], r[4], r[5], r[6], r[7], r[8]});

    auto invoice = db.query(
        "SELECT invoice_no, DATE_FORMAT(issued_at, '%Y-%m-%d %H:%i') FROM invoices "
        "WHERE local_order_id = ? AND market = 'LOCAL' AND status = 'Paid'",
        {to_string(orderId)});
    if (!invoice.empty()) {
        order.invoiceNo = invoice[0][0];
        order.invoiceDate = invoice[0][1];
    }
    return order;
}

optional<LocalOrder> CheckoutRepository::lockOrder(long long orderId) {
    auto rows = Database::instance().query(ORDER_SQL + "WHERE o.local_order_id = ? FOR UPDATE", {to_string(orderId)});
    if (rows.empty()) return nullopt;
    return toOrder(rows[0]);
}

long long CheckoutRepository::addPayment(long long orderId, int methodId, double amount, const string& txnRef,
                                         const string& accountHint, const string& status,
                                         const string& failureReason) {
    return Database::instance().execute(
        "INSERT INTO payments (local_order_id, method_id, amount, txn_ref, account_hint, status, failure_reason, paid_at) "
        "VALUES (?, ?, ?, NULLIF(?, ''), NULLIF(?, ''), ?, NULLIF(?, ''), IF(? = 'Success', NOW(), NULL))",
        {to_string(orderId), to_string(methodId), money(amount), txnRef, accountHint, status, failureReason, status});
}

void CheckoutRepository::setOrderStatus(long long orderId, const string& status) {
    Database::instance().execute("UPDATE local_orders SET status = ? WHERE local_order_id = ?", {status, to_string(orderId)});
}

void CheckoutRepository::setPaymentMethod(long long orderId, int methodId) {
    Database::instance().execute("UPDATE local_orders SET payment_method_id = ? WHERE local_order_id = ?",
                                 {to_string(methodId), to_string(orderId)});
}

void CheckoutRepository::cancelOrder(long long orderId) {
    Database& db = Database::instance();
    db.execute("UPDATE graded_items g JOIN local_order_items li ON li.item_id = g.item_id "
               "SET g.status = 'AVAILABLE' WHERE li.local_order_id = ? AND li.is_active = TRUE AND g.status = 'RESERVED'",
               {to_string(orderId)});
    db.execute("UPDATE local_order_items SET is_active = FALSE WHERE local_order_id = ?", {to_string(orderId)});
    db.execute("UPDATE local_orders SET status = 'Cancelled', cancelled_at = NOW() WHERE local_order_id = ?",
               {to_string(orderId)});
}

vector<long long> CheckoutRepository::unpaidOlderThan(int hours) {
    vector<long long> ids;
    auto rows = Database::instance().query(
        "SELECT lo.local_order_id FROM local_orders lo JOIN payment_methods pm ON pm.method_id = lo.payment_method_id "
        "WHERE lo.status = 'Pending' AND pm.name <> 'COD' AND lo.delivery_status = 'Pending' "
        "AND lo.order_date < NOW() - INTERVAL " + to_string(hours) + " HOUR ORDER BY lo.local_order_id");
    for (const auto& r : rows) ids.push_back(stoll(r[0]));
    return ids;
}

void CheckoutRepository::failPendingPayments(long long orderId, const string& reason) {
    Database::instance().execute(
        "UPDATE payments SET status = 'Failed', failure_reason = ? WHERE local_order_id = ? AND status = 'Pending'",
        {reason, to_string(orderId)});
}

void CheckoutRepository::createPaidInvoice(long long orderId, double amount) {
    char number[24];
    snprintf(number, sizeof number, "SINV-%04lld", orderId);
    Database::instance().execute(
        "INSERT INTO invoices (local_order_id, invoice_no, market, currency, amount, status) VALUES (?, ?, 'LOCAL', 'BDT', ?, 'Paid')",
        {to_string(orderId), number, money(amount)});
}

void CheckoutRepository::setCancelReason(long long orderId, const string& reason) {
    Database::instance().execute("UPDATE local_orders SET cancel_reason = NULLIF(?, '') WHERE local_order_id = ?",
                                 {reason, to_string(orderId)});
}

bool CheckoutRepository::trackingTaken(const string& code) {
    return !Database::instance().query("SELECT 1 FROM local_orders WHERE tracking_code = ? LIMIT 1", {code}).empty();
}

void CheckoutRepository::dispatch(long long orderId, const string& courier, const string& trackingCode) {
    Database::instance().execute(
        "UPDATE local_orders SET delivery_status = 'Dispatched', courier = ?, tracking_code = ?, dispatched_at = NOW() "
        "WHERE local_order_id = ?",
        {courier, trackingCode, to_string(orderId)});
}

void CheckoutRepository::setDeliveryStatus(long long orderId, const string& status) {
    Database::instance().execute("UPDATE local_orders SET delivery_status = ? WHERE local_order_id = ?",
                                 {status, to_string(orderId)});
}

void CheckoutRepository::markDelivered(long long orderId) {
    Database::instance().execute(
        "UPDATE local_orders SET delivery_status = 'Delivered', delivered_at = NOW(), status = 'Completed' WHERE local_order_id = ?",
        {to_string(orderId)});
}

void CheckoutRepository::confirmCashPayment(long long orderId, const string& txnRef) {
    Database::instance().execute(
        "UPDATE payments p JOIN payment_methods pm ON pm.method_id = p.method_id "
        "SET p.status = 'Success', p.paid_at = NOW(), p.txn_ref = ? "
        "WHERE p.local_order_id = ? AND pm.name = 'COD' AND p.status = 'Pending'",
        {txnRef, to_string(orderId)});
}
