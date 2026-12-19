#include "notifications/NotificationRepository.h"

#include "core/Database.h"

using namespace std;

void NotificationRepository::add(long long userId, const string& type, const string& title,
                                 const string& message, const string& link, long long poId) {
    Database::instance().execute(
        "INSERT INTO notifications (user_id, po_id, event_type, title, message, link) VALUES (?, NULLIF(?, '0'), ?, ?, ?, NULLIF(?, ''))",
        {to_string(userId), to_string(poId), type, title, message, link});
}

bool NotificationRepository::titleSent(const string& title, long long poId) {
    auto rows = Database::instance().query(
        "SELECT 1 FROM notifications WHERE title = ? AND COALESCE(po_id, 0) = ? LIMIT 1", {title, to_string(poId)});
    return !rows.empty();
}

vector<Notification> NotificationRepository::latest(long long userId, int limit) {
    vector<Notification> list;
    auto rows = Database::instance().query(
        "SELECT notification_id, event_type, title, message, COALESCE(link, ''), is_read, DATE_FORMAT(created_at, '%Y-%m-%d %H:%i') "
        "FROM notifications WHERE user_id = ? ORDER BY notification_id DESC LIMIT " + to_string(limit),
        {to_string(userId)});
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1], r[2], r[3], r[4], r[5] == "1", r[6]});
    return list;
}

long long NotificationRepository::unreadCount(long long userId) {
    auto rows = Database::instance().query("SELECT COUNT(*) FROM notifications WHERE user_id = ? AND is_read = FALSE",
                                           {to_string(userId)});
    return rows.empty() ? 0 : stoll(rows[0][0]);
}

void NotificationRepository::markRead(long long userId, long long notificationId) {
    Database::instance().execute("UPDATE notifications SET is_read = TRUE WHERE notification_id = ? AND user_id = ?",
                                 {to_string(notificationId), to_string(userId)});
}

void NotificationRepository::markAllRead(long long userId) {
    Database::instance().execute("UPDATE notifications SET is_read = TRUE WHERE user_id = ? AND is_read = FALSE",
                                 {to_string(userId)});
}

vector<Recipient> NotificationRepository::usersWithRole(const string& role) {
    vector<Recipient> list;
    auto rows = Database::instance().query(
        "SELECT u.user_id, COALESCE(u.email, '') FROM users u JOIN roles r ON r.role_id = u.role_id "
        "WHERE r.name = ? AND u.is_active = TRUE", {role});
    for (const auto& r : rows) list.push_back({stoll(r[0]), r[1]});
    return list;
}

Recipient NotificationRepository::userOfBuyer(long long buyerId) {
    auto rows = Database::instance().query(
        "SELECT u.user_id, COALESCE(u.email, '') FROM buyers b JOIN users u ON u.user_id = b.user_id "
        "WHERE b.buyer_id = ? AND u.is_active = TRUE", {to_string(buyerId)});
    if (rows.empty()) return {};
    return {stoll(rows[0][0]), rows[0][1]};
}

Recipient NotificationRepository::userOfCustomer(long long customerId) {
    auto rows = Database::instance().query(
        "SELECT u.user_id, COALESCE(u.email, '') FROM customers c JOIN users u ON u.user_id = c.user_id "
        "WHERE c.customer_id = ? AND u.is_active = TRUE", {to_string(customerId)});
    if (rows.empty()) return {};
    return {stoll(rows[0][0]), rows[0][1]};
}

Recipient NotificationRepository::user(long long userId) {
    auto rows = Database::instance().query("SELECT user_id, COALESCE(email, '') FROM users WHERE user_id = ?",
                                           {to_string(userId)});
    if (rows.empty()) return {};
    return {stoll(rows[0][0]), rows[0][1]};
}
