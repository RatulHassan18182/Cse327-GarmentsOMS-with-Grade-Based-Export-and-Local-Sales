#pragma once
#include <optional>
#include <string>
#include <vector>

#include "orders/Design.h"

using namespace std;

struct NewInquiry {
    long long buyerId = 0;
    long long createdBy = 0;
    string styleName;
    string targetPrice;
    DesignChoice design;
    PriceEstimate price;
};

struct InquirySummary {
    long long id = 0;
    long long buyerId = 0;
    string buyerName;
    string buyerCountry;
    string styleName;
    string status;
    string createdAt;
    long long quantity = 0;
    string targetPrice;
    string garment, fabric, colorName, colorHex, printMethod;
    double estUnitPrice = 0;
    double estTotal = 0;
    string wantedDelivery;
    int printCount = 0;
};

struct SavedPrint {
    string position, kind, text, logo;
};

struct SavedDesignFile {
    string name;
    string data;
};

struct SavedSize {
    string size;
    long long quantity = 0;
};

class InquiryRepository {
public:
    long long create(const NewInquiry& inquiry);

    vector<InquirySummary> listForBuyer(long long buyerId);
    vector<InquirySummary> listAll(const string& status);
    optional<InquirySummary> findById(long long inquiryId);
    void updateStatus(long long inquiryId, const string& status);
    optional<InquirySummary> findForBuyer(long long buyerId, long long inquiryId);
    vector<SavedPrint> printsOf(long long inquiryId);
    vector<SavedSize> sizesOf(long long inquiryId);
    SavedDesignFile designFileOf(long long inquiryId);
    string designFileNameOf(long long inquiryId);
};
