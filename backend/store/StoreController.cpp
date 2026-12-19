#include "store/StoreController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"
#include "orders/OrderMaterialsJson.h"
#include "shop/LocalOrderJson.h"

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

    json materialToJson(const Material& m) {
        return {{"id", m.id}, {"name", m.name}, {"category", m.category}, {"unit", m.unit},
                {"unitPrice", m.unitPrice}, {"supplierId", m.supplierId}, {"supplierName", m.supplierName},
                {"isActive", m.isActive}, {"onHand", m.onHand}, {"reorderLevel", m.reorderLevel},
                {"onOrder", m.onOrder}};
    }

    json supplierToJson(const Supplier& s) {
        return {{"id", s.id}, {"name", s.name}, {"contact", s.contact}, {"phone", s.phone},
                {"address", s.address}, {"isActive", s.isActive}, {"materials", s.materials}};
    }

    void sendResult(httplib::Response& response, const StoreResult& result) {
        if (result.ok)
            sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"id", result.id}});
        else
            sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    }

    optional<json> readBody(const httplib::Request& request, httplib::Response& response) {
        json body = json::parse(request.body, nullptr, false);
        if (!body.is_object()) {
            sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
            return nullopt;
        }
        return body;
    }

    json purchaseToJson(const Purchase& p) {
        return {{"id", p.id}, {"number", p.number}, {"supplierId", p.supplierId}, {"supplierName", p.supplierName},
                {"poId", p.poId}, {"poNumber", p.poNumber}, {"orderDate", p.orderDate}, {"expectedDate", p.expectedDate},
                {"receivedDate", p.receivedDate}, {"status", p.status}, {"note", p.note},
                {"createdBy", p.createdBy}, {"receivedBy", p.receivedBy}, {"total", p.total},
                {"lineCount", p.lineCount}, {"materialsText", p.materialsText}};
    }

    json storeOrderToJson(const OrderSummary& o) {
        return {{"id", o.id}, {"poNumber", o.poNumber}, {"buyerName", o.buyerName}, {"styleNo", o.styleNo},
                {"styleName", o.styleName}, {"garment", o.garment}, {"fabric", o.fabric}, {"colorName", o.colorName},
                {"colorHex", o.colorHex}, {"status", o.status}, {"quantity", o.quantity}, {"extra", o.extra}, {"toMake", o.toMake()},
                {"orderDate", o.orderDate}, {"deliveryDate", o.deliveryDate}};
    }

    void badForm(httplib::Response& response) {
        sendJson(response, 400, {{"ok", false}, {"message", "The form is not valid. Please check it and try again."}});
    }
}

