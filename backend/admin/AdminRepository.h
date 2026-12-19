#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct AdminUser {
    long long id = 0;
    string username;
    string fullName;
    string email;
    string phone;
    string address;
    string role;
    bool isActive = true;
    bool waiting = false;
    string createdAt;
    string company;
    long long orders = 0;
    string photo;
};

struct ProductionLineRow {
    long long id = 0;
    string name;
    bool isActive = true;
    long long plans = 0;
    long long allPlans = 0;
};

struct DefectTypeRow {
    long long id = 0;
    string name;
    string severity;
    string suggestedGrade;
    bool isActive = true;
    long long used = 0;
};

struct GradePrice {
    string code;
    string description;
    string destination;
    double pricePercent = 100;
};

struct LogEntry {
    long long id = 0;
    string adminName;
    string area;
    string action;
    string details;
    string createdAt;
};

struct Overview {
    map<string, long long> usersByRole;
    long long waitingStaff = 0;
    long long switchedOff = 0;
    map<string, long long> ordersByStatus;
    long long openInquiries = 0;
    long long quotesWaiting = 0;
    long long lateOrders = 0;
    double exportOwed = 0;
    long long overdueInvoices = 0;
    long long paymentsToConfirm = 0;
    double shopSalesMonth = 0;
    long long shopOrdersMonth = 0;
    long long shopToSend = 0;
    long long piecesInShop = 0;
    long long lowStock = 0;
    long long linesBusy = 0;
    long long linesActive = 0;

    double exportPaid = 0;
    double exportOverdue = 0;
    vector<pair<string, double>> shopSalesDaily;
    map<string, long long> gradesAllTime;
};

class AdminRepository {
public:
    vector<AdminUser> users();
    optional<AdminUser> findUser(long long id);
    void approve(long long id);
    void deleteWaiting(long long id);
    void setActive(long long id, bool active);
    void logOutEverywhere(long long id);
    optional<int> roleId(const string& role);
    void setRole(long long id, int roleId);

    vector<ProductionLineRow> lines();
    bool lineNameTaken(const string& name, long long exceptId);
    long long addLine(const string& name);
    void updateLine(long long id, const string& name, bool isActive);

    vector<DefectTypeRow> defectTypes();
    bool defectNameTaken(const string& name, long long exceptId);
    long long addDefectType(const string& name, const string& severity, const string& grade);
    void updateDefectType(long long id, const string& name, const string& severity,
                          const string& grade, bool isActive);

    vector<GradePrice> gradePrices();
    void setGradePrice(const string& code, double percent);

    double exchangeRate();
    void setExchangeRate(double rate);

    Overview overview();
    void log(long long adminId, const string& adminName, const string& area,
             const string& action, const string& details);
    vector<LogEntry> logEntries(int limit);
};
