#include "merchandiser/MerchandiserController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"
#include "orders/OrderMaterialsJson.h"
#include "orders/InvoiceJson.h"
#include "orders/ShipmentJson.h"

using namespace std;

using nlohmann::json;

namespace {
    void sendJson(httplib::Response& response, int status, const json& body) {
        response.status = status;
        response.set_content(body.dump(), "application/json");
    }

    void serverError(httplib::Response& response, const char* where, const exception& error) {
        cerr << "[" << where << "] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }

    json summaryToJson(const InquirySummary& item) {
        return {{"id", item.id}, {"buyerName", item.buyerName}, {"buyerCountry", item.buyerCountry},
                {"styleName", item.styleName}, {"status", item.status}, {"createdAt", item.createdAt},
                {"quantity", item.quantity}, {"targetPrice", item.targetPrice}, {"garment", item.garment},
                {"fabric", item.fabric}, {"colorName", item.colorName}, {"colorHex", item.colorHex},
                {"printMethod", item.printMethod}, {"estUnitPrice", item.estUnitPrice},
                {"estTotal", item.estTotal}, {"wantedDelivery", item.wantedDelivery}, {"printCount", item.printCount}};
    }

    json costToJson(const CostSheet& cost) {
        return {{"fabricCost", cost.fabricCost}, {"trimsCost", cost.trimsCost}, {"cmCost", cost.cmCost},
                {"overhead", cost.overhead}, {"marginPct", cost.marginPct}};
    }

    json orderToJson(const OrderSummary& order) {
        return {{"id", order.id}, {"buyerName", order.buyerName}, {"buyerCountry", order.buyerCountry},
                {"poNumber", order.poNumber}, {"inquiryId", order.inquiryId}, {"styleNo", order.styleNo},
                {"styleName", order.styleName}, {"garment", order.garment}, {"fabric", order.fabric},
                {"colorName", order.colorName}, {"colorHex", order.colorHex}, {"orderDate", order.orderDate},
                {"deliveryDate", order.deliveryDate}, {"status", order.status}, {"quantity", order.quantity}, {"extra", order.extra}, {"toMake", order.toMake()},
                {"unitPrice", order.unitPrice}, {"total", order.total}, {"samplesToReview", order.samplesToReview},
                {"cancelReason", order.cancelReason}, {"cancelledAt", order.cancelledAt},
                {"canCancel", MerchandiserService::canCancel(order.status)}};
    }

    json buyerSummaryToJson(const BuyerSummary& buyer) {
        const BuyerProfile& p = buyer.profile;
        return {{"id", p.buyerId}, {"companyName", p.companyName}, {"country", p.country},
                {"contactPerson", p.contactPerson}, {"email", p.email}, {"phone", p.phone}, {"address", p.address},
                {"username", buyer.username}, {"joinedOn", buyer.joinedOn}, {"lastActivity", buyer.lastActivity},
                {"inquiries", buyer.inquiries}, {"openInquiries", buyer.openInquiries}, {"orders", buyer.orders},
                {"activeOrders", buyer.activeOrders}, {"orderValue", buyer.orderValue},
                {"samplesToReview", buyer.samplesToReview}, {"photo", p.photo}};
    }

    json sampleToJson(const Sample& sample) {
        return {{"id", sample.id}, {"poId", sample.poId}, {"poNumber", sample.poNumber},
                {"orderStatus", sample.orderStatus}, {"styleName", sample.styleName}, {"garment", sample.garment},
                {"colorName", sample.colorName}, {"colorHex", sample.colorHex}, {"buyerName", sample.buyerName},
                {"type", sample.type}, {"note", sample.note}, {"status", sample.status}, {"remarks", sample.remarks},
                {"createdAt", sample.createdAt}, {"submittedOn", sample.submittedOn}, {"trackingNo", sample.trackingNo},
                {"approvedOn", sample.approvedOn}, {"rejectedOn", sample.rejectedOn},
                {"decidedBy", sample.decidedBy}, {"decidedByBuyer", sample.decidedByRole == "Buyer"}};
    }

    long long idOf(const httplib::Request& request) {
        try { return stoll(request.matches[1]); } catch (...) { return 0; }
    }
}

void MerchandiserController::addRoutes(httplib::Server& server) {
    server.Get("/api/merch/inquiries", [this](const httplib::Request& rq, httplib::Response& rs) { handleList(rq, rs); });
    server.Get(R"(/api/merch/inquiries/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGet(rq, rs); });
    server.Get(R"(/api/merch/inquiries/(\d+)/design-file)", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetDesignFile(rq, rs); });
    server.Post(R"(/api/merch/inquiries/(\d+)/quotation)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSendQuotation(rq, rs); });
    server.Post(R"(/api/merch/inquiries/(\d+)/close)", [this](const httplib::Request& rq, httplib::Response& rs) { handleClose(rq, rs); });
    server.Get("/api/merch/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleListOrders(rq, rs); });
    server.Get(R"(/api/merch/orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetOrder(rq, rs); });
    server.Post(R"(/api/merch/orders/(\d+)/advance)", [this](const httplib::Request& rq, httplib::Response& rs) { handleAdvanceOrder(rq, rs); });
    server.Get("/api/merch/buyers", [this](const httplib::Request& rq, httplib::Response& rs) { handleListBuyers(rq, rs); });
    server.Get(R"(/api/merch/buyers/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetBuyer(rq, rs); });
    server.Get("/api/merch/samples", [this](const httplib::Request& rq, httplib::Response& rs) { handleListSamples(rq, rs); });
    server.Get(R"(/api/merch/samples/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetSample(rq, rs); });
    server.Post("/api/merch/samples", [this](const httplib::Request& rq, httplib::Response& rs) { handleCreateSample(rq, rs); });
    server.Post(R"(/api/merch/samples/(\d+)/submit)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSampleAction(rq, rs, "submit"); });
    server.Post(R"(/api/merch/samples/(\d+)/approve)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSampleAction(rq, rs, "approve"); });
    server.Post(R"(/api/merch/samples/(\d+)/reject)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSampleAction(rq, rs, "reject"); });
    server.Post(R"(/api/merch/orders/(\d+)/cancel)", [this](const httplib::Request& rq, httplib::Response& rs) { handleCancelOrder(rq, rs); });
    server.Put(R"(/api/merch/orders/(\d+)/delivery-date)", [this](const httplib::Request& rq, httplib::Response& rs) { handleDeliveryDate(rq, rs); });
    server.Get("/api/merch/materials", [this](const httplib::Request& rq, httplib::Response& rs) { handleMaterialOrders(rq, rs); });
    server.Get(R"(/api/merch/orders/(\d+)/materials)", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetMaterials(rq, rs); });
    server.Put(R"(/api/merch/orders/(\d+)/materials)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSaveMaterials(rq, rs); });
    server.Get("/api/merch/shipments", [this](const httplib::Request& rq, httplib::Response& rs) { handleListShipments(rq, rs); });
    server.Get(R"(/api/merch/shipments/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetShipment(rq, rs); });
    server.Post(R"(/api/merch/shipments/(\d+)/pack)", [this](const httplib::Request& rq, httplib::Response& rs) { handleShipmentAction(rq, rs, "pack"); });
    server.Post(R"(/api/merch/shipments/(\d+)/ship)", [this](const httplib::Request& rq, httplib::Response& rs) { handleShipmentAction(rq, rs, "ship"); });
    server.Post(R"(/api/merch/shipments/(\d+)/deliver)", [this](const httplib::Request& rq, httplib::Response& rs) { handleShipmentAction(rq, rs, "deliver"); });
    server.Get("/api/merch/invoices", [this](const httplib::Request& rq, httplib::Response& rs) { handleListInvoices(rq, rs); });
    server.Get(R"(/api/merch/invoices/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetInvoice(rq, rs); });
    server.Post(R"(/api/merch/invoices/(\d+)/payments)", [this](const httplib::Request& rq, httplib::Response& rs) { handleRecordPayment(rq, rs); });
    server.Post(R"(/api/merch/payments/(\d+)/confirm)", [this](const httplib::Request& rq, httplib::Response& rs) { handleDecidePayment(rq, rs, true); });
    server.Post(R"(/api/merch/payments/(\d+)/reject)", [this](const httplib::Request& rq, httplib::Response& rs) { handleDecidePayment(rq, rs, false); });
}

optional<SessionUser> MerchandiserController::requireMerchandiser(const httplib::Request& request,
                                                                       httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "Merchandiser" && user->role != "Admin") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only merchandisers can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/merch/inquiries?status=Open
void MerchandiserController::handleList(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const InquirySummary& item : service_.listInquiries(request.get_param_value("status")))
            list.push_back(summaryToJson(item));
        sendJson(response, 200, {{"ok", true}, {"inquiries", list}});
    } catch (const exception& error) {
        serverError(response, "merch list", error);
    }
}

// GET /api/merch/inquiries/{id}
void MerchandiserController::handleGet(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto work = service_.getInquiry(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Inquiry not found."}});
            return;
        }

        json inquiry = summaryToJson(work->summary);
        inquiry["prints"] = json::array();
        for (const SavedPrint& print : work->prints)
            inquiry["prints"].push_back({{"position", print.position}, {"kind", print.kind},
                                         {"text", print.text}, {"logo", print.logo}});
        inquiry["sizes"] = json::array();
        for (const SavedSize& size : work->sizes)
            inquiry["sizes"].push_back({{"size", size.size}, {"quantity", size.quantity}});
        // only the file name: the file itself comes from /design-file (Proxy)
        inquiry["designFile"] = nullptr;
        inquiry["designFileName"] = work->designFileName;

        const BuyerProfile& buyer = work->buyer;
        inquiry["buyer"] = {{"companyName", buyer.companyName}, {"country", buyer.country},
                            {"contactPerson", buyer.contactPerson}, {"email", buyer.email},
                            {"phone", buyer.phone}, {"address", buyer.address}, {"photo", buyer.photo}};

        json lines = json::array();
        for (const PriceLine& line : work->estimate.lines) lines.push_back({{"label", line.label}, {"amount", line.amount}});
        inquiry["estimate"] = {{"lines", lines}, {"unitPrice", work->estimate.unitPrice}, {"total", work->estimate.total}};
        inquiry["suggestion"] = costToJson(work->suggestion);

        if (work->quotation) {
            const Quotation& quote = *work->quotation;
            inquiry["quotation"] = {{"id", quote.id}, {"price", quote.price}, {"validUntil", quote.validUntil},
                                    {"status", quote.status}, {"createdAt", quote.createdAt}, {"cost", costToJson(quote.cost)}};
        } else {
            inquiry["quotation"] = nullptr;
        }
        sendJson(response, 200, {{"ok", true}, {"inquiry", inquiry}});
    } catch (const exception& error) {
        serverError(response, "merch get", error);
    }
}

// GET /api/merch/inquiries/{id}/design-file
void MerchandiserController::handleGetDesignFile(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        SavedDesignFile file = service_.getDesignFile(idOf(request));
        if (file.data.empty()) {
            sendJson(response, 404, {{"ok", false}, {"message", "Design file not found."}});
            return;
        }
        response.set_header("Cache-Control", "no-store");
        sendJson(response, 200, {{"ok", true}, {"designFile", {{"name", file.name}, {"data", file.data}}}});
    } catch (const exception& error) {
        serverError(response, "merch design file", error);
    }
}

// POST /api/merch/inquiries/{id}/quotation
void MerchandiserController::handleSendQuotation(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        if (!requireMerchandiser(request, response)) return;

        QuoteForm form;
        try {
            form.cost.fabricCost = body.value("fabricCost", -1.0);
            form.cost.trimsCost  = body.value("trimsCost", -1.0);
            form.cost.cmCost     = body.value("cmCost", -1.0);
            form.cost.overhead   = body.value("overhead", -1.0);
            form.cost.marginPct  = body.value("marginPct", -1.0);
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "Costs must be numbers."}});
            return;
        }

        ActionResult result = service_.sendQuotation(idOf(request), form);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch quotation", error);
    }
}

// POST /api/merch/inquiries/{id}/close
void MerchandiserController::handleClose(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        ActionResult result = service_.closeInquiry(idOf(request));
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch close", error);
    }
}

// GET /api/merch/orders?status=Sampling
void MerchandiserController::handleListOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const OrderSummary& order : service_.listOrders(request.get_param_value("status")))
            list.push_back(orderToJson(order));
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "merch orders", error);
    }
}

