#pragma once
#include <map>
#include <string>
#include <vector>

using namespace std;

struct EndingQuote {
    long long quotationId = 0;
    long long inquiryId = 0;
    string styleName;
    string buyerName;
    string validUntil;
    long long minutesLeft = 0;
};

struct RecentMove {
    long long materialId = 0;
    string material;
    string type;
    double quantity = 0;
    string unit;
    string note;
    string when;
};

struct ActiveLine {
    long long id = 0;
    string name;
};

struct DefectCount {
    string name;
    string severity;
    long long pieces = 0;
};

class DashboardRepository {
public:
    vector<EndingQuote> quotesEndingWithin(int hours);
    map<string, long long> stockMovesSince(int days);
    vector<RecentMove> latestMoves(int days, int limit);
    vector<ActiveLine> activeLines();
    map<string, long long> piecesRecordedToday();
    map<string, long long> gradesSince(int days);
    map<string, long long> gradesAllTime();
    vector<DefectCount> topDefectsSince(int days, int limit);

    vector<string> lastDays(int days);
    using PerDay = map<string, map<string, long long>>;
    PerDay inquiriesPerDay(int days);
    PerDay stockMovesPerDay(int days);
    PerDay piecesPerDay(int days);
    PerDay gradesPerDay(int days);
};
