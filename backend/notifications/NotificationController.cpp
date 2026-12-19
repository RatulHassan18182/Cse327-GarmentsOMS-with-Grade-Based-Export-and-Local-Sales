#include "notifications/NotificationController.h"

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

// GET /api/notifications
// GET /api/notifications/count
// POST /api/notifications/{id}/read
// POST /api/notifications/read-all
void NotificationController::addRoutes(httplib::Server& server) {
    auto guarded = [this](auto handler) {
        return [this, handler](const httplib::Request& request, httplib::Response& response) {
            try {
                auto user = auth_.currentUser(AuthController::sessionToken(request));
                if (!user) {
                    sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
                    return;
                }
                handler(request, response, user->id);
            } catch (const exception& error) {
                cerr << "[notifications] " << error.what() << "\n";
                sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
            }
        };
    };

    server.Get("/api/notifications", guarded([this](const httplib::Request&, httplib::Response& rs, long long userId) {
        json list = json::array();
        for (const Notification& n : service_.latest(userId))
            list.push_back({{"id", n.id}, {"type", n.type}, {"title", n.title}, {"message", n.message},
                            {"link", n.link}, {"isRead", n.isRead}, {"createdAt", n.createdAt}});
        sendJson(rs, 200, {{"ok", true}, {"unread", service_.unreadCount(userId)}, {"notifications", list}});
    }));
    server.Get("/api/notifications/count", guarded([this](const httplib::Request&, httplib::Response& rs, long long userId) {
        sendJson(rs, 200, {{"ok", true}, {"unread", service_.unreadCount(userId)}});
    }));
    server.Post(R"(/api/notifications/(\d+)/read)", guarded([this](const httplib::Request& rq, httplib::Response& rs, long long userId) {
        long long id = 0;
        try { id = stoll(rq.matches[1]); } catch (...) {}
        service_.markRead(userId, id);
        sendJson(rs, 200, {{"ok", true}});
    }));
    server.Post("/api/notifications/read-all", guarded([this](const httplib::Request&, httplib::Response& rs, long long userId) {
        service_.markAllRead(userId);
        sendJson(rs, 200, {{"ok", true}});
    }));
}
