#include "admin/AdminService.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <thread>

#include "auth/AuthService.h"
#include "core/Database.h"
#include "core/Email.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    const int LOG_SHOWN = 300;
    const set<string> SEVERITIES = {"Minor", "Major", "Critical"};
    const set<string> DEFECT_GRADES = {"A2", "B", "C"};

    AdminResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    AdminResult done(const string& message) {
        return {true, "", message};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    string percentText(double value) {
        char text[16];
        snprintf(text, sizeof text, value == floor(value) ? "%.0f%%" : "%.1f%%", value);
        return text;
    }

    string who(const AdminUser& u) {
        return u.fullName + " (" + u.username + ", " + u.role + ")";
    }
}

void AdminService::record(const SessionUser& admin, const string& area, const string& action,
                          const string& details) {
    try {
        repo_.log(admin.id, admin.fullName, area, action, details);
    } catch (const exception& error) {
        cerr << "[admin log] " << error.what() << "\n";   // the change itself is already saved
    }
}

Overview AdminService::overview() {
    return repo_.overview();
}

vector<AdminUser> AdminService::users() {
    return repo_.users();
}

AdminResult AdminService::approve(const SessionUser& admin, long long userId) {
    auto user = repo_.findUser(userId);
    if (!user) return problem("", "Account not found.");
    if (!user->waiting) return problem("", user->fullName + " is already approved.");
    repo_.approve(userId);
    record(admin, "Users", "Approved account", who(*user));
    NotificationService().toUser(userId, "GENERAL", "Your account is approved",
        "Welcome to GarmentsOMS, " + user->fullName + ". The admin approved your " + user->role +
        " account: you can log in now.", "/auth/login.html", 0, true);
    return done(user->fullName + " is approved and can log in now.");
}

AdminResult AdminService::decline(const SessionUser& admin, long long userId) {
    auto user = repo_.findUser(userId);
    if (!user) return problem("", "Account not found.");
    if (!user->waiting) return problem("", "Only a sign-up that is waiting can be declined. Switch the account off instead.");
    repo_.deleteWaiting(userId);
    record(admin, "Users", "Declined sign-up", who(*user) + (user->email.empty() ? "" : ", " + user->email));
    if (!user->email.empty()) {
        string address = user->email, name = user->fullName, role = user->role;
        thread([address, name, role] {
            Email::send(address, "GarmentsOMS: your sign-up was not approved",
                "Hello " + name + ",\n\nThe admin did not approve your " + role + " account on GarmentsOMS, so it was removed.\n"
                "If you think this is a mistake, please contact the factory.\n\n— GarmentsOMS BD");
        }).detach();
    }
    return done(user->fullName + "'s sign-up was declined and removed.");
}

AdminResult AdminService::setActive(const SessionUser& admin, long long userId, bool active) {
    auto user = repo_.findUser(userId);
    if (!user) return problem("", "Account not found.");
    if (userId == admin.id) return problem("", "You can't switch off your own account.");
    if (user->role == "Admin") return problem("", "Another admin's account can't be changed here.");
    if (user->waiting) return problem("", "Approve or decline this sign-up first.");
    if (user->isActive == active) return problem("", user->fullName + " is already " + (active ? "on." : "switched off."));

    repo_.setActive(userId, active);
    if (!active) repo_.logOutEverywhere(userId);
    record(admin, "Users", active ? "Switched account on" : "Switched account off", who(*user));
    return done(active ? user->fullName + " can log in again." : user->fullName + " is switched off and logged out.");
}

AdminResult AdminService::changeRole(const SessionUser& admin, long long userId, const string& role) {
    auto user = repo_.findUser(userId);
    if (!user) return problem("", "Account not found.");
    if (userId == admin.id || user->role == "Admin") return problem("role", "An admin's role can't be changed.");
    if (!AuthService::isStaffRole(user->role))
        return problem("role", "Only factory staff can change role. A " + user->role + " has their own records.");
    if (!AuthService::isStaffRole(role)) return problem("role", "Choose one of the four staff roles.");
    if (role == user->role) return problem("role", user->fullName + " is already a " + role + ".");
    auto roleId = repo_.roleId(role);
    if (!roleId) return problem("role", "That role is missing from the database.");

    repo_.setRole(userId, *roleId);
    repo_.logOutEverywhere(userId);
    record(admin, "Users", "Changed role", who(*user) + " → " + role);
    NotificationService().toUser(userId, "GENERAL", "Your role changed",
        "The admin changed your role from " + user->role + " to " + role + ". Log in again to see your new pages.",
        "/auth/login.html", 0, true);
    return done(user->fullName + " is now a " + role + ".");
}

vector<ProductionLineRow> AdminService::lines() {
    return repo_.lines();
}

AdminResult AdminService::addLine(const SessionUser& admin, string name) {
    name = trim(name);
    if (name.size() < 2 || name.size() > 40) return problem("name", "Give the line a name of 2 to 40 letters, e.g. \"Line 4\".");
    if (repo_.lineNameTaken(name, 0)) return problem("name", "There is already a line called " + name + ".");
    repo_.addLine(name);
    record(admin, "Settings", "Added production line", name);
    return done(name + " added. The production manager can plan orders on it now.");
}