void StoreController::addRoutes(httplib::Server& server) {
    server.Get("/api/store/materials", [this](const httplib::Request& rq, httplib::Response& rs) { handleListMaterials(rq, rs); });
    server.Post("/api/store/materials", [this](const httplib::Request& rq, httplib::Response& rs) { handleSaveMaterial(rq, rs, true); });
    server.Get(R"(/api/store/materials/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetMaterial(rq, rs); });
    server.Put(R"(/api/store/materials/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleSaveMaterial(rq, rs, false); });
    server.Post(R"(/api/store/materials/(\d+)/moves)", [this](const httplib::Request& rq, httplib::Response& rs) { handleMoveStock(rq, rs); });

    server.Get("/api/store/suppliers", [this](const httplib::Request& rq, httplib::Response& rs) { handleListSuppliers(rq, rs); });
    server.Post("/api/store/suppliers", [this](const httplib::Request& rq, httplib::Response& rs) { handleSaveSupplier(rq, rs, true); });
    server.Get(R"(/api/store/suppliers/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetSupplier(rq, rs); });
    server.Put(R"(/api/store/suppliers/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleSaveSupplier(rq, rs, false); });

    server.Get("/api/store/purchases", [this](const httplib::Request& rq, httplib::Response& rs) { handleListPurchases(rq, rs); });
    server.Post("/api/store/purchases", [this](const httplib::Request& rq, httplib::Response& rs) { handleCreatePurchase(rq, rs); });
    server.Get(R"(/api/store/purchases/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetPurchase(rq, rs); });
    server.Post(R"(/api/store/purchases/(\d+)/receive)", [this](const httplib::Request& rq, httplib::Response& rs) { handleReceivePurchase(rq, rs); });
    server.Post(R"(/api/store/purchases/(\d+)/cancel)", [this](const httplib::Request& rq, httplib::Response& rs) { handleCancelPurchase(rq, rs); });

    server.Get("/api/store/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleListOrders(rq, rs); });
    server.Get(R"(/api/store/orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleGetOrder(rq, rs); });
    server.Post(R"(/api/store/orders/(\d+)/issue)", [this](const httplib::Request& rq, httplib::Response& rs) { handleIssue(rq, rs, false); });
    server.Post(R"(/api/store/orders/(\d+)/issue-all)", [this](const httplib::Request& rq, httplib::Response& rs) { handleIssue(rq, rs, true); });

    server.Get("/api/store/shop-orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleShopOrders(rq, rs); });
    server.Get(R"(/api/store/shop-orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleShopOrder(rq, rs); });
    for (const string action : {"dispatch", "in-transit", "deliver", "cancel"})
        server.Post(R"(/api/store/shop-orders/(\d+)/)" + action,
                    [this, action](const httplib::Request& rq, httplib::Response& rs) { handleShopOrderAction(rq, rs, action); });
}

optional<SessionUser> StoreController::requireStoreOfficer(const httplib::Request& request,
                                                                httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "Store Officer" && user->role != "Admin") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only store officers can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/store/materials
void StoreController::handleListMaterials(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        json materials = json::array();
        for (const Material& m : service_.listMaterials()) materials.push_back(materialToJson(m));
        json suppliers = json::array();
        for (const Supplier& s : service_.listSuppliers()) suppliers.push_back(supplierToJson(s));
        sendJson(response, 200, {{"ok", true}, {"materials", materials}, {"suppliers", suppliers},
                                 {"categories", StoreService::categories()}});
    } catch (const exception& error) {
        serverError(response, "store materials", error);
    }
}

// GET /api/store/materials/{id}
void StoreController::handleGetMaterial(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        auto work = service_.getMaterial(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Material not found."}});
            return;
        }
        json material = materialToJson(work->material);
        material["moves"] = json::array();
        for (const StockMove& move : work->moves)
            material["moves"].push_back({{"id", move.id}, {"type", move.type}, {"quantity", move.quantity},
                                         {"note", move.note}, {"poNumber", move.poNumber},
                                         {"movedAt", move.movedAt}, {"movedBy", move.movedBy}});
        sendJson(response, 200, {{"ok", true}, {"material", material}});
    } catch (const exception& error) {
        serverError(response, "store get material", error);
    }
}

// POST /api/store/materials
// PUT /api/store/materials/{id}
void StoreController::handleSaveMaterial(const httplib::Request& request, httplib::Response& response, bool isNew) {
    auto body = readBody(request, response);
    if (!body) return;
    try {
        if (!requireStoreOfficer(request, response)) return;
        MaterialForm form;
        try {
            form.name = body->at("name").get<string>();
            form.category = body->at("category").get<string>();
            form.unit = body->at("unit").get<string>();
            form.unitPrice = body->at("unitPrice").get<double>();
            form.supplierId = body->value("supplierId", 0LL);
            form.reorderLevel = body->at("reorderLevel").get<double>();
            form.isActive = body->value("isActive", true);
        } catch (const json::exception&) {
            badForm(response);
            return;
        }
        long long id = isNew ? 0 : idOf(request);
        if (!isNew && id == 0) {
            sendJson(response, 404, {{"ok", false}, {"message", "Material not found."}});
            return;
        }
        sendResult(response, service_.saveMaterial(id, form));
    } catch (const exception& error) {
        serverError(response, "store save material", error);
    }
}

// POST /api/store/materials/{id}/moves
void StoreController::handleMoveStock(const httplib::Request& request, httplib::Response& response) {
    auto body = readBody(request, response);
    if (!body) return;
    try {
        auto user = requireStoreOfficer(request, response);
        if (!user) return;
        string type, note;
        double quantity = 0;
        try {
            type = body->at("type").get<string>();
            quantity = body->at("quantity").get<double>();
            note = body->value("note", "");
        } catch (const json::exception&) {
            badForm(response);
            return;
        }
        sendResult(response, service_.moveStock(idOf(request), type, quantity, note, user->id));
    } catch (const exception& error) {
        serverError(response, "store move stock", error);
    }
}

// GET /api/store/suppliers
void StoreController::handleListSuppliers(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        json suppliers = json::array();
        for (const Supplier& s : service_.listSuppliers()) suppliers.push_back(supplierToJson(s));
        sendJson(response, 200, {{"ok", true}, {"suppliers", suppliers}});
    } catch (const exception& error) {
        serverError(response, "store suppliers", error);
    }
}

// GET /api/store/suppliers/{id}
void StoreController::handleGetSupplier(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        auto work = service_.getSupplier(idOf(request));
        if (!work) {
            sendJson(response, 404, {{"ok", false}, {"message", "Supplier not found."}});
            return;
        }
        json supplier = supplierToJson(work->supplier);
        supplier["materialList"] = json::array();
        for (const Material& m : work->materials) supplier["materialList"].push_back(materialToJson(m));
        sendJson(response, 200, {{"ok", true}, {"supplier", supplier}});
    } catch (const exception& error) {
        serverError(response, "store get supplier", error);
    }
}

// POST /api/store/suppliers
// PUT /api/store/suppliers/{id}
void StoreController::handleSaveSupplier(const httplib::Request& request, httplib::Response& response, bool isNew) {
    auto body = readBody(request, response);
    if (!body) return;
    try {
        if (!requireStoreOfficer(request, response)) return;
        Supplier supplier;
        try {
            supplier.id = isNew ? 0 : idOf(request);
            supplier.name = body->at("name").get<string>();
            supplier.contact = body->value("contact", "");
            supplier.phone = body->value("phone", "");
            supplier.address = body->value("address", "");
            supplier.isActive = body->value("isActive", true);
        } catch (const json::exception&) {
            badForm(response);
            return;
        }
        if (!isNew && supplier.id == 0) {
            sendJson(response, 404, {{"ok", false}, {"message", "Supplier not found."}});
            return;
        }
        sendResult(response, service_.saveSupplier(supplier));
    } catch (const exception& error) {
        serverError(response, "store save supplier", error);
    }
}

// GET /api/store/purchases
void StoreController::handleListPurchases(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        json list = json::array();
        for (const Purchase& p : purchases_.listPurchases()) list.push_back(purchaseToJson(p));
        sendJson(response, 200, {{"ok", true}, {"purchases", list}});
    } catch (const exception& error) {
        serverError(response, "store purchases", error);
    }
}

// GET /api/store/purchases/{id}
void StoreController::handleGetPurchase(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        auto purchase = purchases_.getPurchase(idOf(request));
        if (!purchase) {
            sendJson(response, 404, {{"ok", false}, {"message", "Purchase not found."}});
            return;
        }
        json body = purchaseToJson(*purchase);
        body["lines"] = json::array();
        for (const PurchaseLine& line : purchase->lines)
            body["lines"].push_back({{"materialId", line.materialId}, {"materialName", line.materialName},
                                     {"unit", line.unit}, {"quantity", line.quantity}, {"unitPrice", line.unitPrice}});
        sendJson(response, 200, {{"ok", true}, {"purchase", body}});
    } catch (const exception& error) {
        serverError(response, "store get purchase", error);
    }
}

// POST /api/store/purchases
void StoreController::handleCreatePurchase(const httplib::Request& request, httplib::Response& response) {
    auto body = readBody(request, response);
    if (!body) return;
    try {
        auto user = requireStoreOfficer(request, response);
        if (!user) return;
        NewPurchase purchase;
        try {
            purchase.supplierId = body->at("supplierId").get<long long>();
            purchase.poId = body->value("poId", 0LL);
            purchase.expectedDate = body->value("expectedDate", "");
            purchase.note = body->value("note", "");
            json lines = body->at("lines");
            if (!lines.is_array()) throw json::type_error::create(302, "list expected", nullptr);
            for (const json& line : lines) {
                PurchaseLine item;
                item.materialId = line.at("materialId").get<long long>();
                item.quantity = line.at("quantity").get<double>();
                item.unitPrice = line.at("unitPrice").get<double>();
                purchase.lines.push_back(item);
            }
        } catch (const json::exception&) {
            badForm(response);
            return;
        }
        purchase.createdBy = user->id;
        sendResult(response, purchases_.createPurchase(purchase));
    } catch (const exception& error) {
        serverError(response, "store create purchase", error);
    }
}

// POST /api/store/purchases/{id}/receive
void StoreController::handleReceivePurchase(const httplib::Request& request, httplib::Response& response) {
    auto body = readBody(request, response);
    if (!body) return;
    try {
        auto user = requireStoreOfficer(request, response);
        if (!user) return;
        if (!body->value("receivedDate", json()).is_string()) {
            sendJson(response, 400, {{"ok", false}, {"field", "receivedDate"}, {"message", "Please pick a valid date."}});
            return;
        }
        sendResult(response, purchases_.receivePurchase(idOf(request), (*body)["receivedDate"].get<string>(), user->id));
    } catch (const exception& error) {
        serverError(response, "store receive purchase", error);
    }
}

// POST /api/store/purchases/{id}/cancel
void StoreController::handleCancelPurchase(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        sendResult(response, purchases_.cancelPurchase(idOf(request)));
    } catch (const exception& error) {
        serverError(response, "store cancel purchase", error);
    }
}

// GET /api/store/orders
void StoreController::handleListOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        auto statuses = materials_.statusByOrder();
        json list = json::array();
        for (const OrderSummary& order : materials_.orders()) {
            json item = storeOrderToJson(order);
            item["canIssue"] = OrderMaterialsService::isOpen(order.status);
            item["materials"] = materialStatusToJson(statuses.count(order.id) ? statuses[order.id] : MaterialStatus{});
            list.push_back(item);
        }
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "store orders", error);
    }
}

