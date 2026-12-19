#pragma once
#include <string>
#include <vector>

#include "dashboard/DashboardRepository.h"

using namespace std;

struct DashTile {
    string label;
    string value;
    string note;
    string link;
    bool warn = false;
};

struct DashItem {
    string title;
    string detail;
    string tag;
    string link;
    bool warn = false;
    long long done = 0;
    long long total = 0;
};

struct DashSection {
    string title;
    string link;
    vector<DashTile> numbers;
    vector<DashItem> items;
    string emptyText;
};

struct DashSeries {
    string name;
    vector<double> values;
};

struct DashChart {
    string title;
    string note;
    string type;
    string palette;
    string unit;
    string link;
    bool stacked = false;
    vector<string> labels;
    vector<DashSeries> series;
    string emptyText;
};

struct Dashboard {
    string role;
    vector<DashTile> todo;
    vector<DashChart> charts;
    vector<DashSection> sections;
};

class DashboardService {
public:
    static bool hasDashboard(const string& role);
    Dashboard forRole(const string& role);
};
