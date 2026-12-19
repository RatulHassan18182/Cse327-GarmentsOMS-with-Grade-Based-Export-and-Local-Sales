#include "auth/AuthService.h"

#include <algorithm>
#include <map>
#include <regex>
#include <stdexcept>
#include <thread>

#include "core/Database.h"
#include "core/Email.h"
#include "core/Security.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    // Admin is not here on purpose: nobody can sign up as Admin.
    const map<string, string> SIGN_UP_ROLES = {
        {"customer",           "Customer"},
        {"buyer",              "Buyer"},
        {"merchandiser",       "Merchandiser"},
        {"store_officer",      "Store Officer"},
        {"qc_inspector",       "QC Inspector"},
        {"production_manager", "Production Manager"},
    };

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        auto end = text.find_last_not_of(" \t\r\n");
        return text.substr(start, end - start + 1);
    }

    string toLower(string text) {
        transform(text.begin(), text.end(), text.begin(), ::tolower);
        return text;
    }

    RegisterResult invalid(const string& field, const string& message) {
        return {RegisterResult::Status::Invalid, field, message};
    }

    // A login lasts until the user clicks "Log out" (10 years is "forever" for a browser cookie).
    // It still ends early when the password changes or the admin switches the account off.
    const int SESSION_DAYS = 3650;
    const int CODE_MINUTES = 15;
    const int MAX_WRONG_CODES = 5;
    const int RESEND_WAIT_SECONDS = 60;
}

bool AuthService::isStaffRole(const string& role) {
    return role == "Merchandiser" || role == "Store Officer" || role == "QC Inspector" || role == "Production Manager";
}

RegisterResult AuthService::registerUser(RegisterRequest request) {
    request.firstName = trim(request.firstName);
    request.lastName  = trim(request.lastName);
    request.username  = trim(request.username);
    request.email     = toLower(trim(request.email));
    request.phone     = trim(request.phone);
    request.address   = trim(request.address);

    if (request.firstName.empty()) return invalid("firstName", "Please enter your first name.");
    if (request.lastName.empty())  return invalid("lastName", "Please enter your last name.");
    string fullName = request.firstName + " " + request.lastName;
    if (fullName.size() > 120)     return invalid("lastName", "Name is too long.");

    if (!regex_match(request.phone, regex("01[3-9][0-9]{8}")))
        return invalid("phone", "Use 11 digits, e.g. 017XXXXXXXX.");
    if (request.address.size() < 5)   return invalid("address", "Please enter your full address.");
    if (request.address.size() > 500) return invalid("address", "Address is too long.");

    if (!regex_match(request.username, regex("[A-Za-z0-9_]{3,20}")))
        return invalid("username", "3–20 letters, numbers or _ (no spaces).");
    if (request.email.size() > 160 || !regex_match(request.email, regex("[^\\s@]+@[^\\s@]+\\.[^\\s@]+")))
        return invalid("email", "Please enter a valid email.");

    auto role = SIGN_UP_ROLES.find(request.role);
    if (role == SIGN_UP_ROLES.end()) return invalid("role", "Please choose how you will use GarmentsOMS.");

    if (request.password.size() < 6) return invalid("password", "Password must be at least 6 characters.");

    if (users_.usernameExists(request.username))
        return {RegisterResult::Status::AlreadyTaken, "username", "This username is already taken."};
    if (users_.emailExists(request.email))
        return {RegisterResult::Status::AlreadyTaken, "email", "An account with this email already exists."};

    const string& roleName = role->second;
    auto roleId = users_.findRoleId(roleName);
    if (!roleId) throw runtime_error("Role '" + roleName + "' is missing from the roles table");

    NewUser user;
    user.roleId       = *roleId;
    user.username     = request.username;
    user.passwordHash = Security::hashPassword(request.password);
    user.fullName     = fullName;
    user.email        = request.email;
    user.phone        = request.phone;
    user.address      = request.address;
    user.isActive     = true;

    string code = Security::newVerificationCode();
    pending_.save(user, Security::sha256(code), CODE_MINUTES);

    emailCode(fullName, user.email, code, "to finish creating your account");
    return {RegisterResult::Status::CodeSent, "",
            "We sent a 6-digit code to " + user.email + ". Enter it to finish creating your account.", user.email};
}