// GET /api/store/orders/{id}
void StoreController::handleGetOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        long long poId = idOf(request);
        auto order = materials_.order(poId);
        if (!order) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }
        json body = storeOrderToJson(*order);
        body["canIssue"] = OrderMaterialsService::isOpen(order->status);
        body["materials"] = materialStatusToJson(materials_.statusOf(poId));
        body["lines"] = json::array();
        for (const OrderMaterial& m : materials_.materialsOf(poId)) body["lines"].push_back(orderMaterialToJson(m));
        body["offList"] = json::array();
        for (const OrderMaterialRow& r : materials_.issuedOffList(poId))
            body["offList"].push_back({{"materialId", r.materialId}, {"name", r.name}, {"unit", r.unit}, {"issued", r.issued}});
        sendJson(response, 200, {{"ok", true}, {"order", body}});
    } catch (const exception& error) {
        serverError(response, "store get order", error);
    }
}

// POST /api/store/orders/{id}/issue
// POST /api/store/orders/{id}/issue-all
void StoreController::handleIssue(const httplib::Request& request, httplib::Response& response, bool all) {
    try {
        auto user = requireStoreOfficer(request, response);
        if (!user) return;
        MaterialsResult result;
        if (all) {
            result = materials_.issueAllInStock(idOf(request), user->id);
        } else {
            json body = json::parse(request.body, nullptr, false);
            if (!body.is_object() || !body.value("materialId", json()).is_number_integer() ||
                !body.value("quantity", json()).is_number()) {
                badForm(response);
                return;
            }
            result = materials_.issue(idOf(request), body["materialId"].get<long long>(),
                                      body["quantity"].get<double>(), user->id);
        }
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "store issue", error);
    }
}

