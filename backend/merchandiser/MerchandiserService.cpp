#include "merchandiser/MerchandiserService.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "orders/Pricing.h"
#include "core/Database.h"
#include "notifications/NotificationService.h"
#include "proxy/ProxyDesignFile.h"
#include "shop/ShopService.h"

using namespace std;

namespace {
    const set<string> STATUSES = {"Open", "Quoted", "Converted", "Closed"};
    const double MAX_COST = 1000000;
    const double MAX_MARGIN = 300;
    const int QUOTE_VALID_HOURS = 24;
    const double GARMENT_FABRIC_SHARE = 0.6;

    ActionResult fail(const string& field, const string& message) {
        return {false, field, message};
    }
}

vector<InquirySummary> MerchandiserService::listInquiries(const string& status) {
    if (!status.empty() && !STATUSES.count(status)) return {};
    return inquiries_.listAll(status);
}

optional<InquiryWork> MerchandiserService::getInquiry(long long inquiryId) {
    auto summary = inquiries_.findById(inquiryId);
    if (!summary) return nullopt;

    InquiryWork work;
    work.summary = *summary;
    work.prints = inquiries_.printsOf(inquiryId);
    work.sizes = inquiries_.sizesOf(inquiryId);
    work.designFileName = inquiries_.designFileNameOf(inquiryId);
    work.buyer = buyers_.findById(summary->buyerId).value_or(BuyerProfile{});
    work.quotation = quotations_.latestFor(inquiryId);

    DesignChoice design;
    design.garment = summary->garment;
    design.fabric = summary->fabric;
    design.colorName = summary->colorName;
    design.colorHex = summary->colorHex;
    design.printMethod = summary->printMethod;
    for (const SavedPrint& print : work.prints) design.prints.push_back({print.position, print.kind, "", ""});
    for (const SavedSize& size : work.sizes) design.sizes[size.size] = size.quantity;
    // (The delivery date is left out: a date that was far away when sent may count as "rush" today;
    //  the merchandiser sees the wanted date and can add overhead for rush work.)
    work.estimate = Pricing::estimate(design);

    // Starting point for the cost sheet, taken from the estimate lines, so that
    // sending it unchanged gives the same price the buyer was shown:
    //   the blank garment = 60% fabric + 40% CM (cutting and making)
    //   dyeing and bigger sizes -> fabric, printing -> trims, setup -> trims, rush -> overhead
    //   the bulk discount lowers fabric, CM and printing; the margin starts at the factory's 15%
    double discount = 0, discountable = 0, setupShare = 0;
    for (size_t i = 0; i < work.estimate.lines.size(); ++i) {
        const PriceLine& line = work.estimate.lines[i];
        const string& label = line.label;
        if (label.rfind("Factory margin", 0) == 0) continue;
        if (line.amount < 0) { discount = -line.amount; continue; }
        if (label.rfind("Setup", 0) == 0) { setupShare += line.amount; continue; }
        if (label.rfind("Rush", 0) == 0) { work.suggestion.overhead += line.amount; continue; }

        discountable += line.amount;
        if (i == 0) {
            work.suggestion.fabricCost += line.amount * GARMENT_FABRIC_SHARE;
            work.suggestion.cmCost += line.amount * (1 - GARMENT_FABRIC_SHARE);
        } else if (label.find(" · ") != string::npos) {
            work.suggestion.trimsCost += line.amount;
        } else {
            work.suggestion.fabricCost += line.amount;
        }
    }
    double keep = discountable > 0 ? 1 - discount / discountable : 1;
    auto round2 = [](double value) { return round(value * 100.0) / 100.0; };
    work.suggestion.fabricCost = round2(work.suggestion.fabricCost * keep);
    work.suggestion.cmCost = round2(work.suggestion.cmCost * keep);
    work.suggestion.trimsCost = round2(work.suggestion.trimsCost * keep + setupShare);
    work.suggestion.overhead = round2(work.suggestion.overhead);
    work.suggestion.marginPct = Pricing::FACTORY_MARGIN_PCT;
    return work;
}

// Proxy client: the big design file is loaded only when the merchandiser asks for it
SavedDesignFile MerchandiserService::getDesignFile(long long inquiryId) {
    ProxyDesignFile proxy(inquiryId);
    DesignFile* design = &proxy;
    return design->getDesign();
}