LoginResult AuthService::login(const LoginRequest& request) {
    LoginResult result;

    string identifier = trim(request.usernameOrEmail);
    if (identifier.empty()) {
        result.status = LoginResult::Status::Invalid;
        result.field = "usernameOrEmail";
        result.message = "Please enter your username or email.";
        return result;
    }
    if (request.password.empty()) {
        result.status = LoginResult::Status::Invalid;
        result.field = "password";
        result.message = "Please enter your password.";
        return result;
    }

    // We give the same message for "no such user" and "wrong password",
    // so nobody can use the login form to find out which usernames exist.
    auto user = users_.findForLogin(identifier, toLower(identifier));
    if (!user || !Security::verifyPassword(request.password, user->passwordHash)) {
        result.status = LoginResult::Status::WrongDetails;
        result.message = "Wrong username/email or password.";
        return result;
    }

    if (!user->approved) {
        result.status = LoginResult::Status::Disabled;
        result.message = "Your account is waiting for the admin to approve it. We will email you when it is approved.";
        return result;
    }
    if (!user->isActive) {
        result.status = LoginResult::Status::Disabled;
        result.message = "This account is disabled. Please contact the admin.";
        return result;
    }

    // The browser gets the token; the database keeps only its hash.
    string token = Security::newSessionToken();
    sessions_.create(user->id, Security::sha256(token), SESSION_DAYS);

    result.status = LoginResult::Status::LoggedIn;
    result.message = "Welcome back, " + user->fullName + "!";
    result.sessionToken = token;
    result.sessionDays = SESSION_DAYS;
    result.fullName = user->fullName;
    result.role = user->role;
    return result;
}

VerifyResult AuthService::verifyEmail(const VerifyRequest& request) {
    string email = toLower(trim(request.email));
    string code = trim(request.code);

    if (!regex_match(code, regex("[0-9]{6}")))
        return {VerifyResult::Status::Invalid, "code", "Enter the 6-digit code from the email."};

    auto pending = pending_.findByEmail(email);
    if (!pending) {
        if (users_.emailExists(email)) return {VerifyResult::Status::Done, "", "Your account is already created. You can log in."};
        return {VerifyResult::Status::Failed, "code", "No sign-up is waiting for this email. Please register again."};
    }
    if (pending->expired)
        return {VerifyResult::Status::Failed, "code", "This code has expired. Press \"Send again\" for a new one."};
    if (pending->attempts >= MAX_WRONG_CODES)
        return {VerifyResult::Status::Failed, "code", "Too many wrong tries. Press \"Send again\" for a new code."};

    // We only stored the hash, so hash what the user typed and compare.
    if (Security::sha256(code) != pending->codeHash) {
        pending_.addWrongAttempt(email);
        return {VerifyResult::Status::Failed, "code", "Wrong code. Please check the email again."};
    }

    // Someone may have taken the username or email while this sign-up was waiting.
    if (users_.usernameExists(pending->user.username)) {
        pending_.remove(email);
        return {VerifyResult::Status::AlreadyTaken, "", "Sorry, that username was just taken. Please register again."};
    }
    if (users_.emailExists(email)) {
        pending_.remove(email);
        return {VerifyResult::Status::Done, "", "Your account is already created. You can log in."};
    }

    // Right code: create the account. The user row, its customer/buyer row
    // and removing the pending form all happen together.
    NewUser user = pending->user;
    string roleName = pending->roleName;
    user.approved = !isStaffRole(roleName);
    Database& db = Database::instance();
    long long userId = 0;
    db.beginTransaction();
    try {
        userId = users_.createUser(user);
        if (pending->roleName == "Customer") users_.createCustomer(userId, user.fullName, user.phone, user.address);
        if (pending->roleName == "Buyer")    users_.createBuyer(userId, user.fullName, user.email, user.phone, user.address);
        pending_.remove(email);
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }

    if (!user.approved) {
        NotificationService().toRole("Admin", "GENERAL", "Staff account to approve",
            user.fullName + " registered as " + roleName + ". Check the account and approve it.",
            "/admin/users.html#" + to_string(userId));
        return {VerifyResult::Status::Done, "",
                "Email verified and account created! Staff accounts need the admin's approval first: we will email you when you can log in."};
    }
    return {VerifyResult::Status::Done, "", "Email verified and account created! You can now log in."};
}

