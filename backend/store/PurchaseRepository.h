#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct PurchaseLine {
    long long materialId = 0;
    string materialName;
    string unit;
    double quantity = 0;
    double unitPrice = 0;
};

struct Purchase {
    long long id = 0;
    string number;
    long long supplierId = 0;
    string supplierName;
    long long poId = 0;
    string poNumber;
    string orderDate;
    string expectedDate;
    string receivedDate;
    string status;
    string note;
    string createdBy;
    string receivedBy;
    double total = 0;
    long long lineCount = 0;
    string materialsText;
    vector<PurchaseLine> lines;
};

struct NewPurchase {
    long long supplierId = 0;
    long long poId = 0;
    long long createdBy = 0;
    string expectedDate;
    string note;
    vector<PurchaseLine> lines;
};

class PurchaseRepository {
public:
    vector<Purchase> list();
    optional<Purchase> findById(long long id);
    long long create(const NewPurchase& purchase);
    string lockStatus(long long id);
    void markReceived(long long id, const string& receivedDate, long long userId);
    void markCancelled(long long id);

    static string numberOf(long long id);
};
