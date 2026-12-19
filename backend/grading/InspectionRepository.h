#pragma once
#include <map>
#include <string>
#include <vector>

using namespace std;

struct Grade {
    string code;
    string description;
    string destination;
    double pricePercent = 0;
};

struct DefectType {
    long long id = 0;
    string name;
    string severity;
    string suggestedGrade;
};

struct SizeProgress {
    long long poItemId = 0;
    string size;
    long long ordered = 0;
    long long graded = 0;
};

struct InspectionRecord {
    long long id = 0;
    string batchNo;
    string inspectedOn;
    string inspector;
    long long pieces = 0;
    map<string, long long> grades;
    map<string, long long> defects;
};

struct PieceGroup {
    long long poItemId = 0;
    string grade;
    string destination;
    double basePrice = 0;
    double finalPrice = 0;
    long long count = 0;
    long long defectTypeId = 0;
    string remarks;
};

class InspectionRepository {
public:
    vector<Grade> grades();
    vector<DefectType> activeDefectTypes();

    map<long long, long long> gradedCountsByOrder();
    long long gradedCount(long long poId);
    vector<SizeProgress> sizesOf(long long poId);
    map<string, long long> gradeTotals(long long poId);
    vector<InspectionRecord> inspectionsOf(long long poId);

    long long styleIdOf(long long poId);
    string nextBatchNo(long long styleId);
    long long createBatch(long long styleId, const string& batchNo, long long quantity);
    long long createInspection(long long batchId, long long inspectorId, long long sampleSize);
    void addPieces(long long inspectionId, const PieceGroup& group);
};
