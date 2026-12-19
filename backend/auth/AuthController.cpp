#include "auth/AuthController.h"

#include <iostream>
#include <nlohmann/json.hpp>

using namespace std;

using nlohmann::json;

namespace {
    void sendJson(httplib::Response& response, int status, const json& body) {
        response.status = status;
        response.set_content(body.dump(), "application/json");
    }
}

void AuthController::addRoutes(httplib::Server& server) {
    server.Post("/api/auth/register", [this](const httplib::Request& request, httplib::Response& response) {
        handleRegister(request, response);
    });
    server.Post("/api/auth/login", [this](const httplib::Request& request, httplib::Response& response) {
        handleLogin(request, response);
    });
    server.Post("/api/auth/verify-email", [this](const httplib::Request& request, httplib::Response& response) {
        handleVerifyEmail(request, response);
    });
    server.Post("/api/auth/resend-code", [this](const httplib::Request& request, httplib::Response& response) {
        handleResendCode(request, response);
    });
    server.Post("/api/auth/forgot-password", [this](const httplib::Request& request, httplib::Response& response) {
        handleForgotPassword(request, response);
    });
    server.Get("/api/auth/me", [this](const httplib::Request& request, httplib::Response& response) {
        handleMe(request, response);
    });
    server.Post("/api/auth/logout", [this](const httplib::Request& request, httplib::Response& response) {
        handleLogout(request, response);
    });
    server.Post("/api/auth/reset-password", [this](const httplib::Request& request, httplib::Response& response) {
        handleResetPassword(request, response);
    });
    server.Post("/api/auth/change-password", [this](const httplib::Request& request, httplib::Response& response) {
        handleChangePassword(request, response);
    });
    server.Post("/api/auth/photo", [this](const httplib::Request& request, httplib::Response& response) {
        handlePhoto(request, response);
    });
    server.Post("/api/auth/shop-emails", [this](const httplib::Request& request, httplib::Response& response) {
        handleShopEmails(request, response);
    });
}

namespace {
    void sendVerifyResult(httplib::Response& response, const VerifyResult& result) {
        switch (result.status) {
            case VerifyResult::Status::Done:
                sendJson(response, 200, {{"ok", true}, {"message", result.message}});
                break;
            case VerifyResult::Status::Invalid:
                sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
                break;
            case VerifyResult::Status::Failed:
                sendJson(response, 401, {{"ok", false}, {"field", result.field}, {"message", result.message}});
                break;
            case VerifyResult::Status::TooSoon:
                sendJson(response, 429, {{"ok", false}, {"message", result.message}});
                break;
            case VerifyResult::Status::AlreadyTaken:
                sendJson(response, 409, {{"ok", false}, {"message", result.message}});
                break;
        }
    }
}

