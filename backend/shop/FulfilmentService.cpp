#include "shop/FulfilmentService.h"

#include <algorithm>
#include <cctype>
#include <random>

#include "core/Database.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    FulfilmentResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    string makeTrackingCode(const string& orderNumber) {
        static mt19937 random{random_device{}()};
        static const char* SET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        string code = "GOMS-";
        for (char c : orderNumber) if (c != '-') code += c;
        code += "-";
        for (int i = 0; i < 4; i++) code += SET[random() % 32];
        return code;
    }

    bool readyToDispatch(const LocalOrder& o) {
        return o.deliveryStatus == "Pending" && (o.status == "Paid" || (o.status == "Pending" && o.paymentMethod == "COD"));
    }
}

const vector<string>& FulfilmentService::couriers() {
    static const vector<string> LIST = {"Pathao Courier", "Steadfast Courier", "RedX", "Sundarban Courier", "Own delivery"};
    return LIST;
}

vector<LocalOrder> FulfilmentService::listOrders() {
    return orders_.allOrders();
}

optional<LocalOrder> FulfilmentService::getOrder(long long orderId) {
    return orders_.findById(orderId);
}

FulfilmentResult FulfilmentService::dispatch(long long orderId, const string& courier, string trackingCode) {
    const auto& list = couriers();
    if (find(list.begin(), list.end(), courier) == list.end()) return problem("courier", "Choose the courier.");
    trackingCode = trim(trackingCode);
    if (trackingCode.size() > 60) return problem("trackingCode", "The tracking code is too long (60 characters max).");
    if (!trackingCode.empty() && !all_of(trackingCode.begin(), trackingCode.end(), [](char c) {
            return isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '/'; }))
        return problem("trackingCode", "Use letters, numbers, - and / only.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };
        auto order = orders_.lockOrder(orderId);
        if (!order) return fail("", "Order not found.");
        if (order->status == "Cancelled") return fail("", "This order was cancelled.");
        if (order->deliveryStatus != "Pending") return fail("", "This order was already dispatched.");
        if (!readyToDispatch(*order)) return fail("", "This order isn't paid yet. Dispatch it once the customer pays.");

        if (trackingCode.empty()) {
            do { trackingCode = makeTrackingCode(order->number); } while (orders_.trackingTaken(trackingCode));
        } else if (orders_.trackingTaken(trackingCode)) {
            return fail("trackingCode", "Another order already has this tracking code.");
        }
        orders_.dispatch(orderId, courier, trackingCode);
        db.commit();
        NotificationService().toCustomer(order->customerId, "SHOP_ORDER", "Your order " + order->number + " is on its way",
            "We handed " + order->number + " to " + courier + ". Tracking code: " + trackingCode + "." +
            (order->paymentMethod == "COD" && order->status == "Pending" ? " Please keep the cash ready for the courier." : ""),
            "/shop/orders.html#" + to_string(orderId));
        return {true, "", order->number + " dispatched with " + courier + ". Tracking code " + trackingCode + "."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

FulfilmentResult FulfilmentService::markInTransit(long long orderId) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto order = orders_.lockOrder(orderId);
        if (!order || order->status == "Cancelled" || order->deliveryStatus != "Dispatched") {
            db.rollback();
            return problem("", !order ? "Order not found." : "Only a dispatched order can be marked in transit.");
        }
        orders_.setDeliveryStatus(orderId, "In Transit");
        db.commit();
        return {true, "", order->number + " is in transit."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

FulfilmentResult FulfilmentService::markDelivered(long long orderId) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& message) {
            db.rollback();
            return problem("", message);
        };
        auto order = orders_.lockOrder(orderId);
        if (!order) return fail("Order not found.");
        if (order->status == "Cancelled") return fail("This order was cancelled.");
        if (order->deliveryStatus != "Dispatched" && order->deliveryStatus != "In Transit")
            return fail(order->deliveryStatus == "Delivered" ? "This order is already delivered." : "Dispatch the order first.");

        bool cash = order->paymentMethod == "COD" && order->status == "Pending";
        if (cash) {
            orders_.confirmCashPayment(orderId, "COD-" + order->number);
            orders_.setPiecesStatus(orderId, "SOLD");
            orders_.createPaidInvoice(orderId, order->total);
        }
        orders_.markDelivered(orderId);
        db.commit();
        NotificationService().toCustomer(order->customerId, "SHOP_ORDER", "Order " + order->number + " delivered",
            "Your order " + order->number + " was delivered" + (cash ? " and paid in cash" : "") + ". Thank you for shopping with us.",
            "/shop/orders.html#" + to_string(orderId));
        return {true, "", order->number + " delivered" + (cash ? " and the cash collected." : ".") + " The order is complete."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

FulfilmentResult FulfilmentService::cancel(long long orderId, const string& reason) {
    string why = trim(reason);
    if (why.size() < 3) return problem("reason", "Write the reason; the customer will see it.");
    if (why.size() > 255) return problem("reason", "The reason is too long (255 characters max).");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& message) {
            db.rollback();
            return problem("", message);
        };
        auto order = orders_.lockOrder(orderId);
        if (!order) return fail("Order not found.");
        if (order->status == "Cancelled") return fail("This order is already cancelled.");
        if (order->deliveryStatus == "Delivered") return fail("A delivered order can't be cancelled.");
        bool unpaidNotSent = order->status == "Pending" && order->deliveryStatus == "Pending";
        bool cashReturned = order->status == "Pending" && order->paymentMethod == "COD";
        if (!unpaidNotSent && !cashReturned)
            return fail("A paid order can't be cancelled here: the shop's payments are simulated and have no refunds.");

        orders_.cancelOrder(orderId);
        orders_.failPendingPayments(orderId, "Order cancelled");
        orders_.setCancelReason(orderId, why);
        db.commit();
        NotificationService().toCustomer(order->customerId, "SHOP_ORDER", "Order " + order->number + " cancelled",
            "We cancelled your order " + order->number + ": " + why + ".", "/shop/orders.html#" + to_string(orderId));
        return {true, "", order->number + " cancelled. Its pieces are back in the shop."};
    } catch (...) {
        db.rollback();
        throw;
    }
}