// GET /api/merch/orders/{id}
void MerchandiserController::handleGetOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto work = service_.getOrder(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }

        json order = orderToJson(work->order);
        order["sizes"] = json::array();
        for (const OrderLine& line : work->lines)
            order["sizes"].push_back({{"size", line.size}, {"quantity", line.quantity}, {"extra", line.extra}});
        order["history"] = json::array();
        for (const StatusChange& change : work->history)
            order["history"].push_back({{"status", change.status}, {"changedAt", change.changedAt},
                                        {"changedBy", change.changedBy}});
        const BuyerProfile& buyer = work->buyer;
        order["buyer"] = {{"companyName", buyer.companyName}, {"country", buyer.country},
                          {"contactPerson", buyer.contactPerson}, {"email", buyer.email},
                          {"phone", buyer.phone}, {"address", buyer.address}, {"photo", buyer.photo}};
        order["samples"] = json::array();
        for (const Sample& sample : work->samples) order["samples"].push_back(sampleToJson(sample));
        order["graded"] = work->graded;
        order["gradeTotals"] = work->gradeTotals;
        order["nextStatus"] = work->nextStatus;
        sendJson(response, 200, {{"ok", true}, {"order", order}});
    } catch (const exception& error) {
        serverError(response, "merch get order", error);
    }
}

