#pragma once
#include <optional>
#include <string>
#include <vector>

#include "orders/OrderMaterialsService.h"
#include "orders/PurchaseOrderRepository.h"
#include "production/ProductionRepository.h"

using namespace std;

struct ProductionOrder {
    OrderSummary order;
    optional<ProductionPlan> plan;
    StageTotals totals;
};

struct ProductionOrderWork {
    ProductionOrder item;
    vector<OrderLine> sizes;
    vector<ProductionRecord> records;
    vector<ProductionLine> lines;
    long long graded = 0;
    MaterialStatus materials;
    bool canPlan = false;
    bool canRecord = false;
};

struct ProductionResult {
    bool ok = false;
    string field;
    string message;
};

class ProductionService {
public:
    vector<ProductionOrder> listOrders();
    optional<ProductionOrderWork> getOrder(long long poId);
    ProductionResult savePlan(long long poId, long long lineId, const string& startDate, const string& deadline);
    ProductionResult addRecord(long long poId, const string& stage, long long quantity,
                               const string& recordDate, long long userId);

private:
    ProductionRepository production_;
    PurchaseOrderRepository orders_;
    OrderMaterialsService materials_;
};
