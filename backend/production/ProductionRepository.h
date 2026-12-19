#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct ProductionLine {
    long long id = 0;
    string name;
    bool isActive = true;
};

struct ProductionPlan {
    long long id = 0;
    long long styleId = 0;
    long long lineId = 0;
    string lineName;
    string startDate;
    string deadline;
};

struct StageTotals {
    long long cutting = 0;
    long long sewing = 0;
    long long finishing = 0;
};

struct ProductionRecord {
    long long id = 0;
    string stage;
    long long quantity = 0;
    string recordDate;
    string recordedBy;
};

struct LineBooking {
    string poNumber;
    string styleName;
    string startDate;
    string deadline;
};

class ProductionRepository {
public:
    vector<ProductionLine> lines();

    long long styleIdOf(long long poId);

    optional<ProductionPlan> planForOrder(long long poId);
    map<long long, ProductionPlan> plansByOrder();
    map<long long, StageTotals> totalsByOrder();
    StageTotals totalsOf(long long planId);
    vector<ProductionRecord> recordsOf(long long planId);
    string firstRecordDate(long long planId);

    long long finishedCount(long long poId);

    optional<LineBooking> clash(long long lineId, const string& startDate,
                                     const string& deadline, long long exceptPlanId);

    long long createPlan(long long styleId, long long lineId, const string& startDate, const string& deadline);
    void updatePlan(long long planId, long long lineId, const string& startDate, const string& deadline);
    void linkBatches(long long planId, long long styleId);

    long long addRecord(long long planId, const string& stage, long long quantity,
                        const string& recordDate, long long userId);
};
