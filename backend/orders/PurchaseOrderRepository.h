#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct OrderLine {
    string size;
    long long quantity = 0;
    long long extra = 0;
};

struct NewPurchaseOrder {
    long long buyerId = 0;
    long long inquiryId = 0;
    long long quotationId = 0;
    long long createdBy = 0;
    string poNumber;
    string deliveryDate;
    double unitPrice = 0;
    string styleNo;
    string description;
    string color;
    vector<OrderLine> lines;
};

struct OrderSummary {
    long long id = 0;
    long long buyerId = 0;
    string buyerName;
    string buyerCountry;
    string poNumber;
    long long inquiryId = 0;
    string styleNo;
    string styleName;
    string garment, fabric, colorName, colorHex;
    string orderDate;
    string deliveryDate;
    string status;
    long long quantity = 0;
    long long extra = 0;
    long long toMake() const { return quantity + extra; }
    double unitPrice = 0;
    double total = 0;
    int samplesToReview = 0;
    string cancelReason;
    string cancelledAt;
};

struct StatusChange {
    string status;
    string changedAt;
    string changedBy;
};

class PurchaseOrderRepository {
public:
    long long create(const NewPurchaseOrder& order);

    vector<OrderSummary> listForBuyer(long long buyerId);
    optional<OrderSummary> findForBuyer(long long buyerId, long long poId);
    vector<OrderLine> linesOf(long long poId);
    vector<StatusChange> historyOf(long long poId);

    vector<OrderSummary> listAll(const string& status);
    optional<OrderSummary> findById(long long poId);
    void updateStatus(long long poId, const string& fromStatus, const string& toStatus, long long changedBy);
    void updateDeliveryDate(long long poId, const string& deliveryDate);
    void saveCancelReason(long long poId, const string& reason);
};
