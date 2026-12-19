#include "auth/UserRepository.h"

#include "core/Database.h"

using namespace std;

optional<int> UserRepository::findRoleId(const string& roleName) {
    auto rows = Database::instance().query(
        "SELECT role_id FROM roles WHERE name = ?", {roleName});
    if (rows.empty()) return nullopt;
    return stoi(rows[0][0]);
}

bool UserRepository::usernameExists(const string& username) {
    auto rows = Database::instance().query(
        "SELECT 1 FROM users WHERE username = ?", {username});
    return !rows.empty();
}

bool UserRepository::emailExists(const string& email) {
    auto rows = Database::instance().query(
        "SELECT 1 FROM users WHERE email = ?", {email});
    return !rows.empty();
}

optional<LoginUser> UserRepository::findById(long long userId) {
    auto rows = Database::instance().query(
        "SELECT u.user_id, u.username, u.full_name, r.name, u.password_hash, u.is_active, u.approval_status = 'Approved' "
        "FROM users u JOIN roles r ON r.role_id = u.role_id WHERE u.user_id = ?", {to_string(userId)});
    if (rows.empty()) return nullopt;
    LoginUser user;
    user.id           = stoll(rows[0][0]);
    user.username     = rows[0][1];
    user.fullName     = rows[0][2];
    user.role         = rows[0][3];
    user.passwordHash = rows[0][4];
    user.isActive     = rows[0][5] == "1";
    user.approved     = rows[0][6] == "1";
    return user;
}

optional<LoginUser> UserRepository::findForLogin(const string& username, const string& email) {
    auto rows = Database::instance().query(
        "SELECT u.user_id, u.username, u.full_name, r.name, u.password_hash, u.is_active, "
        "u.approval_status = 'Approved' "
        "FROM users u JOIN roles r ON r.role_id = u.role_id "
        "WHERE u.username = ? OR u.email = ? LIMIT 1",
        {username, email});
    if (rows.empty()) return nullopt;

    LoginUser user;
    user.id           = stoll(rows[0][0]);
    user.username     = rows[0][1];
    user.fullName     = rows[0][2];
    user.role         = rows[0][3];
    user.passwordHash = rows[0][4];
    user.isActive     = rows[0][5] == "1";
    user.approved     = rows[0][6] == "1";
    return user;
}

optional<UserByEmail> UserRepository::findByEmail(const string& email) {
    auto rows = Database::instance().query(
        "SELECT user_id, full_name FROM users WHERE email = ?", {email});
    if (rows.empty()) return nullopt;

    UserByEmail user;
    user.id       = stoll(rows[0][0]);
    user.fullName = rows[0][1];
    return user;
}

void UserRepository::updatePassword(long long userId, const string& passwordHash) {
    Database::instance().execute(
        "UPDATE users SET password_hash = ? WHERE user_id = ?",
        {passwordHash, to_string(userId)});
}

string UserRepository::photoOf(long long userId) {
    auto rows = Database::instance().query("SELECT COALESCE(photo, '') FROM users WHERE user_id = ?",
                                           {to_string(userId)});
    return rows.empty() ? "" : rows[0][0];
}

void UserRepository::setPhoto(long long userId, const string& photo) {
    Database::instance().execute("UPDATE users SET photo = NULLIF(?, '') WHERE user_id = ?",
                                 {photo, to_string(userId)});
}

bool UserRepository::shopEmailsOf(long long userId) {
    auto rows = Database::instance().query("SELECT shop_emails FROM users WHERE user_id = ?",
                                           {to_string(userId)});
    return rows.empty() || rows[0][0] == "1";
}

void UserRepository::setShopEmails(long long userId, bool on) {
    Database::instance().execute("UPDATE users SET shop_emails = ? WHERE user_id = ?",
                                 {on ? "1" : "0", to_string(userId)});
}

long long UserRepository::createUser(const NewUser& user) {
    return Database::instance().execute(
        "INSERT INTO users (role_id, username, password_hash, full_name, email, phone, address, is_active, approval_status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
        {to_string(user.roleId), user.username, user.passwordHash, user.fullName,
         user.email, user.phone, user.address, user.isActive ? "1" : "0", user.approved ? "Approved" : "Waiting"});
}

void UserRepository::createCustomer(long long userId, const string& name,
                                    const string& phone, const string& address) {
    Database::instance().execute(
        "INSERT INTO customers (user_id, name, phone, address) VALUES (?, ?, ?, ?)",
        {to_string(userId), name, phone, address});
}

void UserRepository::createBuyer(long long userId, const string& name, const string& email,
                                 const string& phone, const string& address) {
    Database::instance().execute(
        "INSERT INTO buyers (user_id, name, email, phone, address) VALUES (?, ?, ?, ?, ?)",
        {to_string(userId), name, email, phone, address});
}

vector<EmailUser> UserRepository::verifiedUsers() {
    auto rows = Database::instance().query(
        "SELECT full_name, email, shop_emails FROM users "
        "WHERE is_active = TRUE AND approval_status = 'Approved' AND email IS NOT NULL AND email <> '' "
        "ORDER BY user_id");
    vector<EmailUser> users;
    for (size_t i = 0; i < rows.size(); i++) {
        EmailUser user;
        user.fullName = rows[i][0];
        user.email = rows[i][1];
        user.wantsShopEmails = rows[i][2] == "1";
        users.push_back(user);
    }
    return users;
}
