#pragma once
#include <optional>
#include <string>

#include "auth/SessionRepository.h"
#include "auth/UserRepository.h"
#include "auth/PasswordResetRepository.h"
#include "auth/PendingRegistrationRepository.h"

using namespace std;

struct RegisterRequest {
    string firstName;
    string lastName;
    string username;
    string email;
    string phone;
    string address;
    string password;
    string role;
};

struct RegisterResult {
    enum class Status { CodeSent, Invalid, AlreadyTaken };
    Status status = Status::CodeSent;
    string field;
    string message;
    string email;
};

struct LoginRequest {
    string usernameOrEmail;
    string password;
};

struct LoginResult {
    enum class Status { LoggedIn, Invalid, WrongDetails, Disabled };
    Status status = Status::LoggedIn;
    string field;
    string message;
    string sessionToken;
    int sessionDays = 0;
    string fullName;
    string role;
};

struct VerifyRequest {
    string email;
    string code;
};

struct ResetPasswordRequest {
    string email;
    string code;
    string newPassword;
};

struct VerifyResult {
    enum class Status { Done, Invalid, Failed, TooSoon, AlreadyTaken };
    Status status = Status::Done;
    string field;
    string message;
};

class AuthService {
public:
    static constexpr const char* STARTER_ADMIN_PASSWORD = "Admin@123";

    static bool isStaffRole(const string& role);

    RegisterResult registerUser(RegisterRequest request);
    LoginResult login(const LoginRequest& request);
    VerifyResult verifyEmail(const VerifyRequest& request);
    VerifyResult resendCode(const string& email);
    VerifyResult forgotPassword(const string& email);

    optional<SessionUser> currentUser(const string& sessionToken);
    void logout(const string& sessionToken);
    VerifyResult resetPassword(const ResetPasswordRequest& request);
    VerifyResult changePassword(const string& sessionToken, const string& currentPassword,
                                const string& newPassword);
    bool usesStarterPassword(long long userId);
    string photoOf(long long userId);
    VerifyResult setPhoto(const string& sessionToken, const string& photo);
    // "Email me about new surplus products": on = the user is an observer of the surplus shop
    bool shopEmailsOf(long long userId);
    VerifyResult setShopEmails(const string& sessionToken, bool on);

private:
    void emailCode(const string& fullName, const string& email,
                   const string& code, const string& purpose);

    UserRepository users_;
    SessionRepository sessions_;
    PendingRegistrationRepository pending_;
    PasswordResetRepository resets_;
};
