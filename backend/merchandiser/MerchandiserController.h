#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "merchandiser/MerchandiserService.h"
#include "orders/OrderMaterialsService.h"
#include "orders/InvoiceService.h"
#include "orders/ShipmentService.h"

using namespace std;

class MerchandiserController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleList(const httplib::Request& request, httplib::Response& response);
    void handleGet(const httplib::Request& request, httplib::Response& response);
    void handleGetDesignFile(const httplib::Request& request, httplib::Response& response);
    void handleSendQuotation(const httplib::Request& request, httplib::Response& response);
    void handleClose(const httplib::Request& request, httplib::Response& response);
    void handleListOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetOrder(const httplib::Request& request, httplib::Response& response);
    void handleCancelOrder(const httplib::Request& request, httplib::Response& response);
    void handleAdvanceOrder(const httplib::Request& request, httplib::Response& response);
    void handleDeliveryDate(const httplib::Request& request, httplib::Response& response);
    void handleListBuyers(const httplib::Request& request, httplib::Response& response);
    void handleGetBuyer(const httplib::Request& request, httplib::Response& response);
    void handleListSamples(const httplib::Request& request, httplib::Response& response);
    void handleGetSample(const httplib::Request& request, httplib::Response& response);
    void handleCreateSample(const httplib::Request& request, httplib::Response& response);
    void handleSampleAction(const httplib::Request& request, httplib::Response& response, const string& action);
    void handleMaterialOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetMaterials(const httplib::Request& request, httplib::Response& response);
    void handleSaveMaterials(const httplib::Request& request, httplib::Response& response);
    void handleListShipments(const httplib::Request& request, httplib::Response& response);
    void handleGetShipment(const httplib::Request& request, httplib::Response& response);
    void handleShipmentAction(const httplib::Request& request, httplib::Response& response, const string& action);
    void handleListInvoices(const httplib::Request& request, httplib::Response& response);
    void handleGetInvoice(const httplib::Request& request, httplib::Response& response);
    void handleRecordPayment(const httplib::Request& request, httplib::Response& response);
    void handleDecidePayment(const httplib::Request& request, httplib::Response& response, bool confirm);

    optional<SessionUser> requireMerchandiser(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    MerchandiserService service_;
    OrderMaterialsService materials_;
    ShipmentService shipments_;
    InvoiceService invoices_;
};
