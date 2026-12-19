#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct BuyerProfile {
    long long buyerId = 0;
    string companyName;
    string country;
    string contactPerson;
    string photo;
    string email;
    string phone;
    string address;
};

struct BuyerSummary {
    BuyerProfile profile;
    string username;
    string joinedOn;
    string lastActivity;
    int inquiries = 0;
    int openInquiries = 0;
    int orders = 0;
    int activeOrders = 0;
    double orderValue = 0;
    int samplesToReview = 0;
};

class BuyerRepository {
public:
    optional<BuyerProfile> findByUserId(long long userId);
    optional<BuyerProfile> findById(long long buyerId);
    void createForUser(long long userId, const string& companyName, const string& email);
    void update(long long userId, const BuyerProfile& profile);

    vector<BuyerSummary> listWithStats();
    optional<BuyerSummary> findWithStats(long long buyerId);
};
