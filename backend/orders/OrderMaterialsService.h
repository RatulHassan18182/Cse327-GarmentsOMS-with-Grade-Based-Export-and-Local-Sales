#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "orders/OrderMaterialsRepository.h"
#include "orders/PurchaseOrderRepository.h"
#include "store/StoreRepository.h"

using namespace std;

struct OrderMaterial {
    OrderMaterialRow row;
    double needed = 0;
    double remaining = 0;
};

struct MaterialStatus {
    int lines = 0;
    int issuedLines = 0;
    bool complete = false;
};

struct MaterialsResult {
    bool ok = false;
    string field;
    string message;
};

class OrderMaterialsService {
public:
    static bool isOpen(const string& orderStatus);
    vector<Material> catalog();
    vector<OrderSummary> orders();
    optional<OrderSummary> order(long long poId);

    vector<OrderMaterial> materialsOf(long long poId);
    MaterialStatus statusOf(long long poId);
    vector<OrderMaterialRow> issuedOffList(long long poId);
    map<long long, MaterialStatus> statusByOrder();

    vector<BomLine> suggestFor(const OrderSummary& order);

    MaterialsResult saveBom(long long poId, vector<BomLine> lines);
    MaterialsResult issue(long long poId, long long materialId, double quantity, long long userId);
    MaterialsResult issueAllInStock(long long poId, long long userId);

private:
    static OrderMaterial work(const OrderMaterialRow& row);
    static MaterialStatus statusOfLines(const vector<OrderMaterial>& lines);
    static void materialsReady(const OrderSummary& order);

    OrderMaterialsRepository repo_;
    PurchaseOrderRepository orders_;
    StoreRepository store_;
};