ActionResult MerchandiserService::sendQuotation(long long inquiryId, const QuoteForm& form) {
    const CostSheet& cost = form.cost;
    struct Part { const char* field; const char* name; double value; };
    for (const Part& part : {Part{"fabricCost", "Fabric", cost.fabricCost}, Part{"trimsCost", "Small parts & printing", cost.trimsCost},
                             Part{"cmCost", "Sewing work", cost.cmCost}, Part{"overhead", "Factory costs", cost.overhead}}) {
        if (part.value < 0 || part.value > MAX_COST)
            return fail(part.field, string(part.name) + " must be between ৳0 and ৳10,00,000.");
    }
    if (cost.fabricCost + cost.trimsCost + cost.cmCost + cost.overhead <= 0)
        return fail("fabricCost", "Fill in the costs.");
    if (cost.marginPct < 0 || cost.marginPct > MAX_MARGIN)
        return fail("marginPct", "Profit must be between 0% and 300%.");

    // The status is checked inside the transaction, so two merchandisers
    // pressing "Send" at the same time can't both quote the same inquiry.
    Database& db = Database::instance();
    string buyerName, styleName;
    long long buyerId = 0;
    double price = 0;
    string validUntil;
    db.beginTransaction();
    try {
        auto summary = inquiries_.findById(inquiryId);
        if (!summary || summary->status != "Open") {
            db.rollback();
            return fail("", summary ? "This inquiry is already " + summary->status + "." : "Inquiry not found.");
        }
        buyerName = summary->buyerName;
        buyerId = summary->buyerId;
        styleName = summary->styleName;

        long long costId = quotations_.createCostSheet(inquiryId, cost);
        price = quotations_.quotedPriceOf(costId);
        long long quotationId = quotations_.createQuotation(inquiryId, costId, price, QUOTE_VALID_HOURS);
        validUntil = quotations_.validUntilOf(quotationId);
        inquiries_.updateStatus(inquiryId, "Quoted");
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }
    char priceText[32];
    snprintf(priceText, sizeof priceText, "%.2f", price);
    NotificationService().toBuyer(buyerId, "QUOTATION", "Quotation received",
        "Your quotation for \"" + styleName + "\" is ready: BDT " + priceText + " per piece. It is valid for 24 hours (until " +
        NotificationService::niceDate(validUntil) + (validUntil.size() > 11 ? ", " + validUntil.substr(11) : "") + "). Accept it to place the order.", "/buyer/quotations.html");
    return {true, "", "Quotation sent to " + buyerName};
}

ActionResult MerchandiserService::closeInquiry(long long inquiryId) {
    auto summary = inquiries_.findById(inquiryId);
    if (!summary) return fail("", "Inquiry not found.");
    if (summary->status != "Open") return fail("", "Only inquiries waiting for a quote can be closed.");
    inquiries_.updateStatus(inquiryId, "Closed");
    return {true, "", "Inquiry #" + to_string(inquiryId) + " closed."};
}

string MerchandiserService::nextStatusOf(const string& status) {
    static const map<string, string> NEXT = {
        {"Confirmed", "Sampling"},
        {"Sampling", "In Production"},
        {"In Production", "Inspected"},
        {"Inspected", "Shipped"},
        {"Shipped", "Closed"},
    };
    auto found = NEXT.find(status);
    return found == NEXT.end() ? "" : found->second;
}

vector<OrderSummary> MerchandiserService::listOrders(const string& status) {
    return orders_.listAll(status);
}

optional<OrderWork> MerchandiserService::getOrder(long long poId) {
    auto order = orders_.findById(poId);
    if (!order) return nullopt;

    OrderWork work;
    work.order = *order;
    work.lines = orders_.linesOf(poId);
    work.history = orders_.historyOf(poId);
    work.buyer = buyers_.findById(order->buyerId).value_or(BuyerProfile{});
    work.samples = samples_.listForOrder(poId);
    work.graded = inspections_.gradedCount(poId);
    work.gradeTotals = inspections_.gradeTotals(poId);
    work.nextStatus = nextStatusOf(order->status);
    return work;
}

bool MerchandiserService::canCancel(const string& status) {
    return status == "Confirmed" || status == "Sampling" || status == "In Production" || status == "Inspected";
}

