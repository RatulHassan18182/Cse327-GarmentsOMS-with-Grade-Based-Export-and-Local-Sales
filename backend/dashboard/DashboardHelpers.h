#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "dashboard/DashboardService.h"
#include "notifications/NotificationService.h"
#include "orders/PurchaseOrderRepository.h"

using namespace std;

// Small text helpers shared by the four staff dashboards (factory_singleton/*Dashboard.cpp)
namespace DashboardHelpers {
    const int DUE_SOON_DAYS = 7;
    const int QUOTE_WARN_HOURS = 6;
    const int WEEK = 7;
    const size_t LIST_MAX = 6;

    inline string num(long long n) { return to_string(n); }

    inline string plural(long long n, const string& word) {
        return num(n) + " " + word + (n == 1 ? "" : "s");
    }

    inline string taka(double amount) {
        long long whole = llround(amount);
        bool negative = whole < 0;
        string digits = to_string(negative ? -whole : whole);
        string out;
        int n = static_cast<int>(digits.size());
        for (int i = 0; i < n; i++) {
            out += digits[i];
            int left = n - 1 - i;
            if (left > 0 && (left == 3 || (left > 3 && (left - 3) % 2 == 0))) out += ',';
        }
        return string(negative ? "-" : "") + "৳" + out;
    }

    inline string qty(double value) {
        char text[40];
        snprintf(text, sizeof text, "%.3f", value);
        string s = text;
        s.erase(s.find_last_not_of('0') + 1);
        if (s.back() == '.') s.pop_back();
        return s;
    }

    inline string shortDate(const string& date) {
        string nice = NotificationService::niceDate(date);
        return nice.size() > 5 ? nice.substr(0, nice.size() - 5) : nice;
    }

    inline string time12(const string& hhmm) {
        if (hhmm.size() < 5) return hhmm;
        int h = atoi(hhmm.substr(0, 2).c_str());
        return to_string(h % 12 == 0 ? 12 : h % 12) + hhmm.substr(2, 3) + (h < 12 ? " am" : " pm");
    }

    inline string dueText(int days) {
        if (days == 0) return "today";
        if (days == 1) return "tomorrow";
        if (days > 1) return "in " + num(days) + " days";
        return plural(-days, "day") + " late";
    }

    inline string orderTitle(const OrderSummary& o) {
        return o.poNumber + " · " + o.styleName;
    }

    const int CHART_DAYS = 14;

    inline DashChart dailyChart(const vector<string>& days, const DashboardRepository::PerDay& data,
                         const vector<pair<string, string>>& keys) {
        DashChart chart;
        chart.type = "columns";
        for (const string& day : days) chart.labels.push_back(shortDate(day));
        for (const auto& [key, name] : keys) {
            DashSeries series{name, {}};
            for (const string& day : days) {
                auto d = data.find(day);
                long long v = 0;
                if (d != data.end()) { auto k = d->second.find(key); if (k != d->second.end()) v = k->second; }
                series.values.push_back(static_cast<double>(v));
            }
            chart.series.push_back(series);
        }
        return chart;
    }

    inline bool isOpenOrder(const string& status) {
        return status == "Confirmed" || status == "Sampling" || status == "In Production" || status == "Inspected";
    }
}
