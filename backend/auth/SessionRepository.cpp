#include "auth/SessionRepository.h"

#include "core/Database.h"

using namespace std;

void SessionRepository::create(long long userId, const string& tokenHash, int days) {
    Database::instance().execute(
        "INSERT INTO sessions (user_id, token_hash, expires_at) "
        "VALUES (?, ?, NOW() + INTERVAL ? DAY)",
        {to_string(userId), tokenHash, to_string(days)});
}

void SessionRepository::removeAllForUser(long long userId) {
    Database::instance().execute(
        "DELETE FROM sessions WHERE user_id = ?", {to_string(userId)});
}

void SessionRepository::removeOthers(long long userId, const string& keepTokenHash) {
    Database::instance().execute("DELETE FROM sessions WHERE user_id = ? AND token_hash <> ?",
                                 {to_string(userId), keepTokenHash});
}

optional<SessionUser> SessionRepository::findUser(const string& tokenHash) {
    auto rows = Database::instance().query(
        "SELECT u.user_id, u.username, u.full_name, r.name "
        "FROM sessions s "
        "JOIN users u ON u.user_id = s.user_id "
        "JOIN roles r ON r.role_id = u.role_id "
        "WHERE s.token_hash = ? AND s.expires_at > NOW() AND u.is_active = TRUE AND u.approval_status = 'Approved'",
        {tokenHash});
    if (rows.empty()) return nullopt;

    SessionUser user;
    user.id       = stoll(rows[0][0]);
    user.username = rows[0][1];
    user.fullName = rows[0][2];
    user.role     = rows[0][3];
    return user;
}

void SessionRepository::remove(const string& tokenHash) {
    Database::instance().execute(
        "DELETE FROM sessions WHERE token_hash = ?", {tokenHash});
}
