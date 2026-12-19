#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "dashboard/DashboardService.h"

using namespace std;

class DashboardController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleDashboard(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    DashboardService service_;
};
