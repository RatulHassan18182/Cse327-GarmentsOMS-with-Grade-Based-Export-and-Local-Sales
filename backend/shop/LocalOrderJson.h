#pragma once
#include <nlohmann/json.hpp>

#include "shop/CheckoutRepository.h"

using namespace std;

inline nlohmann::json localOrderToJson(const LocalOrder& o, bool withDetails, bool staff) {
    using nlohmann::json;
    json body = {{"id", o.id}, {"number", o.number}, {"recipientName", o.recipientName}, {"phone", o.phone},
                 {"district", o.district}, {"address", o.address}, {"orderedAt", o.orderedAt},
                 {"deliveryType", o.deliveryType}, {"subtotal", o.subtotal}, {"vat", o.vat},
                 {"deliveryCharge", o.deliveryCharge}, {"expressFee", o.expressFee}, {"total", o.total},
                 {"paymentMethod", o.paymentMethod}, {"status", o.status}, {"deliveryStatus", o.deliveryStatus},
                 {"trackingCode", o.trackingCode}, {"courier", o.courier}, {"dispatchedAt", o.dispatchedAt},
                 {"deliveredAt", o.deliveredAt}, {"cancelledAt", o.cancelledAt}, {"cancelReason", o.cancelReason},
                 {"pieces", o.pieces}};
    if (staff) body["customerName"] = o.customerName;
    if (withDetails) {
        body["lines"] = json::array();
        for (const LocalOrderLine& l : o.lines) {
            json line = {{"itemId", l.itemId}, {"garment", l.garment}, {"fabric", l.fabric}, {"colorName", l.colorName},
                         {"colorHex", l.colorHex}, {"size", l.size}, {"grade", l.grade}, {"price", l.price}, {"active", l.active}};
            if (staff) { line["poNumber"] = l.poNumber; line["styleNo"] = l.styleNo; }
            body["lines"].push_back(line);
        }
        body["payments"] = json::array();
        for (const LocalPayment& p : o.payments)
            body["payments"].push_back({{"id", p.id}, {"method", p.method}, {"amount", p.amount}, {"txnRef", p.txnRef},
                                        {"accountHint", p.accountHint}, {"status", p.status},
                                        {"failureReason", p.failureReason}, {"paidAt", p.paidAt}, {"createdAt", p.createdAt}});
        body["invoice"] = nullptr;
        if (!o.invoiceNo.empty()) body["invoice"] = {{"invoiceNo", o.invoiceNo}, {"issuedAt", o.invoiceDate}};
    }
    return body;
}
