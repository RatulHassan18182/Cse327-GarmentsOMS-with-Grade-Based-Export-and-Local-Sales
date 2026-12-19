#include "shop/ShopController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"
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

    json productToJson(const ShopProductView& view) {
        const ShopProduct& p = view.product;
        json sizes = json::array();
        for (const ShopSize& s : view.sizes)
            sizes.push_back({{"poItemId", s.poItemId}, {"size", s.size}, {"available", s.available}});
        json body = {{"id", to_string(p.styleId) + "-" + p.grade}, {"styleId", p.styleId}, {"grade", p.grade},
                     {"gradeNote", p.gradeNote}, {"garment", p.garment}, {"fabric", p.fabric},
                     {"colorName", p.colorName}, {"colorHex", p.colorHex}, {"price", p.price},
                     {"regularPrice", p.regularPrice}, {"pieces", p.pieces}, {"sizes", sizes}};
        if (!view.defects.empty()) {
            body["defects"] = json::array();
            for (const ShopDefect& d : view.defects)
                body["defects"].push_back({{"name", d.name}, {"severity", d.severity}, {"pieces", d.pieces}});
        }
        return body;
    }

    void sendCheckout(httplib::Response& response, const CheckoutResult& r) {
        if (r.ok) sendJson(response, 200, {{"ok", true}, {"message", r.message}, {"orderId", r.orderId}, {"reference", r.reference}});
        else sendJson(response, 400, {{"ok", false}, {"field", r.field}, {"message", r.message}});
    }

    long long idOf(const httplib::Request& request) {
        try { return stoll(request.matches[1]); } catch (...) { return 0; }
    }

    json cartToJson(const CartView& cart) {
        json lines = json::array();
        for (const CartLine& l : cart.lines)
            lines.push_back({{"productId", to_string(l.styleId) + "-" + l.grade}, {"styleId", l.styleId},
                             {"grade", l.grade}, {"poItemId", l.poItemId}, {"size", l.size}, {"garment", l.garment},
                             {"fabric", l.fabric}, {"colorName", l.colorName}, {"colorHex", l.colorHex},
                             {"price", l.price}, {"regularPrice", l.regularPrice}, {"quantity", l.quantity}});
        return {{"lines", lines}, {"pieces", cart.pieces}, {"subtotal", cart.subtotal}, {"removed", cart.removed}};
    }
}

void ShopController::addRoutes(httplib::Server& server) {
    server.Get("/api/shop/products", [this](const httplib::Request& rq, httplib::Response& rs) { handleProducts(rq, rs); });
    server.Get(R"(/api/shop/products/(\d+)-(A1|A2|B|C))", [this](const httplib::Request& rq, httplib::Response& rs) { handleProduct(rq, rs); });
    server.Get("/api/shop/cart", [this](const httplib::Request& rq, httplib::Response& rs) { handleCart(rq, rs); });
    server.Post("/api/shop/cart", [this](const httplib::Request& rq, httplib::Response& rs) { handleCartChange(rq, rs, true); });
    server.Put("/api/shop/cart", [this](const httplib::Request& rq, httplib::Response& rs) { handleCartChange(rq, rs, false); });
    server.Get("/api/shop/checkout", [this](const httplib::Request& rq, httplib::Response& rs) { handleCheckoutInfo(rq, rs); });
    server.Post("/api/shop/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handlePlaceOrder(rq, rs); });
    server.Get("/api/shop/orders", [this](const httplib::Request& rq, httplib::Response& rs) { handleOrders(rq, rs); });
    server.Get(R"(/api/shop/orders/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleOrder(rq, rs); });
    server.Post(R"(/api/shop/orders/(\d+)/pay)", [this](const httplib::Request& rq, httplib::Response& rs) { handlePay(rq, rs); });
    server.Post(R"(/api/shop/orders/(\d+)/cancel)", [this](const httplib::Request& rq, httplib::Response& rs) { handleCancel(rq, rs); });
}

long long ShopController::requireCustomer(const httplib::Request& request, httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in to use your cart."}});
        return 0;
    }
    long long customerId = user->role == "Customer" ? service_.customerIdOf(user->id) : 0;
    if (customerId == 0) {
        sendJson(response, 403, {{"ok", false}, {"message", "Shopping needs a customer account. You are logged in as " +
                                                             user->role + "."}});
        return 0;
    }
    return customerId;
}

// GET /api/shop/products?collection=tshirts
void ShopController::handleProducts(const httplib::Request& request, httplib::Response& response) {
    try {
        string collection = request.get_param_value("collection");
        if (!ShopService::isCollection(collection)) {
            sendJson(response, 404, {{"ok", false}, {"message", "That collection doesn't exist."}});
            return;
        }
        json list = json::array();
        for (const ShopProductView& view : service_.listProducts(collection)) list.push_back(productToJson(view));
        sendJson(response, 200, {{"ok", true}, {"products", list}, {"gradePercents", service_.gradePercents()}});
    } catch (const exception& error) {
        serverError(response, "shop products", error);
    }
}

// GET /api/shop/products/{styleId}-{grade}
void ShopController::handleProduct(const httplib::Request& request, httplib::Response& response) {
    try {
        long long styleId = 0;
        try { styleId = stoll(request.matches[1]); } catch (...) {}
        auto view = service_.getProduct(styleId, request.matches[2]);
        if (!view) {
            sendJson(response, 404, {{"ok", false}, {"message", "This product is sold out or no longer in the shop."}});
            return;
        }
        sendJson(response, 200, {{"ok", true}, {"product", productToJson(*view)}});
    } catch (const exception& error) {
        serverError(response, "shop product", error);
    }
}

// GET /api/shop/cart
void ShopController::handleCart(const httplib::Request& request, httplib::Response& response) {
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        sendJson(response, 200, {{"ok", true}, {"cart", cartToJson(service_.cart(customerId))}});
    } catch (const exception& error) {
        serverError(response, "shop cart", error);
    }
}

