#include "buyer/BuyerService.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <regex>
#include <set>
#include <stdexcept>

#include "adapter/BangladeshiTaka.h"
#include "adapter/TakaAdapter.h"
#include "orders/Pricing.h"
#include "core/Database.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        auto end = text.find_last_not_of(" \t\r\n");
        return text.substr(start, end - start + 1);
    }

    SaveProfileResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    QuoteResult quoteProblem(const string& field, const string& message) {
        return {false, field, message, 0};
    }

    const set<string> GARMENTS = {"tshirt", "polo", "shirt", "hoodie", "sweatshirt", "jacket", "pant", "shorts"};
    const set<string> PANT_GARMENTS = {"pant", "shorts"};
    const set<string> FABRICS  = {"cotton", "cotton_poly", "polyester", "fleece"};
    const set<string> PRINT_METHODS = {"none", "screen_print", "embroidery", "heat_transfer"};

    const set<string> TOP_POSITIONS  = {"left_chest", "front_center", "back_center", "sleeve"};
    const set<string> PANT_POSITIONS = {"front_thigh", "back_pocket", "side_leg"};
    const set<string> TOP_SIZES  = {"XS", "S", "M", "L", "XL", "2XL", "3XL"};
    const set<string> PANT_SIZES = {"28", "30", "32", "34", "36", "38", "40"};

    const long long MAX_QUANTITY = 1000000;
    const size_t MAX_LOGO_LENGTH = 1500000;
    const size_t MAX_DESIGN_FILE_LENGTH = 7000000;

    bool isColorHex(const string& text) {
        return regex_match(text, regex("#[0-9a-fA-F]{6}"));
    }

    // Checked by hand: regex is too slow for a 1 MB text
    bool isPictureDataUrl(const string& src) {
        const string png = "data:image/png;base64,", jpeg = "data:image/jpeg;base64,";
        size_t start;
        if (src.compare(0, png.size(), png) == 0) start = png.size();
        else if (src.compare(0, jpeg.size(), jpeg) == 0) start = jpeg.size();
        else return false;
        if (src.size() == start || src.size() > MAX_LOGO_LENGTH) return false;
        for (size_t i = start; i < src.size(); ++i) {
            char c = src[i];
            if (!isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '/' && c != '=') return false;
        }
        return true;
    }

    bool isDesignFileDataUrl(const string& src) {
        size_t start = 0;
        for (const string type : {"data:image/png;base64,", "data:image/jpeg;base64,", "data:application/pdf;base64,"})
            if (src.compare(0, type.size(), type) == 0) start = type.size();
        if (start == 0 || src.size() == start || src.size() > MAX_DESIGN_FILE_LENGTH) return false;
        for (size_t i = start; i < src.size(); ++i) {
            char c = src[i];
            if (!isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '/' && c != '=') return false;
        }
        return true;
    }
}

BuyerProfile BuyerService::getProfile(const SessionUser& user) {
    auto profile = buyers_.findByUserId(user.id);
    if (!profile) {
        buyers_.createForUser(user.id, user.fullName, "");
        profile = buyers_.findByUserId(user.id);
        if (!profile) throw runtime_error("Could not create the company profile");
    }
    return *profile;
}

SaveProfileResult BuyerService::saveProfile(const SessionUser& user, BuyerProfile form) {
    form.companyName   = trim(form.companyName);
    form.country       = trim(form.country);
    form.email         = trim(form.email);
    form.phone         = trim(form.phone);
    form.address       = trim(form.address);
    transform(form.email.begin(), form.email.end(), form.email.begin(), ::tolower);

    if (form.companyName.size() < 2)   return problem("companyName", "Please enter your company name.");
    if (form.companyName.size() > 160) return problem("companyName", "Company name is too long.");
    if (form.country.size() > 80)      return problem("country", "Country name is too long.");
    if (!form.email.empty() &&
        (form.email.size() > 160 || !regex_match(form.email, regex("[^\\s@]+@[^\\s@]+\\.[^\\s@]+"))))
        return problem("email", "Please enter a valid email.");
    if (!form.phone.empty() && !regex_match(form.phone, regex("[0-9+()\\- ]{6,30}")))
        return problem("phone", "Use digits only, e.g. +44 20 7946 0958.");
    if (form.address.size() > 500)     return problem("address", "Address is too long.");

    getProfile(user);
    buyers_.update(user.id, form);
    return {true, "", "Company profile saved."};
}

