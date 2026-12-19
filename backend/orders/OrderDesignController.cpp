#include "orders/OrderDesignController.h"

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
}

void OrderDesignController::addRoutes(httplib::Server& server) {
    server.Get(R"(/api/orders/(\d+)/design)", [this](const httplib::Request& rq, httplib::Response& rs) { handleGet(rq, rs); });
}

// GET /api/orders/{id}/design
void OrderDesignController::handleGet(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = auth_.currentUser(AuthController::sessionToken(request));
        if (!user) {
            sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
            return;
        }
        long long poId = 0;
        try { poId = stoll(request.matches[1]); } catch (...) {}
        auto design = service_.forUser(*user, poId);
        if (!design) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }
        json prints = json::array();
        for (const SavedPrint& p : design->prints)
            prints.push_back({{"position", p.position}, {"kind", p.kind}, {"text", p.text}, {"logo", p.logo}});
        json file = design->designFile.data.empty() ? json(nullptr)
            : json{{"name", design->designFile.name}, {"data", design->designFile.data}};
        sendJson(response, 200, {{"ok", true}, {"design", {{"printMethod", design->printMethod}, {"prints", prints},
                                                             {"designFile", file}}}});
    } catch (const exception& error) {
        cerr << "[order design] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}
