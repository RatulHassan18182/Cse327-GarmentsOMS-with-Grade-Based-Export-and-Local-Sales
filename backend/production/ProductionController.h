#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "production/ProductionService.h"

using namespace std;

class ProductionController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleListOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetOrder(const httplib::Request& request, httplib::Response& response);
    void handleSavePlan(const httplib::Request& request, httplib::Response& response);
    void handleAddRecord(const httplib::Request& request, httplib::Response& response);

    optional<SessionUser> requireManager(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    ProductionService service_;
};
