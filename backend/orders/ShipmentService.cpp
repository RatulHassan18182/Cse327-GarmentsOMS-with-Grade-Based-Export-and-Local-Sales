#include "orders/ShipmentService.h"

#include <cmath>
#include <cstdio>
#include <set>

#include "core/Database.h"
#include "notifications/NotificationService.h"
#include "orders/Pricing.h"
#include "shop/ShopService.h"

using namespace std;

namespace {
    const set<string> SHIPPING_STEPS = {"Inspected", "Shipped", "Closed"};
    const set<string> MODES = {"Sea", "Air", "Road"};
    const long long MAX_PER_CARTON = 500;

    ShippingResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    bool isDate(const string& date) {
        return date.size() == 10 && Pricing::daysUntil(date) != -100000;
    }

    string cartonNo(int n) {
        char text[16];
        snprintf(text, sizeof text, "C-%03d", n);
        return text;
    }
}

vector<ShippingOrder> ShipmentService::listOrders() {
    auto summaries = shipments_.summaries();
    vector<ShippingOrder> list;
    for (const OrderSummary& order : orders_.listAll("")) {
        if (!SHIPPING_STEPS.count(order.status)) continue;
        ShippingOrder item{order, nullopt};
        if (summaries.count(order.id)) item.shipment = summaries[order.id];
        list.push_back(item);
    }
    return list;
}

optional<ShippingWork> ShipmentService::getWork(long long poId) {
    auto order = orders_.findById(poId);
    if (!order || !SHIPPING_STEPS.count(order->status)) return nullopt;
    ShippingWork work;
    work.order = *order;
    work.sizes = shipments_.exportSizes(poId);
    work.shipment = shipments_.findByOrder(poId);
    bool preparing = !work.shipment || work.shipment->status == "Preparing";
    work.canPack = order->status == "Inspected" && preparing;
    work.canShip = work.canPack && work.shipment && !work.shipment->cartons.empty();
    work.canDeliver = order->status == "Shipped" && work.shipment && work.shipment->status == "Shipped";
    return work;
}

optional<Shipment> ShipmentService::shipmentOf(long long poId) {
    return shipments_.findByOrder(poId);
}

