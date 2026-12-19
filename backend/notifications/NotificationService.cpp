#include "notifications/NotificationService.h"

#include <cstdlib>
#include <iostream>
#include <thread>

#include "core/Email.h"

using namespace std;

namespace {
    string siteUrl = "http://localhost:8080";
    const int SHOWN = 30;
}

string NotificationService::niceDate(const string& date) {
    static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (date.size() < 10) return date;
    int month = atoi(date.substr(5, 2).c_str());
    if (month < 1 || month > 12) return date;
    return to_string(atoi(date.substr(8, 2).c_str())) + " " + MONTHS[month - 1] + " " + date.substr(0, 4);
}

void NotificationService::setSiteUrl(const string& url) {
    siteUrl = url;
}

void NotificationService::deliver(const Recipient& to, const string& type, const string& title,
                                  const string& message, const string& link, long long poId, bool email) {
    if (to.userId == 0) return;
    try {
        repo_.add(to.userId, type, title, message, link, poId);
    } catch (const exception& error) {
        cerr << "[notify] could not save a notification: " << error.what() << "\n";
        return;
    }
    if (email && !to.email.empty()) {
        string body = message + "\n\n" + (link.empty() ? siteUrl : siteUrl + link) +
                           "\n\n— GarmentsOMS BD\n(You get this email because of activity on your GarmentsOMS account.)";
        string address = to.email, subject = "GarmentsOMS: " + title;
        // In the background, so the page that caused it doesn't wait for the mail server
        thread([address, subject, body] { Email::send(address, subject, body); }).detach();
    }
}

void NotificationService::toUser(long long userId, const string& type, const string& title,
                                 const string& message, const string& link, long long poId, bool email) {
    try {
        deliver(email ? repo_.user(userId) : Recipient{userId, ""}, type, title, message, link, poId, email);
    } catch (const exception& error) {
        cerr << "[notify] " << error.what() << "\n";
    }
}

void NotificationService::toRole(const string& role, const string& type, const string& title,
                                 const string& message, const string& link, long long poId) {
    try {
        for (const Recipient& r : repo_.usersWithRole(role)) deliver(r, type, title, message, link, poId, false);
    } catch (const exception& error) {
        cerr << "[notify] " << error.what() << "\n";
    }
}

void NotificationService::toBuyer(long long buyerId, const string& type, const string& title,
                                  const string& message, const string& link, long long poId) {
    try {
        deliver(repo_.userOfBuyer(buyerId), type, title, message, link, poId, true);
    } catch (const exception& error) {
        cerr << "[notify] " << error.what() << "\n";
    }
}

void NotificationService::toCustomer(long long customerId, const string& type, const string& title,
                                     const string& message, const string& link) {
    try {
        deliver(repo_.userOfCustomer(customerId), type, title, message, link, 0, true);
    } catch (const exception& error) {
        cerr << "[notify] " << error.what() << "\n";
    }
}

bool NotificationService::firstTime(const string& title, long long poId) {
    try {
        return !repo_.titleSent(title, poId);
    } catch (const exception& error) {
        cerr << "[notify] " << error.what() << "\n";
        return false;   // when in doubt, don't send it again
    }
}

vector<Notification> NotificationService::latest(long long userId) {
    return repo_.latest(userId, SHOWN);
}

long long NotificationService::unreadCount(long long userId) {
    return repo_.unreadCount(userId);
}

void NotificationService::markRead(long long userId, long long notificationId) {
    repo_.markRead(userId, notificationId);
}

void NotificationService::markAllRead(long long userId) {
    repo_.markAllRead(userId);
}
