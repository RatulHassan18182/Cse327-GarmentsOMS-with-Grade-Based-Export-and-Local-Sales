#include "grading/InspectionController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"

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

    json orderToJson(const OrderSummary& order) {
        return {{"id", order.id}, {"buyerName", order.buyerName}, {"poNumber", order.poNumber},
                {"styleNo", order.styleNo}, {"styleName", order.styleName}, {"garment", order.garment},
                {"fabric", order.fabric}, {"colorName", order.colorName}, {"colorHex", order.colorHex},
                {"orderDate", order.orderDate}, {"deliveryDate", order.deliveryDate}, {"status", order.status},
                {"quantity", order.quantity}, {"extra", order.extra}, {"toMake", order.toMake()}, {"unitPrice", order.unitPrice}};
    }
}

void InspectionController::addRoutes(httplib::Server& server) {
    server.Get("/api/qc/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleListOrders(rq, rs); });
    server.Get(R"(/api/qc/orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetOrder(rq, rs); });
    server.Post(R"(/api/qc/orders/(\d+)/inspections)", [this](const httplib::Request& rq, httplib::Response& rs) { handleRecordInspection(rq, rs); });
}

optional<SessionUser> InspectionController::requireInspector(const httplib::Request& request,
                                                                  httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "QC Inspector" && user->role != "Admin") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only QC inspectors can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/qc/orders
void InspectionController::handleListOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireInspector(request, response)) return;
        json list = json::array();
        for (const QcOrder& item : service_.listOrders()) {
            json order = orderToJson(item.order);
            order["graded"] = item.graded;
            list.push_back(order);
        }
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "qc orders", error);
    }
}

// GET /api/qc/orders/{id}
void InspectionController::handleGetOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireInspector(request, response)) return;
        auto work = service_.getOrder(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }

        json order = orderToJson(work->order);
        order["canInspect"] = work->canInspect;
    order["finished"] = work->finished;
        order["sizes"] = json::array();
        long long graded = 0;
        for (const SizeProgress& size : work->sizes) {
            order["sizes"].push_back({{"poItemId", size.poItemId}, {"size", size.size},
                                      {"ordered", size.ordered}, {"graded", size.graded}});
            graded += size.graded;
        }
        order["graded"] = graded;
        order["gradeTotals"] = work->gradeTotals;
        order["inspections"] = json::array();
        for (const InspectionRecord& record : work->inspections)
            order["inspections"].push_back({{"id", record.id}, {"batchNo", record.batchNo},
                                            {"inspectedOn", record.inspectedOn}, {"inspector", record.inspector},
                                            {"pieces", record.pieces}, {"grades", record.grades},
                                            {"defects", record.defects}});
        order["grades"] = json::array();
        for (const Grade& grade : work->grades)
            order["grades"].push_back({{"code", grade.code}, {"description", grade.description},
                                       {"destination", grade.destination}, {"pricePercent", grade.pricePercent}});
        order["defectTypes"] = json::array();
        for (const DefectType& type : work->defectTypes)
            order["defectTypes"].push_back({{"id", type.id}, {"name", type.name}, {"severity", type.severity},
                                            {"suggestedGrade", type.suggestedGrade}});
        sendJson(response, 200, {{"ok", true}, {"order", order}});
    } catch (const exception& error) {
        serverError(response, "qc get order", error);
    }
}

// POST /api/qc/orders/{id}/inspections
void InspectionController::handleRecordInspection(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        auto user = requireInspector(request, response);
        if (!user) return;

        InspectionForm form;
        try {
            json sizes = body.value("sizes", json::array());
            json defects = body.value("defects", json::array());
            if (!sizes.is_array() || !defects.is_array()) throw json::type_error::create(302, "lists expected", nullptr);
            for (const json& item : sizes)
                form.sizes.push_back({item.at("poItemId").get<long long>(), item.at("quantity").get<long long>()});
            for (const json& item : defects)
                form.defects.push_back({item.at("defectTypeId").get<long long>(), item.at("poItemId").get<long long>(),
                                        item.at("pieces").get<long long>(), item.at("grade").get<string>(),
                                        item.value("remarks", "")});
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The inspection form is not valid."}});
            return;
        }

        InspectionResult result = service_.recordInspection(idOf(request), user->id, form);
        if (result.ok)
            sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"inspectionId", result.inspectionId}});
        else
            sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "qc record inspection", error);
    }
}