VerifyResult AuthService::resendCode(const string& emailInput) {
    string email = toLower(trim(emailInput));

    auto pending = pending_.findByEmail(email);
    if (!pending) {
        if (users_.emailExists(email)) return {VerifyResult::Status::Done, "", "Your account is already created. You can log in."};
        return {VerifyResult::Status::Invalid, "", "No sign-up is waiting for this email. Please register again."};
    }

    if (pending->secondsSinceSent < RESEND_WAIT_SECONDS) {
        int wait = RESEND_WAIT_SECONDS - pending->secondsSinceSent;
        return {VerifyResult::Status::TooSoon, "", "Please wait " + to_string(wait) + " seconds before asking again."};
    }

    string code = Security::newVerificationCode();
    pending_.changeCode(email, Security::sha256(code), CODE_MINUTES);
    emailCode(pending->user.fullName, email, code, "to finish creating your account");
    return {VerifyResult::Status::Done, "", "A new code was sent to " + email + "."};
}

optional<SessionUser> AuthService::currentUser(const string& sessionToken) {
    if (sessionToken.empty()) return nullopt;
    return sessions_.findUser(Security::sha256(sessionToken));
}

void AuthService::logout(const string& sessionToken) {
    if (!sessionToken.empty()) sessions_.remove(Security::sha256(sessionToken));
}

// The answer is the same whether or not the email has an account,
// so nobody can use this page to find out who is registered.
VerifyResult AuthService::forgotPassword(const string& emailInput) {
    string email = toLower(trim(emailInput));
    if (!regex_match(email, regex("[^\\s@]+@[^\\s@]+\\.[^\\s@]+")))
        return {VerifyResult::Status::Invalid, "email", "Please enter a valid email."};

    VerifyResult sent = {VerifyResult::Status::Done, "",
                         "If an account uses " + email + ", we sent it a 6-digit code."};

    auto user = users_.findByEmail(email);
    if (!user) return sent;

    // Asked again within 60 seconds: keep the code that was just sent
    auto old = resets_.findUnused(user->id);
    if (old && !old->expired && old->secondsSinceSent < RESEND_WAIT_SECONDS) return sent;

    string code = Security::newVerificationCode();
    resets_.save(user->id, Security::sha256(code), CODE_MINUTES);
    emailCode(user->fullName, email, code, "to reset your password");
    return sent;
}

VerifyResult AuthService::changePassword(const string& sessionToken, const string& currentPassword,
                                        const string& newPassword) {
    auto session = currentUser(sessionToken);
    if (!session) return {VerifyResult::Status::Failed, "", "Please log in again."};
    auto user = users_.findById(session->id);
    if (!user) return {VerifyResult::Status::Failed, "", "Please log in again."};

    if (currentPassword.empty()) return {VerifyResult::Status::Invalid, "currentPassword", "Enter your current password."};
    if (newPassword.size() < 6) return {VerifyResult::Status::Invalid, "newPassword", "Password must be at least 6 characters."};
    if (newPassword.size() > 128) return {VerifyResult::Status::Invalid, "newPassword", "That password is too long."};
    if (!Security::verifyPassword(currentPassword, user->passwordHash))
        return {VerifyResult::Status::Failed, "currentPassword", "Your current password is not right."};
    if (newPassword == currentPassword)
        return {VerifyResult::Status::Invalid, "newPassword", "Choose a password different from the current one."};

    users_.updatePassword(user->id, Security::hashPassword(newPassword));
    sessions_.removeOthers(user->id, Security::sha256(sessionToken));
    return {VerifyResult::Status::Done, "", "Password changed. Other devices where you were logged in are logged out."};
}

bool AuthService::usesStarterPassword(long long userId) {
    auto user = users_.findById(userId);
    return user && Security::verifyPassword(STARTER_ADMIN_PASSWORD, user->passwordHash);
}

