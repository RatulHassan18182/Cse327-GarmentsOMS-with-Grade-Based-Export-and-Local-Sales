#pragma once
#include <string>
#include <vector>

using namespace std;

struct Notification {
    long long id = 0;
    string type;
    string title;
    string message;
    string link;
    bool isRead = false;
    string createdAt;
};

struct Recipient {
    long long userId = 0;
    string email;
};

class NotificationRepository {
public:
    void add(long long userId, const string& type, const string& title, const string& message,
             const string& link, long long poId);
    vector<Notification> latest(long long userId, int limit);
    long long unreadCount(long long userId);
    bool titleSent(const string& title, long long poId);
    void markRead(long long userId, long long notificationId);
    void markAllRead(long long userId);

    vector<Recipient> usersWithRole(const string& role);
    Recipient userOfBuyer(long long buyerId);
    Recipient userOfCustomer(long long customerId);
    Recipient user(long long userId);
};