// POST /api/shop/cart
// PUT /api/shop/cart
void ShopController::handleCartChange(const httplib::Request& request, httplib::Response& response, bool add) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("poItemId", json()).is_number_integer() ||
        !body.value("grade", json()).is_string() || !body.value("quantity", json()).is_number_integer()) {
        sendJson(response, 400, {{"ok", false}, {"message", "Please choose a size and a quantity."}});
        return;
    }
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        long long poItemId = body["poItemId"].get<long long>();
        string grade = body["grade"].get<string>();
        long long quantity = body["quantity"].get<long long>();
        ShopResult result = add ? service_.add(customerId, poItemId, grade, quantity)
                                : service_.setQuantity(customerId, poItemId, grade, quantity);
        if (!result.ok) {
            sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
            return;
        }
        sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"cart", cartToJson(service_.cart(customerId))}});
    } catch (const exception& error) {
        serverError(response, "shop cart change", error);
    }
}

// GET /api/shop/checkout
void ShopController::handleCheckoutInfo(const httplib::Request& request, httplib::Response& response) {
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        auto c = checkout_.customer(customerId).value_or(CustomerInfo{});
        sendJson(response, 200, {{"ok", true}, {"cart", cartToJson(service_.cart(customerId))},
                                 {"customer", {{"name", c.name}, {"phone", c.phone}, {"district", c.district}, {"address", c.address}}},
                                 {"districts", CheckoutService::districts()},
                                 {"rates", {{"vat", CheckoutService::VAT_RATE}, {"dhaka", CheckoutService::DHAKA_DELIVERY},
                                            {"outside", CheckoutService::OUTSIDE_DELIVERY}, {"express", CheckoutService::EXPRESS_FEE}}}});
    } catch (const exception& error) {
        serverError(response, "shop checkout info", error);
    }
}

// POST /api/shop/orders
void ShopController::handlePlaceOrder(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        CheckoutForm form;
        try {
            form.recipientName = body.value("recipientName", "");
            form.phone = body.value("phone", "");
            form.district = body.value("district", "");
            form.address = body.value("address", "");
            form.deliveryType = body.value("deliveryType", "");
            form.paymentMethod = body.value("paymentMethod", "");
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The checkout form is not valid."}});
            return;
        }
        sendCheckout(response, checkout_.placeOrder(customerId, form));
    } catch (const exception& error) {
        serverError(response, "shop place order", error);
    }
}

// GET /api/shop/orders
void ShopController::handleOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        json list = json::array();
        for (const LocalOrder& o : checkout_.orders(customerId)) list.push_back(localOrderToJson(o, false, false));
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        serverError(response, "shop orders", error);
    }
}

// GET /api/shop/orders/{id}
void ShopController::handleOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        auto order = checkout_.order(customerId, idOf(request));
        if (!order) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }
        sendJson(response, 200, {{"ok", true}, {"order", localOrderToJson(*order, true, false)}});
    } catch (const exception& error) {
        serverError(response, "shop order", error);
    }
}

// POST /api/shop/orders/{id}/pay
void ShopController::handlePay(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        PayForm form;
        try {
            form.method = body.value("method", "");
            form.wallet = body.value("wallet", "");
            form.otp = body.value("otp", "");
            form.pin = body.value("pin", "");
            form.cardNumber = body.value("cardNumber", "");
            form.expiry = body.value("expiry", "");
            form.cvv = body.value("cvv", "");
            form.cardName = body.value("cardName", "");
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The payment form is not valid."}});
            return;
        }
        sendCheckout(response, checkout_.pay(customerId, idOf(request), form));
    } catch (const exception& error) {
        serverError(response, "shop pay", error);
    }
}

// POST /api/shop/orders/{id}/cancel
void ShopController::handleCancel(const httplib::Request& request, httplib::Response& response) {
    try {
        long long customerId = requireCustomer(request, response);
        if (!customerId) return;
        sendCheckout(response, checkout_.cancel(customerId, idOf(request)));
    } catch (const exception& error) {
        serverError(response, "shop cancel", error);
    }
}
