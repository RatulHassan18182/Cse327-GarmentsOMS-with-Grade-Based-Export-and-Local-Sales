#include "auth/PendingRegistrationRepository.h"

#include "core/Database.h"

using namespace std;

void PendingRegistrationRepository::save(const NewUser& user, const string& codeHash, int minutesValid) {
    Database& db = Database::instance();

    db.execute("DELETE FROM pending_registrations WHERE expires_at < NOW() - INTERVAL 1 DAY", {});

    db.execute(
        "INSERT INTO pending_registrations "
        "(email, username, password_hash, full_name, phone, address, role_id, code_hash, expires_at, attempts, sent_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, NOW() + INTERVAL ? MINUTE, 0, NOW()) "
        "ON DUPLICATE KEY UPDATE username = VALUES(username), password_hash = VALUES(password_hash), "
        "full_name = VALUES(full_name), phone = VALUES(phone), address = VALUES(address), "
        "role_id = VALUES(role_id), code_hash = VALUES(code_hash), expires_at = VALUES(expires_at), "
        "attempts = 0, sent_at = NOW()",
        {user.email, user.username, user.passwordHash, user.fullName, user.phone, user.address,
         to_string(user.roleId), codeHash, to_string(minutesValid)});
}

optional<PendingRegistration> PendingRegistrationRepository::findByEmail(const string& email) {
    auto rows = Database::instance().query(
        "SELECT p.email, p.username, p.password_hash, p.full_name, p.phone, p.address, p.role_id, r.name, "
        "p.code_hash, p.expires_at < NOW(), p.attempts, TIMESTAMPDIFF(SECOND, p.sent_at, NOW()) "
        "FROM pending_registrations p JOIN roles r ON r.role_id = p.role_id "
        "WHERE p.email = ?",
        {email});
    if (rows.empty()) return nullopt;

    const auto& row = rows[0];
    PendingRegistration pending;
    pending.user.email        = row[0];
    pending.user.username     = row[1];
    pending.user.passwordHash = row[2];
    pending.user.fullName     = row[3];
    pending.user.phone        = row[4];
    pending.user.address      = row[5];
    pending.user.roleId       = stoi(row[6]);
    pending.roleName          = row[7];
    pending.codeHash          = row[8];
    pending.expired           = row[9] == "1";
    pending.attempts          = stoi(row[10]);
    pending.secondsSinceSent  = stoi(row[11]);
    return pending;
}

void PendingRegistrationRepository::changeCode(const string& email, const string& codeHash, int minutesValid) {
    Database::instance().execute(
        "UPDATE pending_registrations SET code_hash = ?, expires_at = NOW() + INTERVAL ? MINUTE, "
        "attempts = 0, sent_at = NOW() WHERE email = ?",
        {codeHash, to_string(minutesValid), email});
}

void PendingRegistrationRepository::addWrongAttempt(const string& email) {
    Database::instance().execute(
        "UPDATE pending_registrations SET attempts = attempts + 1 WHERE email = ?", {email});
}

void PendingRegistrationRepository::remove(const string& email) {
    Database::instance().execute(
        "DELETE FROM pending_registrations WHERE email = ?", {email});
}
