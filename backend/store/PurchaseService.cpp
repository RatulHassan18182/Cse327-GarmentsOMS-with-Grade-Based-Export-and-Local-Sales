#include "store/PurchaseService.h"

#include <cmath>
#include <set>

#include "core/Database.h"
#include "orders/Pricing.h"

using namespace std;

namespace {
    const size_t MAX_LINES = 30;
    const double MAX_QUANTITY = 10000000;
    const double MAX_PRICE = 1000000;

    StoreResult problem(const string& field, const string& message) {
        return {false, field, message, 0};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    double rounded(double value, int places) {
        double scale = pow(10, places);
        return round(value * scale) / scale;
    }

    bool isDate(const string& date) {
        return date.size() == 10 && Pricing::daysUntil(date) != -100000;
    }
}

vector<Purchase> PurchaseService::listPurchases() {
    return purchases_.list();
}

optional<Purchase> PurchaseService::getPurchase(long long id) {
    return purchases_.findById(id);
}

StoreResult PurchaseService::createPurchase(NewPurchase purchase) {
    purchase.note = trim(purchase.note);
    if (purchase.note.size() > 255) return problem("note", "The note is too long (255 characters max).");
    if (!purchase.expectedDate.empty()) {
        if (!isDate(purchase.expectedDate)) return problem("expectedDate", "Please pick a valid date.");
        int days = Pricing::daysUntil(purchase.expectedDate);
        if (days < 0) return problem("expectedDate", "The expected date can't be in the past.");
        if (days > 365) return problem("expectedDate", "Pick a date within a year.");
    }
    if (purchase.lines.empty()) return problem("lines", "Add at least one material.");
    if (purchase.lines.size() > MAX_LINES) return problem("lines", "A purchase can have 30 materials at most.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto supplier = store_.findSupplier(purchase.supplierId);
        if (!supplier) return fail("supplierId", "Please choose a supplier.");
        if (!supplier->isActive) return fail("supplierId", supplier->name + " is switched off. Choose another supplier.");

        string forOrder;
        if (purchase.poId != 0) {
            auto order = orders_.findById(purchase.poId);
            if (!order) return fail("poId", "That order was not found.");
            if (order->status != "Confirmed" && order->status != "Sampling" && order->status != "In Production")
                return fail("poId", order->poNumber + " is past production; buy for general stock instead.");
            forOrder = " for " + order->poNumber;
        }

        set<long long> seen;
        for (PurchaseLine& line : purchase.lines) {
            auto material = store_.findMaterial(line.materialId);
            if (!material) return fail("lines", "Please choose a material on every line.");
            if (!material->isActive) return fail("lines", material->name + " is switched off.");
            if (!seen.insert(line.materialId).second) return fail("lines", material->name + " is on two lines. Put it on one.");
            line.quantity = rounded(line.quantity, 3);
            line.unitPrice = rounded(line.unitPrice, 2);
            if (!(line.quantity > 0) || line.quantity > MAX_QUANTITY)
                return fail("lines", "Enter a quantity above 0 for " + material->name + ".");
            if (!(line.unitPrice >= 0) || line.unitPrice > MAX_PRICE)
                return fail("lines", "Enter a price from 0 to 10,00,000 taka for " + material->name + ".");
        }

        long long id = purchases_.create(purchase);
        db.commit();
        return {true, "", PurchaseRepository::numberOf(id) + " ordered from " + supplier->name + forOrder + ".", id};
    } catch (...) {
        db.rollback();
        throw;
    }
}

StoreResult PurchaseService::receivePurchase(long long id, const string& receivedDate, long long userId) {
    if (!isDate(receivedDate)) return problem("receivedDate", "Please pick a valid date.");
    if (Pricing::daysUntil(receivedDate) > 0) return problem("receivedDate", "The date can't be in the future.");

    // One transaction: the purchase is locked, so it can't be received twice
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        string status = purchases_.lockStatus(id);
        if (status.empty()) return fail("", "Purchase not found.");
        if (status != "Ordered") return fail("", "This purchase is already " + string(status == "Received" ? "received." : "cancelled."));
        auto purchase = purchases_.findById(id);
        if (receivedDate < purchase->orderDate) return fail("receivedDate", "The date can't be before the order date.");

        for (const PurchaseLine& line : purchase->lines) {
            store_.lockStock(line.materialId);
            store_.addMove(line.materialId, purchase->poId, userId, "IN", line.quantity, "Purchase " + purchase->number);
        }
        purchases_.markReceived(id, receivedDate, userId);
        db.commit();
        return {true, "", purchase->number + " received: " + to_string(purchase->lines.size()) +
                          (purchase->lines.size() == 1 ? " material" : " materials") + " added to stock.", id};
    } catch (...) {
        db.rollback();
        throw;
    }
}

StoreResult PurchaseService::cancelPurchase(long long id) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        string status = purchases_.lockStatus(id);
        if (status != "Ordered") {
            db.rollback();
            if (status.empty()) return problem("", "Purchase not found.");
            return problem("", "Only a purchase that hasn't arrived can be cancelled.");
        }
        purchases_.markCancelled(id);
        db.commit();
        return {true, "", PurchaseRepository::numberOf(id) + " cancelled.", id};
    } catch (...) {
        db.rollback();
        throw;
    }
}
