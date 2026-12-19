#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "grading/InspectionService.h"

using namespace std;

class InspectionController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleListOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetOrder(const httplib::Request& request, httplib::Response& response);
    void handleRecordInspection(const httplib::Request& request, httplib::Response& response);

    optional<SessionUser> requireInspector(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    InspectionService service_;
};
