#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "orders/OrderDesignService.h"

using namespace std;

// GET /api/orders/{id}/design
class OrderDesignController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleGet(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    OrderDesignService service_;
};
