#pragma once
#include <optional>
#include <string>
#include <vector>

#include "grading/InspectionRepository.h"
#include "orders/PurchaseOrderRepository.h"
#include "production/ProductionRepository.h"

using namespace std;

struct QcOrder {
    OrderSummary order;
    long long graded = 0;
};

struct QcOrderWork {
    OrderSummary order;
    vector<SizeProgress> sizes;
    map<string, long long> gradeTotals;
    vector<InspectionRecord> inspections;
    vector<Grade> grades;
    vector<DefectType> defectTypes;
    long long finished = 0;
    bool canInspect = false;
};

struct BatchSize {
    long long poItemId = 0;
    long long quantity = 0;
};
struct DefectLine {
    long long defectTypeId = 0;
    long long poItemId = 0;
    long long pieces = 0;
    string grade;
    string remarks;
};
struct InspectionForm {
    vector<BatchSize> sizes;
    vector<DefectLine> defects;
};

struct InspectionResult {
    bool ok = false;
    string field;
    string message;
    long long inspectionId = 0;
};

class InspectionService {
public:
    vector<QcOrder> listOrders();
    optional<QcOrderWork> getOrder(long long poId);
    InspectionResult recordInspection(long long poId, long long inspectorId, const InspectionForm& form);

private:
    // uses the strategy pattern
    string savePieces(long long inspectionId, double orderPrice, const Grade& grade,
                           long long poItemId, long long count, long long defectTypeId, const string& remarks);

    InspectionRepository inspections_;
    PurchaseOrderRepository orders_;
    ProductionRepository production_;
};