ActionResult MerchandiserService::cancelOrder(long long poId, const string& reasonText, long long userId) {
    string reason = reasonText;
    reason.erase(0, reason.find_first_not_of(" \t\r\n"));
    reason.erase(reason.find_last_not_of(" \t\r\n") + 1);
    if (reason.size() < 5) return fail("reason", "Say why the order is cancelled (the buyer sees it).");
    if (reason.size() > 255) return fail("reason", "Keep the reason under 255 letters.");

    Database& db = Database::instance();
    optional<OrderSummary> order;
    db.beginTransaction();
    try {
        order = orders_.findById(poId);
        if (!order) {
            db.rollback();
            return fail("", "Order not found.");
        }
        if (!canCancel(order->status)) {
            db.rollback();
            return fail("", order->status == "Cancelled" ? "This order is already cancelled."
                                                         : "A shipped order can't be cancelled.");
        }
        orders_.updateStatus(poId, order->status, "Cancelled", userId);
        orders_.saveCancelReason(poId, reason);
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }

    string what = order->poNumber + " (" + order->styleName + ")";
    NotificationService().toBuyer(order->buyerId, "ORDER_STATUS", "Order " + order->poNumber + " cancelled",
        "Your order " + what + " was cancelled. Reason: " + reason, "/buyer/orders.html#" + to_string(poId), poId);
    if (order->status != "Confirmed")
        NotificationService().toRole("Production Manager", "ORDER_STATUS", "Order cancelled: " + order->poNumber,
            what + " was cancelled: stop work on it. Its sewing line is free again.",
            "/production/orders.html#" + to_string(poId), poId);
    NotificationService().toRole("Store Officer", "MATERIALS", "Order cancelled: " + order->poNumber,
        what + " was cancelled. Don't give it more materials; take back what the floor didn't use (stock in: \"Returned from the floor\").",
        "/store/issues.html#" + to_string(poId), poId);
    if (order->status == "In Production" || order->status == "Inspected")
        NotificationService().toRole("QC Inspector", "ORDER_STATUS", "Order cancelled: " + order->poNumber,
            what + " was cancelled: no more grading needed.", "/grading/inspections.html", poId);
    ShopService().announceNewProducts(poId, {"A1"});
    return {true, "", order->poNumber + " is cancelled. Its finished pieces go to the surplus shop."};
}

