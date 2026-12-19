#pragma once
#include <optional>
#include <string>
#include <vector>

#include "buyer/BuyerRepository.h"
#include "grading/InspectionRepository.h"
#include "orders/Design.h"
#include "orders/InquiryRepository.h"
#include "orders/PurchaseOrderRepository.h"
#include "orders/QuotationRepository.h"
#include "orders/SampleRepository.h"
#include "orders/SampleService.h"

using namespace std;

struct InquiryWork {
    InquirySummary summary;
    vector<SavedPrint> prints;
    vector<SavedSize> sizes;
    string designFileName;
    BuyerProfile buyer;
    PriceEstimate estimate;
    CostSheet suggestion;
    optional<Quotation> quotation;
};

struct QuoteForm {
    CostSheet cost;
};

struct ActionResult {
    bool ok = false;
    string field;
    string message;
    long long id = 0;
};

struct OrderWork {
    OrderSummary order;
    vector<OrderLine> lines;
    vector<StatusChange> history;
    BuyerProfile buyer;
    vector<Sample> samples;
    long long graded = 0;
    map<string, long long> gradeTotals;
    string nextStatus;
};

struct SampleWork {
    Sample sample;
    vector<Sample> orderSamples;
    BuyerProfile buyer;
};

struct BuyerWork {
    BuyerSummary summary;
    vector<InquirySummary> inquiries;
    vector<OrderSummary> orders;
};

class MerchandiserService {
public:
    vector<InquirySummary> listInquiries(const string& status);
    optional<InquiryWork> getInquiry(long long inquiryId);
    SavedDesignFile getDesignFile(long long inquiryId);

    ActionResult sendQuotation(long long inquiryId, const QuoteForm& form);
    ActionResult closeInquiry(long long inquiryId);

    vector<OrderSummary> listOrders(const string& status);
    optional<OrderWork> getOrder(long long poId);
    // Moves the order one step on. currentStatus = the step the page showed,
    // so a double click (or two staff at once) cannot skip a step.
    ActionResult advanceOrder(long long poId, const string& currentStatus, long long userId);
    ActionResult cancelOrder(long long poId, const string& reason, long long userId);
    static bool canCancel(const string& status);
    ActionResult changeDeliveryDate(long long poId, const string& deliveryDate);

    vector<Sample> listSamples();
    optional<SampleWork> getSample(long long sampleId);
    ActionResult createSample(long long poId, const string& type, const string& note);
    ActionResult submitSample(long long sampleId, const string& trackingNo);
    ActionResult decideSample(long long sampleId, bool approved, const string& remarks, long long userId);

    vector<BuyerSummary> listBuyers();
    optional<BuyerWork> getBuyer(long long buyerId);

    static string nextStatusOf(const string& status);

private:
    InquiryRepository inquiries_;
    BuyerRepository buyers_;
    QuotationRepository quotations_;
    PurchaseOrderRepository orders_;
    SampleRepository samples_;
    SampleService sampleRules_;
    InspectionRepository inspections_;
};
