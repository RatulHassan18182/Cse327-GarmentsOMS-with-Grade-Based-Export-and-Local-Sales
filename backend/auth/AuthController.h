#pragma once
#include <httplib.h>

#include "auth/AuthService.h"

using namespace std;

class AuthController {
public:
    void addRoutes(httplib::Server& server);

    static string sessionToken(const httplib::Request& request);

private:
    void handleRegister(const httplib::Request& request, httplib::Response& response);
    void handleLogin(const httplib::Request& request, httplib::Response& response);
    void handleVerifyEmail(const httplib::Request& request, httplib::Response& response);
    void handleResendCode(const httplib::Request& request, httplib::Response& response);
    void handleForgotPassword(const httplib::Request& request, httplib::Response& response);
    void handleResetPassword(const httplib::Request& request, httplib::Response& response);
    void handleChangePassword(const httplib::Request& request, httplib::Response& response);
    void handleMe(const httplib::Request& request, httplib::Response& response);
    void handlePhoto(const httplib::Request& request, httplib::Response& response);
    void handleShopEmails(const httplib::Request& request, httplib::Response& response);
    void handleLogout(const httplib::Request& request, httplib::Response& response);

    AuthService service_;
};
