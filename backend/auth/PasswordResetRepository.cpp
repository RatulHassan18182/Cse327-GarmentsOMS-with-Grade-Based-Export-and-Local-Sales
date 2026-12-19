#include "auth/PasswordResetRepository.h"

#include "core/Database.h"

using namespace std;

void PasswordResetRepository::save(long long userId, const string& codeHash, int minutesValid) {
    Database& db = Database::instance();
    // Only the newest code should work, so remove the older unused ones
    db.execute("DELETE FROM password_reset_tokens WHERE user_id = ? AND used_at IS NULL",
               {to_string(userId)});
    db.execute(
        "INSERT INTO password_reset_tokens (user_id, token_hash, expires_at, attempts, sent_at) "
        "VALUES (?, ?, NOW() + INTERVAL ? MINUTE, 0, NOW())",
        {to_string(userId), codeHash, to_string(minutesValid)});
}

optional<ResetCode> PasswordResetRepository::findUnused(long long userId) {
    auto rows = Database::instance().query(
        "SELECT token_id, token_hash, expires_at < NOW(), attempts, TIMESTAMPDIFF(SECOND, sent_at, NOW()) "
        "FROM password_reset_tokens WHERE user_id = ? AND used_at IS NULL "
        "ORDER BY token_id DESC LIMIT 1",
        {to_string(userId)});
    if (rows.empty()) return nullopt;

    ResetCode code;
    code.tokenId          = stoll(rows[0][0]);
    code.codeHash         = rows[0][1];
    code.expired          = rows[0][2] == "1";
    code.attempts         = stoi(rows[0][3]);
    code.secondsSinceSent = stoi(rows[0][4]);
    return code;
}

void PasswordResetRepository::addWrongAttempt(long long tokenId) {
    Database::instance().execute(
        "UPDATE password_reset_tokens SET attempts = attempts + 1 WHERE token_id = ?",
        {to_string(tokenId)});
}

void PasswordResetRepository::markUsed(long long tokenId) {
    Database::instance().execute(
        "UPDATE password_reset_tokens SET used_at = NOW() WHERE token_id = ?",
        {to_string(tokenId)});
}