string BuyerService::checkDesign(DesignChoice& design, bool complete, string& field) {
    design.colorName = trim(design.colorName);

    field = "garment";
    if (!GARMENTS.count(design.garment)) return "Please choose a garment.";
    field = "fabric";
    if (!FABRICS.count(design.fabric)) return "Please choose a fabric.";
    field = "color";
    if (design.colorName.empty() || design.colorName.size() > 40 || !isColorHex(design.colorHex))
        return "Please choose a colour.";

    const bool pant = PANT_GARMENTS.count(design.garment) > 0;
    const set<string>& positions = pant ? PANT_POSITIONS : TOP_POSITIONS;
    const set<string>& sizes = pant ? PANT_SIZES : TOP_SIZES;

    field = "printing";
    if (!PRINT_METHODS.count(design.printMethod)) return "Please choose how to print.";
    if (design.printMethod == "none") {
        design.prints.clear();
    } else {
        if (design.prints.empty()) return "Choose at least one print position.";
        set<string> used;
        for (PrintChoice& print : design.prints) {
            if (!positions.count(print.position)) return "That print position is not available on this garment.";
            if (!used.insert(print.position).second) return "Each position can be used once.";
            print.text = trim(print.text);
            if (print.kind == "text") {
                print.logo.clear();
                if (complete && print.text.empty()) return "Type the text for every print position.";
                if (print.text.size() > 40) return "Print text is too long (40 characters max).";
            } else if (print.kind == "logo") {
                print.text.clear();
                if (complete && !isPictureDataUrl(print.logo))
                    return "Upload a logo (PNG or JPEG under 1 MB) for every logo position.";
            } else {
                return "Choose logo or text for every print position.";
            }
        }
    }

    field = "designFile";
    if (design.designFile.empty()) {
        design.designFileName.clear();
    } else {
        if (!isDesignFileDataUrl(design.designFile)) return "The design file must be a PNG, JPG or PDF under 5 MB.";
        design.designFileName = trim(design.designFileName);
        size_t slash = design.designFileName.find_last_of("/\\");
        if (slash != string::npos) design.designFileName = design.designFileName.substr(slash + 1);
        if (design.designFileName.empty()) design.designFileName = "design";
        if (design.designFileName.size() > 120) design.designFileName = design.designFileName.substr(design.designFileName.size() - 120);
    }

    field = "sizes";
    long long total = 0;
    for (const auto& [size, count] : design.sizes) {
        if (!sizes.count(size)) return "Size " + size + " is not available for this garment.";
        if (count < 0 || count > MAX_QUANTITY) return "Check the quantity for size " + size + ".";
        total += count;
    }
    if (total > MAX_QUANTITY) return "That quantity is too large.";
    if (complete && total < Pricing::MIN_ORDER)
        return "The smallest order is " + to_string(Pricing::MIN_ORDER) + " pieces in total.";

    field = "wantedDelivery";
    if (!design.wantedDelivery.empty()) {
        int days = Pricing::daysUntil(design.wantedDelivery);
        if (days == -100000) return "Please pick a real date.";
        if (days < Pricing::MIN_DELIVERY_DAYS)
            return "We need at least " + to_string(Pricing::MIN_DELIVERY_DAYS) + " days to make your order.";
        if (days > 365) return "Please pick a date within one year.";
    }

    field = "";
    return "";
}

