#include "buyer/BuyerController.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "auth/AuthController.h"
#include "orders/InvoiceJson.h"
#include "orders/ShipmentJson.h"

using namespace std;

using nlohmann::json;

namespace {
    void sendJson(httplib::Response& response, int status, const json& body) {
        response.status = status;
        response.set_content(body.dump(), "application/json");
    }

    DesignChoice readDesign(const json& design) {
        if (!design.is_object()) throw json::type_error::create(302, "design must be an object", nullptr);
        DesignChoice choice;
        choice.garment     = design.value("garment", "");
        choice.fabric      = design.value("fabric", "");
        choice.colorName   = design.value("colorName", "");
        choice.colorHex    = design.value("colorHex", "");
        choice.printMethod = design.value("printMethod", "");
        choice.wantedDelivery = design.value("wantedDelivery", "");
        choice.designFile     = design.value("designFile", "");
        choice.designFileName = design.value("designFileName", "");

        json prints = design.value("prints", json::array());
        if (!prints.is_array()) throw json::type_error::create(302, "prints must be a list", nullptr);
        for (const json& item : prints) {
            PrintChoice print;
            print.position = item.value("position", "");
            print.kind     = item.value("kind", "");
            print.text     = item.value("text", "");
            print.logo     = item.value("logo", "");
            choice.prints.push_back(print);
        }

        json sizes = design.value("sizes", json::object());
        if (!sizes.is_object()) throw json::type_error::create(302, "sizes must be an object", nullptr);
        for (const auto& [size, count] : sizes.items()) choice.sizes[size] = count.get<long long>();
        return choice;
    }

    json priceToJson(const PriceEstimate& price) {
        json lines = json::array();
        for (const PriceLine& line : price.lines) lines.push_back({{"label", line.label}, {"amount", line.amount}});
        return {{"lines", lines}, {"quantity", price.quantity}, {"pricedFor", price.pricedFor},
                {"unitPrice", price.unitPrice}, {"total", price.total},
                {"unitPriceUSD", price.unitPriceUSD}, {"totalUSD", price.totalUSD}, {"exchangeRate", price.exchangeRate}};
    }

    json summaryToJson(const InquirySummary& item) {
        return {{"id", item.id}, {"styleName", item.styleName}, {"status", item.status},
                {"createdAt", item.createdAt}, {"quantity", item.quantity}, {"targetPrice", item.targetPrice},
                {"garment", item.garment}, {"fabric", item.fabric}, {"colorName", item.colorName},
                {"colorHex", item.colorHex}, {"printMethod", item.printMethod},
                {"estUnitPrice", item.estUnitPrice}, {"estTotal", item.estTotal},
                {"wantedDelivery", item.wantedDelivery}, {"printCount", item.printCount}};
    }

    json profileToJson(const BuyerProfile& profile) {
        return {{"companyName", profile.companyName}, {"country", profile.country},
                {"contactPerson", profile.contactPerson}, {"email", profile.email},
                {"phone", profile.phone}, {"address", profile.address}};
    }
}

