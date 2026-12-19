#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "orders/InvoiceService.h"
#include "orders/ShipmentService.h"
#include "buyer/BuyerService.h"

using namespace std;

class BuyerController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleGetProfile(const httplib::Request& request, httplib::Response& response);
    void handleSaveProfile(const httplib::Request& request, httplib::Response& response);
    void handleRequestQuote(const httplib::Request& request, httplib::Response& response);
    void handlePriceEstimate(const httplib::Request& request, httplib::Response& response);
    void handleListInquiries(const httplib::Request& request, httplib::Response& response);
    void handleGetInquiry(const httplib::Request& request, httplib::Response& response);
    void handleListQuotations(const httplib::Request& request, httplib::Response& response);
    void handleListOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetOrder(const httplib::Request& request, httplib::Response& response);
    void handleSampleDecision(const httplib::Request& request, httplib::Response& response, bool approve);
    void handleQuoteDecision(const httplib::Request& request, httplib::Response& response, bool accept);

    void handlePayInvoice(const httplib::Request& request, httplib::Response& response);

    optional<SessionUser> requireBuyer(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    BuyerService service_;
    ShipmentService shipments_;
    InvoiceService invoices_;
};