// Adapter client: the price is in taka, the buyer also sees it in dollars
void BuyerService::addDollarPrices(PriceEstimate& price) {
    double rate = settings_.exchangeRate();

    BangladeshiTaka unitTaka(price.unitPrice);
    BangladeshiTaka totalTaka(price.total);

    TakaAdapter unitAdapter(&unitTaka, rate);
    TakaAdapter totalAdapter(&totalTaka, rate);

    Currency* unitCurrency = &unitAdapter;
    Currency* totalCurrency = &totalAdapter;

    price.unitPriceUSD = round(unitCurrency->getDollar() * 100) / 100;
    price.totalUSD = round(totalCurrency->getDollar() * 100) / 100;
    price.exchangeRate = rate;
}

PriceResult BuyerService::estimatePrice(DesignChoice design) {
    PriceResult result;
    result.message = checkDesign(design, false, result.field);
    if (!result.message.empty()) return result;
    result.ok = true;
    result.price = Pricing::estimate(design);
    addDollarPrices(result.price);
    return result;
}

QuoteResult BuyerService::requestQuote(const SessionUser& user, QuoteRequest request) {
    request.styleName = trim(request.styleName);
    request.targetPrice = trim(request.targetPrice);

    if (request.styleName.size() < 2)   return quoteProblem("styleName", "Give your design a name.");
    if (request.styleName.size() > 120) return quoteProblem("styleName", "The name is too long.");
    if (!request.targetPrice.empty() &&
        !regex_match(request.targetPrice, regex("[0-9]{1,6}(\\.[0-9]{1,2})?")))
        return quoteProblem("targetPrice", "Use a price like 450 (taka per piece).");

    string field;
    string problem = checkDesign(request.design, true, field);
    if (!problem.empty()) return quoteProblem(field, problem);

    // The price is worked out here, never taken from the browser
    PriceEstimate price = Pricing::estimate(request.design);
    addDollarPrices(price);

    BuyerProfile company = getProfile(user);

    NewInquiry inquiry;
    inquiry.buyerId     = company.buyerId;
    inquiry.createdBy   = user.id;
    inquiry.styleName   = request.styleName;
    inquiry.targetPrice = request.targetPrice;
    inquiry.design      = request.design;
    inquiry.price       = price;

    Database& db = Database::instance();
    long long inquiryId = 0;
    db.beginTransaction();
    try {
        inquiryId = inquiries_.create(inquiry);
        db.commit();
    } catch (...) {
        db.rollback();
        throw;
    }

    NotificationService().toRole("Merchandiser", "INQUIRY", "New inquiry",
        company.companyName + " sent \"" + request.styleName + "\" for a quotation.",
        "/merchandiser/inquiries.html#" + to_string(inquiryId));

    QuoteResult result = {true, "", "Your design was sent. We will send you a quotation soon.", inquiryId};
    result.price = price;
    return result;
}

vector<InquirySummary> BuyerService::listInquiries(const SessionUser& user) {
    return inquiries_.listForBuyer(getProfile(user).buyerId);
}

optional<InquiryDetails> BuyerService::getInquiry(const SessionUser& user, long long inquiryId) {
    // Looked up together with the buyer, so nobody can open someone else's inquiry
    auto summary = inquiries_.findForBuyer(getProfile(user).buyerId, inquiryId);
    if (!summary) return nullopt;
    return InquiryDetails{*summary, inquiries_.printsOf(inquiryId), inquiries_.sizesOf(inquiryId),
                          inquiries_.designFileOf(inquiryId)};
}

vector<BuyerQuote> BuyerService::listQuotations(const SessionUser& user) {
    return quotations_.listForBuyer(getProfile(user).buyerId);
}