void BuyerController::addRoutes(httplib::Server& server) {
    server.Get("/api/buyer/profile", [this](const httplib::Request& request, httplib::Response& response) {
        handleGetProfile(request, response);
    });
    server.Post("/api/buyer/price-estimate", [this](const httplib::Request& request, httplib::Response& response) {
        handlePriceEstimate(request, response);
    });
    server.Get("/api/buyer/inquiries", [this](const httplib::Request& request, httplib::Response& response) {
        handleListInquiries(request, response);
    });
    server.Get(R"(/api/buyer/inquiries/(\d+))", [this](const httplib::Request& request, httplib::Response& response) {
        handleGetInquiry(request, response);
    });
    server.Get("/api/buyer/quotations", [this](const httplib::Request& request, httplib::Response& response) {
        handleListQuotations(request, response);
    });
    server.Post(R"(/api/buyer/quotations/(\d+)/accept)", [this](const httplib::Request& request, httplib::Response& response) {
        handleQuoteDecision(request, response, true);
    });
    server.Post(R"(/api/buyer/quotations/(\d+)/reject)", [this](const httplib::Request& request, httplib::Response& response) {
        handleQuoteDecision(request, response, false);
    });
    server.Get("/api/buyer/orders", [this](const httplib::Request& request, httplib::Response& response) {
        handleListOrders(request, response);
    });
    server.Get(R"(/api/buyer/orders/(\d+))", [this](const httplib::Request& request, httplib::Response& response) {
        handleGetOrder(request, response);
    });
    server.Post(R"(/api/buyer/invoices/(\d+)/pay)", [this](const httplib::Request& request, httplib::Response& response) {
        handlePayInvoice(request, response);
    });
    server.Post(R"(/api/buyer/samples/(\d+)/approve)", [this](const httplib::Request& request, httplib::Response& response) {
        handleSampleDecision(request, response, true);
    });
    server.Post(R"(/api/buyer/samples/(\d+)/reject)", [this](const httplib::Request& request, httplib::Response& response) {
        handleSampleDecision(request, response, false);
    });
    server.Post("/api/buyer/inquiries", [this](const httplib::Request& request, httplib::Response& response) {
        handleRequestQuote(request, response);
    });
    server.Put("/api/buyer/profile", [this](const httplib::Request& request, httplib::Response& response) {
        handleSaveProfile(request, response);
    });
}

optional<SessionUser> BuyerController::requireBuyer(const httplib::Request& request, httplib::Response& response) {
    auto user = auth_.currentUser(AuthController::sessionToken(request));
    if (!user) {
        sendJson(response, 401, {{"ok", false}, {"message", "Please log in."}});
        return nullopt;
    }
    if (user->role != "Buyer") {
        sendJson(response, 403, {{"ok", false}, {"message", "Only buyers can use this page."}});
        return nullopt;
    }
    return user;
}