AdminResult AdminService::updateLine(const SessionUser& admin, long long lineId, string name, bool isActive) {
    name = trim(name);
    if (name.size() < 2 || name.size() > 40) return problem("name", "Give the line a name of 2 to 40 letters.");
    const ProductionLineRow* line = nullptr;
    auto all = repo_.lines();
    for (const auto& l : all) if (l.id == lineId) line = &l;
    if (!line) return problem("", "Line not found.");
    if (repo_.lineNameTaken(name, lineId)) return problem("name", "There is already a line called " + name + ".");
    if (!isActive && line->isActive) {
        long long active = 0;
        for (const auto& l : all) if (l.isActive) active++;
        if (active <= 1) return problem("", "Keep at least one line switched on, or nothing can be planned.");
    }
    if (name == line->name && isActive == line->isActive) return problem("", "Nothing changed.");

    repo_.updateLine(lineId, name, isActive);
    string details = line->name;
    if (name != line->name) details += " renamed to " + name;
    if (isActive != line->isActive) details += isActive ? ", switched on" : ", switched off";
    record(admin, "Settings", "Changed production line", details);
    string message = name + " saved.";
    if (!isActive && line->plans > 0)
        message += " Its " + to_string(line->plans) + " planned order(s) stay on it; new plans can't use it.";
    return done(message);
}

vector<DefectTypeRow> AdminService::defectTypes() {
    return repo_.defectTypes();
}

AdminResult AdminService::addDefectType(const SessionUser& admin, string name, const string& severity,
                                        const string& grade) {
    name = trim(name);
    if (name.size() < 3 || name.size() > 120) return problem("name", "Name the defect in 3 to 120 letters, e.g. \"Broken button\".");
    if (!SEVERITIES.count(severity)) return problem("severity", "Choose how bad it is: minor, major or critical.");
    if (!DEFECT_GRADES.count(grade)) return problem("grade", "Choose the grade it usually gives: A2, B or C.");
    if (repo_.defectNameTaken(name, 0)) return problem("name", "\"" + name + "\" is already on the list.");
    repo_.addDefectType(name, severity, grade);
    record(admin, "Settings", "Added defect type", name + " (" + severity + ", grade " + grade + ")");
    return done("\"" + name + "\" added. QC inspectors can pick it now.");
}

AdminResult AdminService::updateDefectType(const SessionUser& admin, long long id, string name,
                                           const string& severity, const string& grade, bool isActive) {
    name = trim(name);
    if (name.size() < 3 || name.size() > 120) return problem("name", "Name the defect in 3 to 120 letters.");
    if (!SEVERITIES.count(severity)) return problem("severity", "Choose how bad it is: minor, major or critical.");
    if (!DEFECT_GRADES.count(grade)) return problem("grade", "Choose the grade it usually gives: A2, B or C.");
    optional<DefectTypeRow> old;
    for (const auto& d : repo_.defectTypes()) if (d.id == id) old = d;
    if (!old) return problem("", "Defect type not found.");
    if (repo_.defectNameTaken(name, id)) return problem("name", "\"" + name + "\" is already on the list.");
    if (old->name == name && old->severity == severity && old->suggestedGrade == grade && old->isActive == isActive)
        return problem("", "Nothing changed.");

    repo_.updateDefectType(id, name, severity, grade, isActive);
    string details = old->name;
    if (name != old->name) details += " renamed to " + name;
    if (severity != old->severity) details += ", " + old->severity + " → " + severity;
    if (grade != old->suggestedGrade) details += ", grade " + old->suggestedGrade + " → " + grade;
    if (isActive != old->isActive) details += isActive ? ", switched on" : ", switched off";
    record(admin, "Settings", "Changed defect type", details);
    return done("\"" + name + "\" saved.");
}

vector<GradePrice> AdminService::gradePrices() {
    return repo_.gradePrices();
}

AdminResult AdminService::setGradePrices(const SessionUser& admin, double a2, double b, double c) {
    struct Price { const char* code; double value; };
    for (const Price& p : {Price{"A2", a2}, Price{"B", b}, Price{"C", c}}) {
        if (!(p.value >= 1 && p.value <= 99))
            return problem(p.code, string("Grade ") + p.code + " must be between 1% and 99% of the order price.");
        if (fabs(p.value * 2 - round(p.value * 2)) > 1e-9)
            return problem(p.code, "Use whole or half percents, e.g. 55 or 55.5.");
    }
    if (!(a2 > b && b > c)) return problem("A2", "A better grade must cost more: A2 above B, and B above C.");

    map<string, double> before;
    for (const auto& g : repo_.gradePrices()) before[g.code] = g.pricePercent;
    string details;
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        for (const Price& p : {Price{"A2", a2}, Price{"B", b}, Price{"C", c}}) {
            if (fabs(before[p.code] - p.value) < 1e-9) continue;
            repo_.setGradePrice(p.code, p.value);
            details += (details.empty() ? "" : ", ") + string(p.code) + ": " + percentText(before[p.code]) + " → " + percentText(p.value);
        }
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }
    if (details.empty()) return problem("", "Nothing changed.");
    record(admin, "Settings", "Changed grade prices", details);
    return done("Grade prices saved. They count for pieces graded from now on.");
}

double AdminService::exchangeRate() {
    return repo_.exchangeRate();
}

AdminResult AdminService::setExchangeRate(const SessionUser& admin, double rate) {
    if (!isfinite(rate) || rate < 0.01 || rate > 99999999.99)
        return problem("rate", "Enter a valid positive exchange rate.");
    if (fabs(rate * 100 - round(rate * 100)) > 1e-5)
        return problem("rate", "Use a maximum of two decimal places.");

    double before = repo_.exchangeRate();
    if (fabs(before - rate) < 1e-9) return problem("rate", "Nothing changed.");
    repo_.setExchangeRate(rate);

    char details[80];
    snprintf(details, sizeof details, "1 USD: %.2f BDT → %.2f BDT", before, rate);
    record(admin, "Settings", "Changed exchange rate", details);
    return done("Exchange rate saved. Buyer price estimates use it from now on.");
}

vector<LogEntry> AdminService::log() {
    return repo_.logEntries(LOG_SHOWN);
}