QuoteDecision BuyerService::acceptQuotation(const SessionUser& user, long long quotationId) {
    long long buyerId = getProfile(user).buyerId;
    QuoteDecision result;

    // Everything is checked and saved inside one transaction, so a quotation
    // can never be accepted twice (e.g. a double click).
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto quote = quotations_.findForBuyer(buyerId, quotationId);
        auto inquiry = quote ? inquiries_.findForBuyer(buyerId, quote->inquiryId) : nullopt;
        if (!quote || !inquiry) {
            db.rollback();
            return {false, "Quotation not found.", ""};
        }
        if (quote->status == "Expired") {
            db.rollback();
            return {false, "This quotation has expired. Ask for a new price.", ""};
        }
        if (quote->status != "Sent" || inquiry->status != "Quoted") {
            db.rollback();
            return {false, "This quotation was already " + quote->status + ".", ""};
        }

        time_t now = time(nullptr);
        char poNumber[32], styleNo[32];
        snprintf(poNumber, sizeof poNumber, "PO-%d-%04lld", localtime(&now)->tm_year + 1900, inquiry->id);
        snprintf(styleNo, sizeof styleNo, "ST-%04lld", inquiry->id);

        NewPurchaseOrder order;
        order.buyerId     = buyerId;
        order.inquiryId   = inquiry->id;
        order.quotationId = quote->id;
        order.createdBy   = user.id;
        order.poNumber    = poNumber;
        order.styleNo     = styleNo;
        order.description = inquiry->styleName + " - " + Pricing::garmentName(inquiry->garment) + ", " +
                            Pricing::fabricName(inquiry->fabric);
        order.color       = inquiry->colorName;
        order.unitPrice   = quote->price;
        if (!inquiry->wantedDelivery.empty() && Pricing::daysUntil(inquiry->wantedDelivery) >= 0)
            order.deliveryDate = inquiry->wantedDelivery;
        for (const SavedSize& size : inquiries_.sizesOf(inquiry->id))
            order.lines.push_back({size.size, size.quantity, Pricing::sparePieces(size.quantity)});

        long long poId = orders_.create(order);
        quotations_.updateStatus(quote->id, "Accepted");
        inquiries_.updateStatus(inquiry->id, "Converted");
        db.commit();

        NotificationService().toRole("Merchandiser", "QUOTATION", "Quotation accepted",
            getProfile(user).companyName + " accepted the quotation for \"" + inquiry->styleName + "\". Order " +
            order.poNumber + " is confirmed.", "/merchandiser/orders.html#" + to_string(poId), poId);

        result = {true, "Order " + order.poNumber + " placed. We will start sampling soon.", order.poNumber};
    } catch (...) {
        db.rollback();
        throw;
    }
    return result;
}

QuoteDecision BuyerService::rejectQuotation(const SessionUser& user, long long quotationId) {
    long long buyerId = getProfile(user).buyerId;

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto quote = quotations_.findForBuyer(buyerId, quotationId);
        if (!quote) {
            db.rollback();
            return {false, "Quotation not found.", ""};
        }
        bool expired = quote->status == "Expired";
        if ((quote->status != "Sent" && !expired) || quote->inquiryStatus != "Quoted") {
            db.rollback();
            return {false, "This quotation was already " + quote->status + ".", ""};
        }

        quotations_.updateStatus(quote->id, expired ? "Expired" : "Rejected");
        inquiries_.updateStatus(quote->inquiryId, "Open");
        db.commit();

        NotificationService().toRole("Merchandiser", "QUOTATION", expired ? "New price requested" : "Quotation rejected",
            getProfile(user).companyName + (expired ? " asked for a new price for \"" : " rejected the quotation for \"") +
            quote->styleName + "\". The inquiry is open again.", "/merchandiser/inquiries.html#" + to_string(quote->inquiryId));
        return {true, expired ? "We asked the factory for a new price." : "Quotation rejected. The factory can send you a new price.", ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}

vector<OrderSummary> BuyerService::listOrders(const SessionUser& user) {
    return orders_.listForBuyer(getProfile(user).buyerId);
}

optional<OrderDetails> BuyerService::getOrder(const SessionUser& user, long long poId) {
    // Looked up together with the buyer, so nobody can open someone else's order
    auto order = orders_.findForBuyer(getProfile(user).buyerId, poId);
    if (!order) return nullopt;
    return OrderDetails{*order, orders_.linesOf(poId), orders_.historyOf(poId), samples_.listForOrder(poId)};
}

SampleDecision BuyerService::decideSample(const SessionUser& user, long long sampleId, bool approved,
                                          const string& remarks) {
    return sampleRules_.decide(sampleId, approved, remarks, user.id, getProfile(user).buyerId);
}