// POST /api/auth/register
void AuthController::handleRegister(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    RegisterRequest form;
    form.firstName = body.value("firstName", "");
    form.lastName  = body.value("lastName", "");
    form.username  = body.value("username", "");
    form.email     = body.value("email", "");
    form.phone     = body.value("phone", "");
    form.address   = body.value("address", "");
    form.password  = body.value("password", "");
    form.role      = body.value("role", "");

    try {
        RegisterResult result = service_.registerUser(form);

        switch (result.status) {
            case RegisterResult::Status::CodeSent:
                sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"email", result.email}});
                break;
            case RegisterResult::Status::Invalid:
                sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
                break;
            case RegisterResult::Status::AlreadyTaken:
                sendJson(response, 409, {{"ok", false}, {"field", result.field}, {"message", result.message}});
                break;
        }
    } catch (const exception& error) {
        cerr << "[register] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/login
void AuthController::handleLogin(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    LoginRequest form;
    form.usernameOrEmail = body.value("usernameOrEmail", "");
    form.password        = body.value("password", "");

    try {
        LoginResult result = service_.login(form);

        switch (result.status) {
            case LoginResult::Status::LoggedIn: {
                // HttpOnly: page scripts can't read the cookie.
                // SameSite=Lax: other websites can't send it with their requests.
                int seconds = result.sessionDays * 24 * 60 * 60;
                response.set_header("Set-Cookie", "session=" + result.sessionToken +
                                    "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" + to_string(seconds));
                sendJson(response, 200, {{"ok", true}, {"message", result.message},
                                         {"user", {{"fullName", result.fullName}, {"role", result.role}}}});
                break;
            }
            case LoginResult::Status::Invalid:
                sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
                break;
            case LoginResult::Status::WrongDetails:
                sendJson(response, 401, {{"ok", false}, {"message", result.message}});
                break;
            case LoginResult::Status::Disabled:
                sendJson(response, 403, {{"ok", false}, {"message", result.message}});
                break;
        }
    } catch (const exception& error) {
        cerr << "[login] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/verify-email
void AuthController::handleVerifyEmail(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    VerifyRequest form;
    form.email = body.value("email", "");
    form.code  = body.value("code", "");

    try {
        sendVerifyResult(response, service_.verifyEmail(form));
    } catch (const exception& error) {
        cerr << "[verify-email] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/resend-code
void AuthController::handleResendCode(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    try {
        sendVerifyResult(response, service_.resendCode(body.value("email", "")));
    } catch (const exception& error) {
        cerr << "[resend-code] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "We could not send the email. Please try again later."}});
    }
}

// POST /api/auth/forgot-password
void AuthController::handleForgotPassword(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    try {
        sendVerifyResult(response, service_.forgotPassword(body.value("email", "")));
    } catch (const exception& error) {
        cerr << "[forgot-password] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/reset-password
void AuthController::handleResetPassword(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    ResetPasswordRequest form;
    form.email       = body.value("email", "");
    form.code        = body.value("code", "");
    form.newPassword = body.value("password", "");

    try {
        sendVerifyResult(response, service_.resetPassword(form));
    } catch (const exception& error) {
        cerr << "[reset-password] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/photo
void AuthController::handlePhoto(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("photo", json()).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        sendVerifyResult(response, service_.setPhoto(sessionToken(request), body["photo"].get<string>()));
    } catch (const exception& error) {
        cerr << "[photo] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/shop-emails
void AuthController::handleShopEmails(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("on", json()).is_boolean()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        sendVerifyResult(response, service_.setShopEmails(sessionToken(request), body["on"].get<bool>()));
    } catch (const exception& error) {
        cerr << "[shop-emails] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/change-password
void AuthController::handleChangePassword(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        sendVerifyResult(response, service_.changePassword(sessionToken(request), body.value("currentPassword", ""),
                                                           body.value("newPassword", "")));
    } catch (const exception& error) {
        cerr << "[change-password] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// The browser sends cookies as one header, e.g.  "theme=dark; session=ab12...".
string AuthController::sessionToken(const httplib::Request& request) {
    string cookies = request.get_header_value("Cookie");
    string name = "session=";

    size_t start = 0;
    while (start < cookies.size()) {
        size_t end = cookies.find(';', start);
        if (end == string::npos) end = cookies.size();
        string part = cookies.substr(start, end - start);
        size_t first = part.find_first_not_of(' ');
        if (first != string::npos && part.compare(first, name.size(), name) == 0)
            return part.substr(first + name.size());
        start = end + 1;
    }
    return "";
}

// GET /api/auth/me
void AuthController::handleMe(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = service_.currentUser(sessionToken(request));
        if (!user) {
            sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
            return;
        }
        // Logins from before "stay logged in" had a 7-day cookie: give the browser the long one again
        response.set_header("Set-Cookie", "session=" + sessionToken(request) +
                            "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" + to_string(3650 * 24 * 60 * 60));
        sendJson(response, 200, {{"ok", true}, {"user", {{"username", user->username},
                                                         {"fullName", user->fullName},
                                                         {"role", user->role},
                                                         {"photo", service_.photoOf(user->id)},
                                                         {"shopEmails", service_.shopEmailsOf(user->id)}}}});
    } catch (const exception& error) {
        cerr << "[me] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/auth/logout
void AuthController::handleLogout(const httplib::Request& request, httplib::Response& response) {
    try {
        service_.logout(sessionToken(request));
    } catch (const exception& error) {
        cerr << "[logout] " << error.what() << "\n";
    }
    response.set_header("Set-Cookie", "session=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0");
    sendJson(response, 200, {{"ok", true}});
}