// GET /api/buyer/profile
void BuyerController::handleGetProfile(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        sendJson(response, 200, {{"ok", true}, {"profile", profileToJson(service_.getProfile(*user))}});
    } catch (const exception& error) {
        cerr << "[buyer profile] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// PUT /api/buyer/profile
void BuyerController::handleSaveProfile(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    try {
        auto user = requireBuyer(request, response);
        if (!user) return;

        BuyerProfile form;
        form.companyName   = body.value("companyName", "");
        form.country       = body.value("country", "");
        form.email         = body.value("email", "");
        form.phone         = body.value("phone", "");
        form.address       = body.value("address", "");

        SaveProfileResult result = service_.saveProfile(*user, form);
        if (result.saved) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        cerr << "[buyer profile] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/buyer/price-estimate
void BuyerController::handlePriceEstimate(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    auto user = requireBuyer(request, response);
    if (!user) return;

    DesignChoice design;
    try {
        design = readDesign(body.value("design", json::object()));
    } catch (const json::exception&) {
        sendJson(response, 400, {{"ok", false}, {"message", "Some design data has the wrong format."}});
        return;
    }

    try {
        PriceResult result = service_.estimatePrice(design);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"price", priceToJson(result.price)}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        cerr << "[price estimate] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/buyer/inquiries
void BuyerController::handleRequestQuote(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }

    auto user = requireBuyer(request, response);
    if (!user) return;

    QuoteRequest form;
    try {
        form.styleName   = body.value("styleName", "");
        form.targetPrice = body.value("targetPrice", "");
        form.design      = readDesign(body.value("design", json::object()));
    } catch (const json::exception&) {
        sendJson(response, 400, {{"ok", false}, {"message", "Some design data has the wrong format."}});
        return;
    }

    try {
        QuoteResult result = service_.requestQuote(*user, form);
        if (result.sent) {
            sendJson(response, 201, {{"ok", true}, {"message", result.message}, {"inquiryId", result.inquiryId},
                                     {"price", priceToJson(result.price)}});
        } else {
            sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
        }
    } catch (const exception& error) {
        cerr << "[request quote] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// GET /api/buyer/inquiries
void BuyerController::handleListInquiries(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        json list = json::array();
        for (const InquirySummary& item : service_.listInquiries(*user)) list.push_back(summaryToJson(item));
        sendJson(response, 200, {{"ok", true}, {"inquiries", list}});
    } catch (const exception& error) {
        cerr << "[list inquiries] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// GET /api/buyer/inquiries/{id}
void BuyerController::handleGetInquiry(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;

        long long inquiryId = stoll(request.matches[1]);
        auto details = service_.getInquiry(*user, inquiryId);
        if (!details) {
            sendJson(response, 404, {{"ok", false}, {"message", "Inquiry not found."}});
            return;
        }

        json inquiry = summaryToJson(details->summary);
        inquiry["prints"] = json::array();
        for (const SavedPrint& print : details->prints)
            inquiry["prints"].push_back({{"position", print.position}, {"kind", print.kind},
                                         {"text", print.text}, {"logo", print.logo}});
        inquiry["sizes"] = json::array();
        for (const SavedSize& size : details->sizes)
            inquiry["sizes"].push_back({{"size", size.size}, {"quantity", size.quantity}});
        inquiry["designFile"] = details->designFile.data.empty() ? json(nullptr)
            : json{{"name", details->designFile.name}, {"data", details->designFile.data}};
        sendJson(response, 200, {{"ok", true}, {"inquiry", inquiry}});
    } catch (const out_of_range&) {
        sendJson(response, 404, {{"ok", false}, {"message", "Inquiry not found."}});
    } catch (const exception& error) {
        cerr << "[get inquiry] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// GET /api/buyer/quotations
void BuyerController::handleListQuotations(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        json list = json::array();
        for (const BuyerQuote& quote : service_.listQuotations(*user)) {
            list.push_back({{"id", quote.id}, {"inquiryId", quote.inquiryId}, {"styleName", quote.styleName},
                            {"garment", quote.garment}, {"colorName", quote.colorName}, {"colorHex", quote.colorHex},
                            {"quantity", quote.quantity}, {"price", quote.price}, {"validUntil", quote.validUntil},
                            {"status", quote.status}, {"createdAt", quote.createdAt},
                            {"targetPrice", quote.targetPrice}, {"estUnitPrice", quote.estUnitPrice},
                            {"inquiryStatus", quote.inquiryStatus}, {"poNumber", quote.poNumber}});
        }
        sendJson(response, 200, {{"ok", true}, {"quotations", list}});
    } catch (const exception& error) {
        cerr << "[list quotations] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/buyer/quotations/{id}/accept
// POST /api/buyer/quotations/{id}/reject
void BuyerController::handleQuoteDecision(const httplib::Request& request, httplib::Response& response, bool accept) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        long long quotationId = 0;
        try { quotationId = stoll(request.matches[1]); } catch (...) {}

        QuoteDecision result = accept ? service_.acceptQuotation(*user, quotationId)
                                      : service_.rejectQuotation(*user, quotationId);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"poNumber", result.poNumber}});
        else sendJson(response, 400, {{"ok", false}, {"message", result.message}});
    } catch (const exception& error) {
        cerr << "[quote decision] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

namespace {
    json orderToJson(const OrderSummary& order) {
        return {{"id", order.id}, {"poNumber", order.poNumber}, {"inquiryId", order.inquiryId},
                {"styleNo", order.styleNo}, {"styleName", order.styleName}, {"garment", order.garment},
                {"fabric", order.fabric}, {"colorName", order.colorName}, {"colorHex", order.colorHex},
                {"orderDate", order.orderDate}, {"deliveryDate", order.deliveryDate}, {"status", order.status},
                {"quantity", order.quantity}, {"extra", order.extra}, {"toMake", order.toMake()}, {"unitPrice", order.unitPrice}, {"total", order.total},
                {"cancelReason", order.cancelReason}, {"cancelledAt", order.cancelledAt},
                {"samplesToReview", order.samplesToReview}};
    }

    json sampleToJson(const Sample& sample) {
        return {{"id", sample.id}, {"type", sample.type}, {"note", sample.note}, {"status", sample.status},
                {"remarks", sample.remarks}, {"createdAt", sample.createdAt}, {"submittedOn", sample.submittedOn},
                {"trackingNo", sample.trackingNo}, {"approvedOn", sample.approvedOn}, {"rejectedOn", sample.rejectedOn},
                {"decidedBy", sample.decidedBy}, {"decidedByBuyer", sample.decidedByRole == "Buyer"}};
    }
}

// GET /api/buyer/orders
void BuyerController::handleListOrders(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        json list = json::array();
        for (const OrderSummary& order : service_.listOrders(*user)) list.push_back(orderToJson(order));
        sendJson(response, 200, {{"ok", true}, {"orders", list}});
    } catch (const exception& error) {
        cerr << "[list orders] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// GET /api/buyer/orders/{id}
void BuyerController::handleGetOrder(const httplib::Request& request, httplib::Response& response) {
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;

        long long poId = stoll(request.matches[1]);
        auto details = service_.getOrder(*user, poId);
        if (!details) {
            sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
            return;
        }

        json order = orderToJson(details->order);
        order["sizes"] = json::array();
        for (const OrderLine& line : details->lines)
            order["sizes"].push_back({{"size", line.size}, {"quantity", line.quantity}});
        order["history"] = json::array();
        for (const StatusChange& change : details->history)
            order["history"].push_back({{"status", change.status}, {"changedAt", change.changedAt}});
        order["samples"] = json::array();
        for (const Sample& sample : details->samples) order["samples"].push_back(sampleToJson(sample));
        auto shipment = shipments_.shipmentOf(poId);
        order["shipment"] = shipment ? shipmentToJson(*shipment) : json(nullptr);
        auto invoice = invoices_.invoiceOfOrder(poId);
        order["invoice"] = invoice ? invoiceToJson(*invoice, true) : json(nullptr);

        sendJson(response, 200, {{"ok", true}, {"order", order}});
    } catch (const out_of_range&) {
        sendJson(response, 404, {{"ok", false}, {"message", "Order not found."}});
    } catch (const exception& error) {
        cerr << "[get order] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/buyer/samples/{id}/approve
// POST /api/buyer/samples/{id}/reject
void BuyerController::handleSampleDecision(const httplib::Request& request, httplib::Response& response, bool approve) {
    json body = request.body.empty() ? json::object() : json::parse(request.body, nullptr, false);
    if (!body.is_object() || !body.value("remarks", json("")).is_string()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid."}});
        return;
    }
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        long long sampleId = 0;
        try { sampleId = stoll(request.matches[1]); } catch (...) {}

        SampleDecision result = service_.decideSample(*user, sampleId, approve, body.value("remarks", ""));
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        cerr << "[sample decision] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}

// POST /api/buyer/invoices/{id}/pay
// A SIMULATED bank transfer: no real money moves. It waits for a merchandiser to confirm it.
void BuyerController::handlePayInvoice(const httplib::Request& request, httplib::Response& response) {
    json body = json::parse(request.body, nullptr, false);
    if (!body.is_object()) {
        sendJson(response, 400, {{"ok", false}, {"message", "The request is not valid JSON."}});
        return;
    }
    try {
        auto user = requireBuyer(request, response);
        if (!user) return;
        BuyerPaymentForm form;
        try {
            form.amount = body.at("amount").get<double>();
            form.method = body.at("method").get<string>();
            form.bankName = body.value("bankName", "");
            form.lcNumber = body.value("lcNumber", "");
            form.fromAccount = body.value("fromAccount", "");
        } catch (const json::exception&) {
            sendJson(response, 400, {{"ok", false}, {"message", "The payment form is not valid."}});
            return;
        }
        long long invoiceId = stoll(request.matches[1]);
        InvoiceResult result = invoices_.submitBuyerPayment(service_.getProfile(*user).buyerId, user->id, invoiceId, form);
        if (result.ok) sendJson(response, 200, {{"ok", true}, {"message", result.message}, {"reference", result.reference}});
        else sendJson(response, 400, {{"ok", false}, {"field", result.field}, {"message", result.message}});
    } catch (const exception& error) {
        cerr << "[buyer pay invoice] " << error.what() << "\n";
        sendJson(response, 500, {{"ok", false}, {"message", "Something went wrong on the server. Please try again."}});
    }
}
