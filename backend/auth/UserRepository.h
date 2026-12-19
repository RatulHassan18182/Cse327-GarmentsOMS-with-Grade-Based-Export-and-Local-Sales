#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct NewUser {
    int roleId = 0;
    string username;
    string passwordHash;
    string fullName;
    string email;
    string phone;
    string address;
    bool isActive = true;
    bool approved = true;
};

struct LoginUser {
    long long id = 0;
    string username;
    string fullName;
    string role;
    string passwordHash;
    bool isActive = false;
    bool approved = false;
};

struct UserByEmail {
    long long id = 0;
    string fullName;
};

struct EmailUser {
    string fullName;
    string email;
    bool wantsShopEmails = true;
};

class UserRepository {
public:
    optional<int> findRoleId(const string& roleName);
    bool usernameExists(const string& username);
    bool emailExists(const string& email);
    optional<LoginUser> findForLogin(const string& username, const string& email);
    optional<LoginUser> findById(long long userId);
    optional<UserByEmail> findByEmail(const string& email);
    void updatePassword(long long userId, const string& passwordHash);
    string photoOf(long long userId);
    void setPhoto(long long userId, const string& photo);
    bool shopEmailsOf(long long userId);
    void setShopEmails(long long userId, bool on);
    vector<EmailUser> verifiedUsers();

    long long createUser(const NewUser& user);
    void createCustomer(long long userId, const string& name,
                        const string& phone, const string& address);
    void createBuyer(long long userId, const string& name, const string& email,
                     const string& phone, const string& address);
};
