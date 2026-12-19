#pragma once
#include <string>
#include <vector>

#include "admin/AdminRepository.h"
#include "auth/SessionRepository.h"
#include "buyer/BuyerRepository.h"
#include "orders/Design.h"
#include "orders/InquiryRepository.h"
#include "orders/PurchaseOrderRepository.h"
#include "orders/QuotationRepository.h"
#include "orders/SampleRepository.h"
#include "orders/SampleService.h"

using namespace std;

struct SaveProfileResult {
    bool saved = false;
    string field;
    string message;
};

struct QuoteRequest {
    string styleName;
    string targetPrice;
    DesignChoice design;
};

struct QuoteResult {
    bool sent = false;
    string field;
    string message;
    long long inquiryId = 0;
    PriceEstimate price;
};

struct PriceResult {
    bool ok = false;
    string field;
    string message;
    PriceEstimate price;
};

struct InquiryDetails {
    InquirySummary summary;
    vector<SavedPrint> prints;
    vector<SavedSize> sizes;
    SavedDesignFile designFile;
};

struct QuoteDecision {
    bool ok = false;
    string message;
    string poNumber;
};

struct OrderDetails {
    OrderSummary order;
    vector<OrderLine> lines;
    vector<StatusChange> history;
    vector<Sample> samples;
};

class BuyerService {
public:
    BuyerProfile getProfile(const SessionUser& user);
    SaveProfileResult saveProfile(const SessionUser& user, BuyerProfile form);

    PriceResult estimatePrice(DesignChoice design);

    QuoteResult requestQuote(const SessionUser& user, QuoteRequest request);

    vector<InquirySummary> listInquiries(const SessionUser& user);
    optional<InquiryDetails> getInquiry(const SessionUser& user, long long inquiryId);

    vector<BuyerQuote> listQuotations(const SessionUser& user);
    QuoteDecision acceptQuotation(const SessionUser& user, long long quotationId);
    QuoteDecision rejectQuotation(const SessionUser& user, long long quotationId);

    vector<OrderSummary> listOrders(const SessionUser& user);
    optional<OrderDetails> getOrder(const SessionUser& user, long long poId);

    SampleDecision decideSample(const SessionUser& user, long long sampleId, bool approved, const string& remarks);

private:
    string checkDesign(DesignChoice& design, bool complete, string& field);
    void addDollarPrices(PriceEstimate& price);

    BuyerRepository buyers_;
    InquiryRepository inquiries_;
    QuotationRepository quotations_;
    PurchaseOrderRepository orders_;
    SampleRepository samples_;
    SampleService sampleRules_;
    AdminRepository settings_;
};
