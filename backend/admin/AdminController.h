#pragma once
#include <httplib.h>
#include <optional>

#include "admin/AdminService.h"
#include "auth/AuthService.h"

using namespace std;

class AdminController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleOverview(const httplib::Request& request, httplib::Response& response);
    void handleUsers(const httplib::Request& request, httplib::Response& response);
    void handleUserAction(const httplib::Request& request, httplib::Response& response, const string& action);
    void handleSettings(const httplib::Request& request, httplib::Response& response);
    void handleAddLine(const httplib::Request& request, httplib::Response& response);
    void handleUpdateLine(const httplib::Request& request, httplib::Response& response);
    void handleAddDefect(const httplib::Request& request, httplib::Response& response);
    void handleUpdateDefect(const httplib::Request& request, httplib::Response& response);
    void handleGradePrices(const httplib::Request& request, httplib::Response& response);
    void handleExchangeRate(const httplib::Request& request, httplib::Response& response);
    void handleLog(const httplib::Request& request, httplib::Response& response);

    optional<SessionUser> requireAdmin(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    AdminService service_;
};
