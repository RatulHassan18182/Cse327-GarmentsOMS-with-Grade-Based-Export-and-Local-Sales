#include "admin/AdminController.h"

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

    optional<json> readBody(const httplib::Request& request, httplib::Response& response) {
        json body = json::parse(request.body, nullptr, false);
        if (!body.is_object()) {
            sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
            return nullopt;
        }
        return body;
    }

    void sendResult(httplib::Response& response, const AdminResult& result) {
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    }

    void badForm(httplib::Response& response) {
        sendJson(response, 400, {{"ok", false}, {"message", "The form is not valid."}});
    }

    json userToJson(const AdminUser& u) {
        return {{"id", u.id}, {"username", u.username}, {"fullName", u.fullName}, {"email", u.email}, {"phone", u.phone},
                {"address", u.address}, {"role", u.role}, {"isActive", u.isActive}, {"waiting", u.waiting},
                {"isStaff", AuthService::isStaffRole(u.role)}, {"createdAt", u.createdAt}, {"company", u.company},
                {"orders", u.orders}, {"photo", u.photo}};
    }
}

void AdminController::addRoutes(httplib::Server& server) {
    server.Get("/api/admin/overview", [this](const httplib::Request& rq, httplib::Response& rs) { handleOverview(rq, rs); });
    server.Get("/api/admin/users", [this](const httplib::Request& rq, httplib::Response& rs) { handleUsers(rq, rs); });
    for (const char* action : {"approve", "decline", "active", "role"}) {
        string a = action;
        server.Post(R"(/api/admin/users/(\d+)/)" + a,
                    [this, a](const httplib::Request& rq, httplib::Response& rs) { handleUserAction(rq, rs, a); });
    }
    server.Get("/api/admin/settings", [this](const httplib::Request& rq, httplib::Response& rs) { handleSettings(rq, rs); });
    server.Post("/api/admin/lines", [this](const httplib::Request& rq, httplib::Response& rs) { handleAddLine(rq, rs); });
    server.Put(R"(/api/admin/lines/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleUpdateLine(rq, rs); });
    server.Post("/api/admin/defect-types", [this](const httplib::Request& rq, httplib::Response& rs) { handleAddDefect(rq, rs); });
    server.Put(R"(/api/admin/defect-types/(\d+))", [this](const httplib::Request& rq, httplib::Response& rs) { handleUpdateDefect(rq, rs); });
    server.Put("/api/admin/grade-prices", [this](const httplib::Request& rq, httplib::Response& rs) { handleGradePrices(rq, rs); });
    server.Put("/api/admin/exchange-rate", [this](const httplib::Request& rq, httplib::Response& rs) { handleExchangeRate(rq, rs); });
    server.Get("/api/admin/log", [this](const httplib::Request& rq, httplib::Response& rs) { handleLog(rq, rs); });
}

optional<SessionUser> AdminController::requireAdmin(const httplib::Request& request, httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "Admin") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only the admin can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/admin/overview
void AdminController::handleOverview(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        Overview o = service_.overview();
        bool starterPassword = auth_.usesStarterPassword(admin->id);
        sendJson(response, 200, {{"ok", true}, {"overview", {
            {"usersByRole", o.usersByRole}, {"waitingStaff", o.waitingStaff}, {"switchedOff", o.switchedOff},
            {"ordersByStatus", o.ordersByStatus}, {"openInquiries", o.openInquiries}, {"quotesWaiting", o.quotesWaiting},
            {"lateOrders", o.lateOrders}, {"exportOwed", o.exportOwed}, {"overdueInvoices", o.overdueInvoices},
            {"paymentsToConfirm", o.paymentsToConfirm}, {"shopSalesMonth", o.shopSalesMonth},
            {"shopOrdersMonth", o.shopOrdersMonth}, {"shopToSend", o.shopToSend}, {"piecesInShop", o.piecesInShop},
            {"lowStock", o.lowStock}, {"linesBusy", o.linesBusy}, {"linesActive", o.linesActive},
            {"starterPassword", starterPassword},
            {"exportPaid", o.exportPaid}, {"exportOverdue", o.exportOverdue}, {"shopSalesDaily", o.shopSalesDaily},
            {"gradesAllTime", o.gradesAllTime}}}});
    } catch (const exception& error) {
        serverError(response, "admin overview", error);
    }
}

// GET /api/admin/users
void AdminController::handleUsers(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        json list = json::array();
        for (const AdminUser& u : service_.users()) list.push_back(userToJson(u));
        sendJson(response, 200, {{"ok", true}, {"users", list}, {"myId", admin->id}});
    } catch (const exception& error) {
        serverError(response, "admin users", error);
    }
}