string AuthService::photoOf(long long userId) {
    return users_.photoOf(userId);
}

namespace {
    const size_t MAX_PHOTO_LENGTH = 400000;

    // A JPEG or PNG written as a data URL (checked by hand: regex is slow on long text)
    bool isPhotoDataUrl(const string& src) {
        size_t start = 0;
        for (const string type : {"data:image/jpeg;base64,", "data:image/png;base64,"})
            if (src.compare(0, type.size(), type) == 0) start = type.size();
        if (start == 0 || src.size() == start || src.size() > MAX_PHOTO_LENGTH) return false;
        for (size_t i = start; i < src.size(); ++i) {
            char c = src[i];
            if (!isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '/' && c != '=') return false;
        }
        return true;
    }
}

VerifyResult AuthService::setPhoto(const string& sessionToken, const string& photo) {
    auto user = currentUser(sessionToken);
    if (!user) return {VerifyResult::Status::Failed, "", "Please log in again."};
    if (!photo.empty() && !isPhotoDataUrl(photo))
        return {VerifyResult::Status::Invalid, "photo", "The picture must be a JPG or PNG image."};
    users_.setPhoto(user->id, photo);
    return {VerifyResult::Status::Done, "", photo.empty() ? "Profile picture removed." : "Profile picture saved."};
}

bool AuthService::shopEmailsOf(long long userId) {
    return users_.shopEmailsOf(userId);
}

VerifyResult AuthService::setShopEmails(const string& sessionToken, bool on) {
    auto user = currentUser(sessionToken);
    if (!user) return {VerifyResult::Status::Failed, "", "Please log in again."};
    users_.setShopEmails(user->id, on);
    return {VerifyResult::Status::Done, "", on ? "You will get an email when new products reach the surplus shop."
                                               : "You won't get surplus-shop emails any more."};
}

VerifyResult AuthService::resetPassword(const ResetPasswordRequest& request) {
    string email = toLower(trim(request.email));
    string code = trim(request.code);

    if (!regex_match(code, regex("[0-9]{6}")))
        return {VerifyResult::Status::Invalid, "code", "Enter the 6-digit code from the email."};
    if (request.newPassword.size() < 6)
        return {VerifyResult::Status::Invalid, "password", "Password must be at least 6 characters."};

    auto user = users_.findByEmail(email);
    auto saved = user ? resets_.findUnused(user->id) : nullopt;
    if (!saved)
        return {VerifyResult::Status::Failed, "code", "Wrong code. Please check the email again."};
    if (saved->expired)
        return {VerifyResult::Status::Failed, "code", "This code has expired. Press \"Send again\" for a new one."};
    if (saved->attempts >= MAX_WRONG_CODES)
        return {VerifyResult::Status::Failed, "code", "Too many wrong tries. Press \"Send again\" for a new code."};

    if (Security::sha256(code) != saved->codeHash) {
        resets_.addWrongAttempt(saved->tokenId);
        return {VerifyResult::Status::Failed, "code", "Wrong code. Please check the email again."};
    }

    // Right code: save the new password, use up the code, and log the
    // account out everywhere (in case someone else was logged in).
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        users_.updatePassword(user->id, Security::hashPassword(request.newPassword));
        resets_.markUsed(saved->tokenId);
        sessions_.removeAllForUser(user->id);
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }

    return {VerifyResult::Status::Done, "", "Password changed! You can now log in with your new password."};
}

void AuthService::emailCode(const string& fullName, const string& email,
                            const string& code, const string& purpose) {
    string body =
        "Hi " + fullName + ",\n\n"
        "Your GarmentsOMS verification code is: " + code + "\n\n"
        "Enter it on the GarmentsOMS website " + purpose + ".\n"
        "It works for " + to_string(CODE_MINUTES) + " minutes.\n"
        "If you did not ask for this, you can ignore this email.\n\n"
        "GarmentsOMS";
    string subject = "Your GarmentsOMS code: " + code;

    // Talking to Gmail takes 2-3 seconds. We send the email on a separate thread,
    // so the page gets its answer at once instead of waiting for Gmail.
    thread([email, subject, body] {
        Email::send(email, subject, body);
    }).detach();
}