// POST /api/merch/orders/{id}/advance
void MerchandiserController::handleAdvanceOrder(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("currentStatus", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid."}});
        return;
    }
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        ActionResult result = service_.advanceOrder(idOf(request), body["currentStatus"].get<string>(), user->id);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch advance order", error);
    }
}

// POST /api/merch/orders/{id}/cancel
void MerchandiserController::handleCancelOrder(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("reason", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid."}});
        return;
    }
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        ActionResult result = service_.cancelOrder(idOf(request), body["reason"].get<string>(), user->id);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch cancel order", error);
    }
}

// PUT /api/merch/orders/{id}/delivery-date
void MerchandiserController::handleDeliveryDate(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("deliveryDate", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"field", "deliveryDate"}, {"message", "Please pick a valid date."}});
        return;
    }
    try {
        if (!requireMerchandiser(request, response)) return;
        ActionResult result = service_.changeDeliveryDate(idOf(request), body["deliveryDate"].get<string>());
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch delivery date", error);
    }
}

// GET /api/merch/samples
void MerchandiserController::handleListSamples(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const Sample& sample : service_.listSamples()) list.push_back(sampleToJson(sample));
        sendJson(response, 200, {{"ok", true}, {"samples", list}});
    } catch (const exception& error) {
        serverError(response, "merch samples", error);
    }
}