ActionResult MerchandiserService::advanceOrder(long long poId, const string& currentStatus, long long userId) {
    // Checked and saved in one transaction, so the same step can't be taken twice
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto order = orders_.findById(poId);
        if (!order) {
            db.rollback();
            return fail("", "Order not found.");
        }
        if (order->status != currentStatus) {
            db.rollback();
            return fail("", "This order was already moved to \"" + order->status + "\". Refresh to see it.");
        }
        string next = nextStatusOf(order->status);
        if (next.empty()) {
            db.rollback();
            return fail("", "This order is already finished.");
        }
        if (next == "In Production") {
            bool approved = false;
            for (const Sample& sample : samples_.listForOrder(poId)) approved = approved || sample.status == "Approved";
            if (!approved) {
                db.rollback();
                return fail("", "Production can start only after the buyer approves a sample.");
            }
        }
        if (next == "Shipped" || next == "Closed") {
            db.rollback();
            return fail("", next == "Shipped" ? "Ship the order from the Shipments page (pack it into cartons first)."
                                              : "Mark the delivery on the Shipments page.");
        }
        if (next == "Inspected") {
            long long graded = inspections_.gradedCount(poId);
            if (graded < order->toMake()) {
                db.rollback();
                return fail("", "Quality inspection isn't finished: " + to_string(graded) + " of " +
                                to_string(order->toMake()) + " pieces graded.");
            }
        }

        orders_.updateStatus(poId, order->status, next, userId);
        db.commit();

        static const map<string, string> STEP_TEXT = {
            {"Sampling", "is in sampling: we are making your sample."},
            {"In Production", "is in production: cutting and sewing have started."},
            {"Inspected", "passed quality inspection and will be packed for shipping."}};
        if (STEP_TEXT.count(next))
            NotificationService().toBuyer(order->buyerId, "ORDER_STATUS", "Order " + order->poNumber + ": " + next,
                "Your order " + order->poNumber + " (" + order->styleName + ") " + STEP_TEXT.at(next),
                "/buyer/orders.html#" + to_string(poId), poId);
        if (next == "In Production")
            NotificationService().toRole("Production Manager", "ORDER_STATUS", "Order in production",
                order->poNumber + " (" + order->styleName + ", " + to_string(order->toMake()) +
                " pcs to make, " + to_string(order->extra) + " of them spare) moved to production. Plan it on a line.", "/production/orders.html#" + to_string(poId), poId);
        return {true, "", order->poNumber + " moved to " + (next == "Closed" ? "Delivered" : next) + "."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ActionResult MerchandiserService::changeDeliveryDate(long long poId, const string& deliveryDate) {
    auto order = orders_.findById(poId);
    if (!order) return fail("", "Order not found.");
    if (order->status == "Shipped" || order->status == "Closed")
        return fail("deliveryDate", "The order has already shipped.");
    int days = Pricing::daysUntil(deliveryDate);
    if (days == -100000) return fail("deliveryDate", "Please pick a valid date.");
    if (days < 0) return fail("deliveryDate", "The date can't be in the past.");
    if (days > 730) return fail("deliveryDate", "Pick a date within two years.");

    orders_.updateDeliveryDate(poId, deliveryDate);
    return {true, "", "Delivery date of " + order->poNumber + " saved."};
}

namespace {
    const set<string> SAMPLE_TYPES = {
        "Fit sample", "Size set", "Pre-production sample", "Shipment sample"};
    const set<string> SAMPLE_ORDER_STEPS = {"Sampling", "In Production", "Inspected"};
    const size_t MAX_REMARKS = 255;

    string trimText(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }
}

vector<Sample> MerchandiserService::listSamples() {
    return samples_.listAll();
}

optional<SampleWork> MerchandiserService::getSample(long long sampleId) {
    auto sample = samples_.findById(sampleId);
    if (!sample) return nullopt;

    SampleWork work;
    work.sample = *sample;
    work.orderSamples = samples_.listForOrder(sample->poId);
    auto order = orders_.findById(sample->poId);
    if (order) work.buyer = buyers_.findById(order->buyerId).value_or(BuyerProfile{});
    return work;
}

ActionResult MerchandiserService::createSample(long long poId, const string& type, const string& noteIn) {
    string note = trimText(noteIn);
    if (!SAMPLE_TYPES.count(type)) return fail("type", "Please choose the kind of sample.");
    if (note.size() > MAX_REMARKS) return fail("note", "The note is too long (255 characters max).");

    auto order = orders_.findById(poId);
    if (!order) return fail("order", "Please choose an order.");
    if (!SAMPLE_ORDER_STEPS.count(order->status)) {
        return fail("order", order->status == "Confirmed"
            ? "Move " + order->poNumber + " to Sampling first (Orders page)."
            : order->poNumber + " has already shipped.");
    }

    long long id = samples_.create(poId, type, note);
    return {true, "", type + " for " + order->poNumber + " added.", id};
}

ActionResult MerchandiserService::submitSample(long long sampleId, const string& trackingIn) {
    string trackingNo = trimText(trackingIn);
    if (trackingNo.size() > 60) return fail("trackingNo", "The tracking number is too long (60 characters max).");

    // Checked and saved together, so a double click can't do it twice
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto sample = samples_.findById(sampleId);
        if (!sample) { db.rollback(); return fail("", "Sample not found."); }
        if (sample->status != "Pending") {
            db.rollback();
            return fail("", "This sample is already " + sample->status + ".");
        }
        samples_.markSubmitted(sampleId, trackingNo);
        db.commit();
        NotificationService().toBuyer(sample->buyerId, "SAMPLE", "Sample to review",
            "We sent you the " + sample->type + " for order " + sample->poNumber + " (" + sample->styleName + ")" +
            (trackingNo.empty() ? "" : ", tracking " + trackingNo) + ". Please approve it or ask for changes.",
            "/buyer/orders.html#" + to_string(sample->poId), sample->poId);
        return {true, "", sample->type + " sent to " + sample->buyerName + "."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ActionResult MerchandiserService::decideSample(long long sampleId, bool approved, const string& remarks,
                                               long long userId) {
    SampleDecision result = sampleRules_.decide(sampleId, approved, remarks, userId, 0);
    return {result.ok, result.field, result.message};
}

vector<BuyerSummary> MerchandiserService::listBuyers() {
    return buyers_.listWithStats();
}

optional<BuyerWork> MerchandiserService::getBuyer(long long buyerId) {
    auto summary = buyers_.findWithStats(buyerId);
    if (!summary) return nullopt;
    return BuyerWork{*summary, inquiries_.listForBuyer(buyerId), orders_.listForBuyer(buyerId)};
}