ShippingResult ShipmentService::pack(long long poId, long long pcsPerCarton, double kgPerPiece, long long userId) {
    if (pcsPerCarton < 1 || pcsPerCarton > MAX_PER_CARTON) return problem("pcsPerCarton", "Pieces per carton must be from 1 to 500.");
    if (!(kgPerPiece > 0) || kgPerPiece > 10) return problem("kgPerPiece", "Weight per piece must be above 0 and at most 10 kg.");
    kgPerPiece = round(kgPerPiece * 1000) / 1000;

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (order->status != "Inspected") return fail("", "Only an inspected order can be packed.");
        auto shipment = shipments_.lockByOrder(poId);
        if (shipment && shipment->status != "Preparing") return fail("", "This order has already shipped.");

        vector<ExportSize> sizes = shipments_.exportSizes(poId);
        long long exportTotal = 0;
        for (const ExportSize& s : sizes) exportTotal += s.exportPieces;
        if (exportTotal == 0) return fail("", "No piece of this order is export quality (A1), so there is nothing to ship.");

        long long shipmentId = shipment ? shipment->id : shipments_.createShipment(poId, userId, order->buyerCountry);
        shipments_.deletePackingList(shipmentId);
        long long listId = shipments_.createPackingList(shipmentId, pcsPerCarton, kgPerPiece);

        int count = 0;
        for (const ExportSize& s : sizes) {
            for (long long left = s.exportPieces; left > 0; left -= pcsPerCarton) {
                long long pieces = left < pcsPerCarton ? left : pcsPerCarton;
                double weight = round((pieces * kgPerPiece + EMPTY_CARTON_KG) * 100) / 100;
                long long cartonId = shipments_.addCarton(listId, cartonNo(++count), weight);
                shipments_.addCartonItem(cartonId, s.poItemId, pieces);
            }
        }
        db.commit();
        return {true, "", order->poNumber + " packed: " + to_string(exportTotal) + " pieces in " +
                          to_string(count) + (count == 1 ? " carton." : " cartons.")};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ShippingResult ShipmentService::ship(long long poId, ShipForm form, long long userId) {
    form.carrier = trim(form.carrier);
    form.trackingNo = trim(form.trackingNo);
    form.destination = trim(form.destination);
    if (!MODES.count(form.mode)) return problem("mode", "Choose sea, air or road.");
    if (form.carrier.size() < 2 || form.carrier.size() > 100) return problem("carrier", "Enter the shipping line, airline or forwarder.");
    if (form.trackingNo.size() > 80) return problem("trackingNo", "The number is too long (80 characters max).");
    if (form.destination.size() < 2 || form.destination.size() > 120) return problem("destination", "Enter where the goods are going.");
    if (!isDate(form.shipDate)) return problem("shipDate", "Please pick a valid date.");
    if (Pricing::daysUntil(form.shipDate) > 0) return problem("shipDate", "The ship date can't be in the future.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (order->status != "Inspected") return fail("", "Only an inspected order can be shipped.");
        auto shipment = shipments_.lockByOrder(poId);
        if (!shipment || shipment->cartons.empty()) return fail("", "Pack the order into cartons first.");
        if (shipment->status != "Preparing") return fail("", "This order has already shipped.");
        if (form.shipDate < order->orderDate) return fail("shipDate", "The ship date can't be before the order date.");

        shipments_.markShipped(shipment->id, form.mode, form.carrier, form.trackingNo, form.destination, form.shipDate, userId);
        long long pieces = shipments_.markExportPiecesShipped(poId, shipment->id);
        orders_.updateStatus(poId, "Inspected", "Shipped", userId);
        string invoiceNo = invoices_.issueForShipment(poId, shipment->id, form.shipDate, userId);
        db.commit();

        NotificationService().toBuyer(order->buyerId, "ORDER_STATUS", "Order " + order->poNumber + " shipped",
            "Your order " + order->poNumber + " (" + order->styleName + ") left the factory: " + to_string(pieces) +
            " pcs in " + to_string(shipment->cartons.size()) + " cartons by " + form.mode + " with " + form.carrier +
            (form.trackingNo.empty() ? "" : ", " + string(form.mode == "Air" ? "AWB " : "BL ") + form.trackingNo) +
            ". Invoice " + invoiceNo + " is issued.", "/buyer/orders.html#" + to_string(poId), poId);
        ShopService().announceNewProducts(poId, {"A1"});
        return {true, "", order->poNumber + " shipped: " + to_string(pieces) + " pieces in " +
                          to_string(shipment->cartons.size()) + " cartons by " + form.mode + ". Invoice " +
                          invoiceNo + " issued."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ShippingResult ShipmentService::deliver(long long poId, const string& deliveredDate, long long userId) {
    if (!isDate(deliveredDate)) return problem("deliveredDate", "Please pick a valid date.");
    if (Pricing::daysUntil(deliveredDate) > 0) return problem("deliveredDate", "The date can't be in the future.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        auto shipment = shipments_.lockByOrder(poId);
        if (order->status != "Shipped" || !shipment || shipment->status != "Shipped")
            return fail("", "Only a shipped order can be marked delivered.");
        if (deliveredDate < shipment->shipDate) return fail("deliveredDate", "Delivery can't be before the ship date.");

        shipments_.markDelivered(shipment->id, deliveredDate);
        orders_.updateStatus(poId, "Shipped", "Closed", userId);
        db.commit();

        NotificationService().toBuyer(order->buyerId, "ORDER_STATUS", "Order " + order->poNumber + " delivered",
            "Your order " + order->poNumber + " (" + order->styleName + ") was delivered on " + NotificationService::niceDate(deliveredDate) +
            ". Thank you for working with us.", "/buyer/orders.html#" + to_string(poId), poId);
        return {true, "", order->poNumber + " delivered. The order is complete."};
    } catch (...) {
        db.rollback();
        throw;
    }
}