// GET /api/merch/samples/{id}
void MerchandiserController::handleGetSample(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto work = service_.getSample(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Sample not found."}});
            return;
        }
        json sample = sampleToJson(work->sample);
        sample["orderSamples"] = json::array();
        for (const Sample& other : work->orderSamples) sample["orderSamples"].push_back(sampleToJson(other));
        const BuyerProfile& buyer = work->buyer;
        sample["buyer"] = {{"companyName", buyer.companyName}, {"country", buyer.country},
                           {"contactPerson", buyer.contactPerson}, {"email", buyer.email}, {"phone", buyer.phone},
                           {"photo", buyer.photo}};
        sendJson(response, 200, {{"ok", true}, {"sample", sample}});
    } catch (const exception& error) {
        serverError(response, "merch get sample", error);
    }
}

// POST /api/merch/samples
void MerchandiserController::handleCreateSample(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("poId", json()).is_number_integer() ||
        !body.value("type", json()).is_string() || !body.value("note", json("")).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid."}});
        return;
    }
    try {
        if (!requireMerchandiser(request, response)) return;
        ActionResult result = service_.createSample(body["poId"].get<long long>(), body["type"].get<string>(),
                                                    body.value("note", ""));
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"id", result.id}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch create sample", error);
    }
}

// POST /api/merch/samples/{id}/submit
// POST /api/merch/samples/{id}/approve
// POST /api/merch/samples/{id}/reject
void MerchandiserController::handleSampleAction(const httplib::Request& request, httplib::Response& response,
                                                const string& action) {
    json body = request.body.empty() ? json::object() : json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("remarks", json("")).is_string() ||
        !body.value("trackingNo", json("")).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid."}});
        return;
    }
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        long long sampleId = idOf(request);
        ActionResult result = action == "submit"
            ? service_.submitSample(sampleId, body.value("trackingNo", ""))
            : service_.decideSample(sampleId, action == "approve", body.value("remarks", ""), user->id);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch sample action", error);
    }
}

