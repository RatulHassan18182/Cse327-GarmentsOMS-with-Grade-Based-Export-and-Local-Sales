#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct CostSheet {
    double fabricCost = 0;
    double trimsCost = 0;
    double cmCost = 0;
    double overhead = 0;
    double marginPct = 0;
};

struct Quotation {
    long long id = 0;
    double price = 0;
    string validUntil;
    string status;
    string createdAt;
    CostSheet cost;
};

struct BuyerQuote {
    long long id = 0;
    long long inquiryId = 0;
    string styleName;
    string garment, colorName, colorHex;
    long long quantity = 0;
    double price = 0;
    string validUntil;
    string status;
    string createdAt;
    string targetPrice;
    double estUnitPrice = 0;
    string inquiryStatus;
    string poNumber;
};

class QuotationRepository {
public:
    long long createCostSheet(long long inquiryId, const CostSheet& cost);
    double quotedPriceOf(long long costId);
    long long createQuotation(long long inquiryId, long long costId, double price, int validHours);
    string validUntilOf(long long quotationId);
    optional<Quotation> latestFor(long long inquiryId);

    vector<BuyerQuote> listForBuyer(long long buyerId);
    optional<BuyerQuote> findForBuyer(long long buyerId, long long quotationId);
    void updateStatus(long long quotationId, const string& status);
};