// POST /api/admin/users/{id}/approve | decline | active | role
void AdminController::handleUserAction(const httplib::Request& request, httplib::Response& response,
                                       const string& action) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        long long id = idOf(request);
        if (action == "approve") return sendResult(response, service_.approve(*admin, id));
        if (action == "decline") return sendResult(response, service_.decline(*admin, id));
        auto body = readBody(request, response);
        if (!body) return;
        if (action == "active") {
            if (!body->value("active", json()).is_boolean()) return badForm(response);
            return sendResult(response, service_.setActive(*admin, id, (*body)["active"].get<bool>()));
        }
        if (!body->value("role", json()).is_string()) return badForm(response);
        sendResult(response, service_.changeRole(*admin, id, (*body)["role"].get<string>()));
    } catch (const exception& error) {
        serverError(response, "admin user action", error);
    }
}

// GET /api/admin/settings
void AdminController::handleSettings(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireAdmin(request, response)) return;
        json lines = json::array(), defects = json::array(), grades = json::array();
        for (const auto& l : service_.lines())
            lines.push_back({{"id", l.id}, {"name", l.name}, {"isActive", l.isActive}, {"plans", l.plans}, {"allPlans", l.allPlans}});
        for (const auto& d : service_.defectTypes())
            defects.push_back({{"id", d.id}, {"name", d.name}, {"severity", d.severity}, {"grade", d.suggestedGrade},
                               {"isActive", d.isActive}, {"used", d.used}});
        for (const auto& g : service_.gradePrices())
            grades.push_back({{"code", g.code}, {"description", g.description}, {"destination", g.destination},
                              {"pricePercent", g.pricePercent}});
        sendJson(response, 200, {{"ok", true}, {"lines", lines}, {"defectTypes", defects}, {"grades", grades},
                                 {"exchangeRate", service_.exchangeRate()}});
    } catch (const exception& error) {
        serverError(response, "admin settings", error);
    }
}

// POST /api/admin/lines
void AdminController::handleAddLine(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        if (!body->value("name", json()).is_string()) return badForm(response);
        sendResult(response, service_.addLine(*admin, (*body)["name"].get<string>()));
    } catch (const exception& error) {
        serverError(response, "admin add line", error);
    }
}

// PUT /api/admin/lines/{id}
void AdminController::handleUpdateLine(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        if (!body->value("name", json()).is_string() || !body->value("isActive", json()).is_boolean()) return badForm(response);
        sendResult(response, service_.updateLine(*admin, idOf(request), (*body)["name"].get<string>(),
                                                 (*body)["isActive"].get<bool>()));
    } catch (const exception& error) {
        serverError(response, "admin update line", error);
    }
}

// POST /api/admin/defect-types
void AdminController::handleAddDefect(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        sendResult(response, service_.addDefectType(*admin, body->value("name", ""), body->value("severity", ""),
                                                    body->value("grade", "")));
    } catch (const json::exception&) {
        badForm(response);
    } catch (const exception& error) {
        serverError(response, "admin add defect type", error);
    }
}

// PUT /api/admin/defect-types/{id}
void AdminController::handleUpdateDefect(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        if (!body->value("isActive", json()).is_boolean()) return badForm(response);
        sendResult(response, service_.updateDefectType(*admin, idOf(request), body->value("name", ""),
                                                       body->value("severity", ""), body->value("grade", ""),
                                                       (*body)["isActive"].get<bool>()));
    } catch (const json::exception&) {
        badForm(response);
    } catch (const exception& error) {
        serverError(response, "admin update defect type", error);
    }
}

// PUT /api/admin/grade-prices
void AdminController::handleGradePrices(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        for (const char* code : {"A2", "B", "C"})
            if (!body->value(code, json()).is_number()) return badForm(response);
        sendResult(response, service_.setGradePrices(*admin, (*body)["A2"].get<double>(), (*body)["B"].get<double>(),
                                                     (*body)["C"].get<double>()));
    } catch (const exception& error) {
        serverError(response, "admin grade prices", error);
    }
}

// PUT /api/admin/exchange-rate
void AdminController::handleExchangeRate(const httplib::Request& request, httplib::Response& response) {
    try {
        auto admin = requireAdmin(request, response);
        if (!admin) return;
        auto body = readBody(request, response);
        if (!body) return;
        if (!body->value("rate", json()).is_number()) return badForm(response);
        sendResult(response, service_.setExchangeRate(*admin, (*body)["rate"].get<double>()));
    } catch (const exception& error) {
        serverError(response, "admin exchange rate", error);
    }
}

// GET /api/admin/log
void AdminController::handleLog(const httplib::Request& request, httplib::Response& response) {
    try {
        if (!requireAdmin(request, response)) return;
        json list = json::array();
        for (const LogEntry& e : service_.log())
            list.push_back({{"id", e.id}, {"adminName", e.adminName}, {"area", e.area}, {"action", e.action},
                            {"details", e.details}, {"createdAt", e.createdAt}});
        sendJson(response, 200, {{"ok", true}, {"entries", list}});
    } catch (const exception& error) {
        serverError(response, "admin log", error);
    }
}