// GET /api/merch/buyers
void MerchandiserController::handleListBuyers(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const BuyerSummary& buyer : service_.listBuyers()) list.push_back(buyerSummaryToJson(buyer));
        sendJson(response, 200, {{"ok", true}, {"buyers", list}});
    } catch (const exception& error) {
        serverError(response, "merch buyers", error);
    }
}

// GET /api/merch/buyers/{id}
void MerchandiserController::handleGetBuyer(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto work = service_.getBuyer(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Buyer not found."}});
            return;
        }
        json buyer = buyerSummaryToJson(work->summary);
        buyer["inquiryList"] = json::array();
        for (const InquirySummary& item : work->inquiries) buyer["inquiryList"].push_back(summaryToJson(item));
        buyer["orderList"] = json::array();
        for (const OrderSummary& order : work->orders) buyer["orderList"].push_back(orderToJson(order));
        sendJson(response, 200, {{"ok", true}, {"buyer", buyer}});
    } catch (const exception& error) {
        serverError(response, "merch get buyer", error);
    }
}

// GET /api/merch/materials
void MerchandiserController::handleMaterialOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto statuses = materials_.statusByOrder();
        json list = json::array();
        for (const OrderSummary& order : service_.listOrders("")) {
            json item = orderToJson(order);
            item["materials"] = materialStatusToJson(statuses.count(order.id) ? statuses[order.id] : MaterialStatus{});
            item["canEdit"] = OrderMaterialsService::isOpen(order.status);
            list.push_back(item);
        }
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "merch material orders", error);
    }
}

// GET /api/merch/orders/{id}/materials
void MerchandiserController::handleGetMaterials(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        long long poId = idOf(request);
        json lines = json::array();
        auto materials = materials_.materialsOf(poId);
        for (const OrderMaterial& m : materials) lines.push_back(orderMaterialToJson(m));
        json catalog = json::array();
        for (const Material& m : materials_.catalog())
            catalog.push_back({{"id", m.id}, {"name", m.name}, {"unit", m.unit}, {"category", m.category},
                               {"unitPrice", m.unitPrice}, {"isActive", m.isActive}});
        json suggested = json::array();
        auto order = materials_.order(poId);
        if (materials.empty() && order && OrderMaterialsService::isOpen(order->status))
            for (const BomLine& line : materials_.suggestFor(*order))
                suggested.push_back({{"materialId", line.materialId}, {"qtyPerPiece", line.qtyPerPiece}, {"wastagePct", line.wastagePct}});
        sendJson(response, 200, {{"ok", true}, {"lines", lines}, {"catalog", catalog}, {"suggested", suggested},
                                 {"status", materialStatusToJson(materials_.statusOf(poId))}});
    } catch (const exception& error) {
        serverError(response, "merch get materials", error);
    }
}

// PUT /api/merch/orders/{id}/materials
void MerchandiserController::handleSaveMaterials(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        if (!requireMerchandiser(request, response)) return;
        vector<BomLine> lines;
        try {
            json items = body.at("lines");
            if (!items.is_array()) throw json::type_error::create(302, "list expected", nullptr);
            for (const json& item : items)
                lines.push_back({item.at("materialId").get<long long>(), item.at("qtyPerPiece").get<double>(),
                                 item.value("wastagePct", 0.0)});
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The materials list is not valid."}});
            return;
        }
        MaterialsResult result = materials_.saveBom(idOf(request), lines);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch save materials", error);
    }
}

// GET /api/merch/shipments
void MerchandiserController::handleListShipments(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const ShippingOrder& item : shipments_.listOrders()) {
            json order = orderToJson(item.order);
            order["shipment"] = item.shipment
                ? json{{"status", item.shipment->status}, {"cartons", item.shipment->cartons}, {"pieces", item.shipment->pieces}}
                : json(nullptr);
            list.push_back(order);
        }
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "merch shipments", error);
    }
}

