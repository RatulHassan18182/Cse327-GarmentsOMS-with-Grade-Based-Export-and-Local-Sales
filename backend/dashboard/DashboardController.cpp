#include "dashboard/DashboardController.h"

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

    json tileToJson(const DashTile& t) {
        return {{"label", t.label}, {"value", t.value}, {"note", t.note}, {"link", t.link}, {"warn", t.warn}};
    }
}

void DashboardController::addRoutes(httplib::Server& server) {
    server.Get("/api/dashboard", [this](const httplib::Request& rq, httplib::Response& rs) { handleDashboard(rq, rs); });
}

// GET /api/dashboard[?role=...]
void DashboardController::handleDashboard(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = auth_.currentUser(AuthController::sessionToken(request));
        if (!user) {
            sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
            return;
        }
        string role = user->role;
        if (role == "Admin" && request.has_param("role")) role = request.get_param_value("role");
        if (!DashboardService::hasDashboard(role)) {
            sendJson(response, 403, {{"ok", false}, {"message", "There is no dashboard for this account."}});
            return;
        }

        Dashboard d = service_.forRole(role);
        json todo = json::array(), sections = json::array(), charts = json::array();
        for (const DashChart& c : d.charts) {
            json series = json::array();
            for (const DashSeries& s : c.series) series.push_back({{"name", s.name}, {"values", s.values}});
            charts.push_back({{"title", c.title}, {"note", c.note}, {"type", c.type}, {"palette", c.palette},
                              {"unit", c.unit}, {"link", c.link}, {"stacked", c.stacked}, {"labels", c.labels},
                              {"series", series}, {"emptyText", c.emptyText}});
        }
        for (const DashTile& t : d.todo) todo.push_back(tileToJson(t));
        for (const DashSection& s : d.sections) {
            json numbers = json::array(), items = json::array();
            for (const DashTile& t : s.numbers) numbers.push_back(tileToJson(t));
            for (const DashItem& i : s.items)
                items.push_back({{"title", i.title}, {"detail", i.detail}, {"tag", i.tag}, {"link", i.link},
                                 {"warn", i.warn}, {"done", i.done}, {"total", i.total}});
            sections.push_back({{"title", s.title}, {"link", s.link}, {"numbers", numbers}, {"items", items},
                                {"emptyText", s.emptyText}});
        }
        sendJson(response, 200, {{"ok", true}, {"dashboard", {{"role", d.role}, {"todo", todo}, {"charts", charts}, {"sections", sections}}}});
    } catch (const exception& error) {
        cerr << "[dashboard] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}
