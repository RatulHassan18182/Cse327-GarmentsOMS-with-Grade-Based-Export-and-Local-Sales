#pragma once
#include <string>
#include <vector>

#include "admin/AdminRepository.h"
#include "auth/SessionRepository.h"

using namespace std;

struct AdminResult {
    bool ok = false;
    string field;
    string message;
};

class AdminService {
public:
    Overview overview();

    vector<AdminUser> users();
    AdminResult approve(const SessionUser& admin, long long userId);
    AdminResult decline(const SessionUser& admin, long long userId);
    AdminResult setActive(const SessionUser& admin, long long userId, bool active);
    AdminResult changeRole(const SessionUser& admin, long long userId, const string& role);

    vector<ProductionLineRow> lines();
    AdminResult addLine(const SessionUser& admin, string name);
    AdminResult updateLine(const SessionUser& admin, long long lineId, string name, bool isActive);

    vector<DefectTypeRow> defectTypes();
    AdminResult addDefectType(const SessionUser& admin, string name, const string& severity, const string& grade);
    AdminResult updateDefectType(const SessionUser& admin, long long id, string name, const string& severity,
                                 const string& grade, bool isActive);

    vector<GradePrice> gradePrices();
    AdminResult setGradePrices(const SessionUser& admin, double a2, double b, double c);

    double exchangeRate();
    AdminResult setExchangeRate(const SessionUser& admin, double rate);

    vector<LogEntry> log();

private:
    void record(const SessionUser& admin, const string& area, const string& action, const string& details);

    AdminRepository repo_;
};