// GET /api/merch/shipments/{poId}
void MerchandiserController::handleGetShipment(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto work = shipments_.getWork(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "This order is not ready for shipping."}});
            return;
        }
        json order = orderToJson(work->order);
        order["sizes"] = json::array();
        for (const ExportSize& s : work->sizes)
            order["sizes"].push_back({{"poItemId", s.poItemId}, {"size", s.size}, {"ordered", s.ordered},
                                      {"exportPieces", s.exportPieces}, {"surplus", s.surplus},
                                      {"spare", s.spare}});
        order["shipment"] = work->shipment ? shipmentToJson(*work->shipment) : json(nullptr);
        order["canPack"] = work->canPack;
        order["canShip"] = work->canShip;
        order["canDeliver"] = work->canDeliver;
        order["emptyCartonKg"] = ShipmentService::EMPTY_CARTON_KG;
        auto invoice = invoices_.invoiceOfOrder(work->order.id);
        order["invoice"] = invoice ? invoiceToJson(*invoice, false) : json(nullptr);
        sendJson(response, 200, {{"ok", true}, {"order", order}});
    } catch (const exception& error) {
        serverError(response, "merch get shipment", error);
    }
}

// POST /api/merch/shipments/{poId}/pack
// POST /api/merch/shipments/{poId}/ship
// POST /api/merch/shipments/{poId}/deliver
void MerchandiserController::handleShipmentAction(const httplib::Request& request, httplib::Response& response,
                                                  const string& action) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        long long poId = idOf(request);
        ShippingResult result;
        try {
            if (action == "pack") {
                result = shipments_.pack(poId, body.at("pcsPerCarton").get<long long>(), body.at("kgPerPiece").get<double>(), user->id);
            } else if (action == "ship") {
                ShipForm form{body.at("mode").get<string>(), body.at("carrier").get<string>(),
                              body.value("trackingNo", ""), body.at("destination").get<string>(),
                              body.at("shipDate").get<string>()};
                result = shipments_.ship(poId, form, user->id);
            } else {
                result = shipments_.deliver(poId, body.at("deliveredDate").get<string>(), user->id);
            }
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The form is not valid. Please check it and try again."}});
            return;
        }
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch shipment action", error);
    }
}

// GET /api/merch/invoices
void MerchandiserController::handleListInvoices(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        json list = json::array();
        for (const Invoice& invoice : invoices_.listInvoices(0)) list.push_back(invoiceToJson(invoice, false));
        sendJson(response, 200, {{"ok", true}, {"invoices", list}});
    } catch (const exception& error) {
        serverError(response, "merch invoices", error);
    }
}

// GET /api/merch/invoices/{id}
void MerchandiserController::handleGetInvoice(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireMerchandiser(request, response)) return;
        auto invoice = invoices_.getInvoice(idOf(request));
        if (!invoice) {
            sendJson(response, 404, {{"ok", false}, {"message", "Invoice not found."}});
            return;
        }
        sendJson(response, 200, {{"ok", true}, {"invoice", invoiceToJson(*invoice, true)}});
    } catch (const exception& error) {
        serverError(response, "merch get invoice", error);
    }
}

// POST /api/merch/invoices/{id}/payments
void MerchandiserController::handleRecordPayment(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        PaymentForm form;
        try {
            form.amount = body.at("amount").get<double>();
            form.method = body.at("method").get<string>();
            form.bankRef = body.at("bankRef").get<string>();
            form.receivedOn = body.at("receivedOn").get<string>();
            form.note = body.value("note", "");
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The payment form is not valid."}});
            return;
        }
        InvoiceResult result = invoices_.recordPayment(idOf(request), form, user->id);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch record payment", error);
    }
}

// POST /api/merch/payments/{id}/confirm
// POST /api/merch/payments/{id}/reject
void MerchandiserController::handleDecidePayment(const httplib::Request& request, httplib::Response& response, bool confirm) {
    try {
        auto user = requireMerchandiser(request, response);
        if (!user) return;
        InvoiceResult result;
        if (confirm) {
            result = invoices_.confirmPayment(idOf(request), user->id);
        } else {
            json body = json::parse(request.body, nullptr, false);
            string reason = body.is_object() && body.value("reason", json()).is_string() ? body["reason"].get<string>() : "";
            result = invoices_.rejectPayment(idOf(request), user->id, reason);
        }
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "merch decide payment", error);
    }
}
