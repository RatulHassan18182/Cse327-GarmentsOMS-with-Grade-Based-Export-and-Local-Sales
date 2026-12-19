#pragma once
#include <algorithm>
#include <nlohmann/json.hpp>

#include "orders/InvoiceService.h"

using namespace std;

inline nlohmann::json invoiceToJson(const Invoice& v, bool withDetails) {
    nlohmann::json body = {
        {"id", v.id}, {"invoiceNo", v.invoiceNo}, {"status", v.status}, {"currency", v.currency},
        {"amount", v.amount}, {"paid", v.paid}, {"balance", max(0.0, v.amount - v.paid)},
        {"pending", v.pending}, {"open", max(0.0, v.amount - v.paid - v.pending)},
        {"overdue", InvoiceService::isOverdue(v)}, {"issuedOn", v.issuedOn}, {"dueDate", v.dueDate},
        {"poId", v.poId}, {"poNumber", v.poNumber}, {"styleNo", v.styleNo}, {"styleName", v.styleName},
        {"garment", v.garment}, {"colorName", v.colorName}, {"colorHex", v.colorHex},
        {"buyerId", v.buyerId}, {"buyerName", v.buyerName}, {"buyerCountry", v.buyerCountry},
        {"buyerAddress", v.buyerAddress}, {"shipDate", v.shipDate}, {"mode", v.mode}, {"carrier", v.carrier},
        {"trackingNo", v.trackingNo}, {"destination", v.destination}, {"cartons", v.cartons}};
    if (withDetails) {
        FactoryAccount bank = InvoiceService::factoryAccount();
        body["payTo"] = {{"accountName", bank.accountName}, {"bankName", bank.bankName},
                         {"accountNo", bank.accountNo}, {"swift", bank.swift}, {"routingNo", bank.routingNo}};
        body["lines"] = nlohmann::json::array();
        for (const InvoiceLine& l : v.lines)
            body["lines"].push_back({{"size", l.size}, {"pieces", l.pieces}, {"unitPrice", l.unitPrice}});
        body["payments"] = nlohmann::json::array();
        for (const ExportPayment& p : v.payments)
            body["payments"].push_back({{"id", p.id}, {"amount", p.amount}, {"method", p.method}, {"bankRef", p.bankRef},
                                        {"bankName", p.bankName}, {"fromAccount", p.fromAccount}, {"receivedOn", p.receivedOn}, {"note", p.note},
                                        {"status", p.status}, {"source", p.source}, {"recordedBy", p.recordedBy},
                                        {"decidedBy", p.decidedBy}, {"decidedAt", p.decidedAt},
                                        {"rejectReason", p.rejectReason}});
    }
    return body;
}
