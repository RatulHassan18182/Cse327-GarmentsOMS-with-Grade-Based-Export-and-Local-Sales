#pragma once
#include <string>
#include <vector>

#include "notifications/NotificationRepository.h"

using namespace std;

// Call it AFTER the work is saved (after commit).
// A failure here is logged and never undoes or blocks the action that caused it.
class NotificationService {
public:
    static void setSiteUrl(const string& url);
    static string niceDate(const string& date);

    void toUser(long long userId, const string& type, const string& title, const string& message,
                const string& link, long long poId = 0, bool email = false);
    void toRole(const string& role, const string& type, const string& title, const string& message,
                const string& link, long long poId = 0);
    void toBuyer(long long buyerId, const string& type, const string& title, const string& message,
                 const string& link, long long poId = 0);
    void toCustomer(long long customerId, const string& type, const string& title, const string& message,
                    const string& link);

    bool firstTime(const string& title, long long poId);

    vector<Notification> latest(long long userId);
    long long unreadCount(long long userId);
    void markRead(long long userId, long long notificationId);
    void markAllRead(long long userId);

private:
    void deliver(const Recipient& to, const string& type, const string& title, const string& message,
                 const string& link, long long poId, bool email);

    NotificationRepository repo_;
};