// GET /api/store/shop-orders
void StoreController::handleShopOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        json list = json::array();
        for (const LocalOrder& o : fulfilment_.listOrders()) list.push_back(localOrderToJson(o, false, true));
        sendJson(response, 200, {{"ok", true}, {"orders", list}, {"couriers", FulfilmentService::couriers()}});
    } catch (const exception& error) {
        serverError(response, "store shop orders", error);
    }
}

// GET /api/store/shop-orders/{id}
void StoreController::handleShopOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        auto order = fulfilment_.getOrder(idOf(request));
        if (!order) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }
        sendJson(response, 200, {{"ok", true}, {"order", localOrderToJson(*order, true, true)}});
    } catch (const exception& error) {
        serverError(response, "store shop order", error);
    }
}

// POST /api/store/shop-orders/{id}/dispatch
// POST /api/store/shop-orders/{id}/in-transit
// POST /api/store/shop-orders/{id}/deliver
// POST /api/store/shop-orders/{id}/cancel
void StoreController::handleShopOrderAction(const httplib::Request& request, httplib::Response& response,
                                            const string& action) {
    try {
        if (!requireStoreOfficer(request, response)) return;
        json body = json::parse(request.body.empty() ? "{}" : request.body, nullptr, false);
        if (!body.is_object()) body = json::object();
        auto text = [&](const char* key) { return body.value(key, json()).is_string() ? body[key].get<string>() : string(); };
        long long id = idOf(request);
        FulfilmentResult result;
        if (action == "dispatch") result = fulfilment_.dispatch(id, text("courier"), text("trackingCode"));
        else if (action == "in-transit") result = fulfilment_.markInTransit(id);
        else if (action == "deliver") result = fulfilment_.markDelivered(id);
        else result = fulfilment_.cancel(id, text("reason"));
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        serverError(response, "store shop order action", error);
    }
}
