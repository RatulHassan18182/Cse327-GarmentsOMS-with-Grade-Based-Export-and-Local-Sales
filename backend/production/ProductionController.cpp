#include "production/ProductionController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"
#include "orders/OrderMaterialsJson.h"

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

    long long idOf(const httplib::Request& request) {
        try { return stoll(request.matches[1]); } catch (...) { return 0; }
    }

    json orderToJson(const ProductionOrder& item) {
        const OrderSummary& order = item.order;
        json plan = nullptr;
        if (item.plan)
            plan = {{"lineId", item.plan->lineId}, {"lineName", item.plan->lineName},
                    {"startDate", item.plan->startDate}, {"deadline", item.plan->deadline}};
        return {{"id", order.id}, {"buyerName", order.buyerName}, {"poNumber", order.poNumber},
                {"styleNo", order.styleNo}, {"styleName", order.styleName}, {"garment", order.garment},
                {"fabric", order.fabric}, {"colorName", order.colorName}, {"colorHex", order.colorHex},
                {"orderDate", order.orderDate}, {"deliveryDate", order.deliveryDate}, {"status", order.status},
                {"quantity", order.quantity}, {"extra", order.extra}, {"toMake", order.toMake()}, {"plan", plan},
                {"cut", item.totals.cutting}, {"sewn", item.totals.sewing}, {"finished", item.totals.finishing}};
    }

    void sendResult(httplib::Response& response, const ProductionResult& result) {
        if (result.ok)
            sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else
            sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    }
}

void ProductionController::addRoutes(httplib::Server& server) {
    server.Get("/api/production/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleListOrders(rq, rs); });
    server.Get(R"(/api/production/orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetOrder(rq, rs); });
    server.Put(R"(/api/production/orders/(\d+)/plan)", [this](const httplib::Request& rq, httplib::Response& rs) { handleSavePlan(rq, rs); });
    server.Post(R"(/api/production/orders/(\d+)/records)", [this](const httplib::Request& rq, httplib::Response& rs) { handleAddRecord(rq, rs); });
}

optional<SessionUser> ProductionController::requireManager(const httplib::Request& request,
                                                               httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "Production Manager" && user->role != "Admin") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only production managers can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/production/orders
void ProductionController::handleListOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireManager(request, response)) return;
        json list = json::array();
        for (const ProductionOrder& item : service_.listOrders()) list.push_back(orderToJson(item));
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "production orders", error);
    }
}

// GET /api/production/orders/{id}
void ProductionController::handleGetOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireManager(request, response)) return;
        auto work = service_.getOrder(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }

        json order = orderToJson(work->item);
        order["canPlan"] = work->canPlan;
        order["canRecord"] = work->canRecord;
        order["graded"] = work->graded;
        order["materials"] = materialStatusToJson(work->materials);
        order["sizes"] = json::array();
        for (const OrderLine& line : work->sizes)
            order["sizes"].push_back({{"size", line.size}, {"quantity", line.quantity}, {"extra", line.extra}});
        order["records"] = json::array();
        for (const ProductionRecord& record : work->records)
            order["records"].push_back({{"id", record.id}, {"stage", record.stage}, {"quantity", record.quantity},
                                        {"recordDate", record.recordDate}, {"recordedBy", record.recordedBy}});
        order["lines"] = json::array();
        for (const ProductionLine& line : work->lines)
            if (line.isActive || (work->item.plan && work->item.plan->lineId == line.id))
                order["lines"].push_back({{"id", line.id}, {"name", line.name}});
        sendJson(response, 200, {{"ok", true}, {"order", order}});
    } catch (const exception& error) {
        serverError(response, "production get order", error);
    }
}

// PUT /api/production/orders/{id}/plan
void ProductionController::handleSavePlan(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("lineId", json()).is_number_integer() ||
        !body.value("startDate", json()).is_string() || !body.value("deadline", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "Please choose a line, a start date and a deadline."}});
        return;
    }
    try {
        if (!requireManager(request, response)) return;
        sendResult(response, service_.savePlan(idOf(request), body["lineId"].get<long long>(),
                                               body["startDate"].get<string>(), body["deadline"].get<string>()));
    } catch (const exception& error) {
        serverError(response, "production save plan", error);
    }
}

// POST /api/production/orders/{id}/records
void ProductionController::handleAddRecord(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("stage", json()).is_string() ||
        !body.value("quantity", json()).is_number_integer() || !body.value("recordDate", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "Please choose a stage, the pieces and a date."}});
        return;
    }
    try {
        auto user = requireManager(request, response);
        if (!user) return;
        sendResult(response, service_.addRecord(idOf(request), body["stage"].get<string>(),
                                                body["quantity"].get<long long>(), body["recordDate"].get<string>(),
                                                user->id));
    } catch (const exception& error) {
        serverError(response, "production add record", error);
    }
}
