#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "notifications/NotificationService.h"

using namespace std;

class NotificationController {
public:
    void addRoutes(httplib::Server& server);

private:
    AuthService auth_;
    NotificationService service_;
};
