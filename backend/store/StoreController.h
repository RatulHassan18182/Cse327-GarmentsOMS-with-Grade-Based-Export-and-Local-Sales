#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "orders/OrderMaterialsService.h"
#include "shop/FulfilmentService.h"
#include "store/PurchaseService.h"
#include "store/StoreService.h"

using namespace std;

class StoreController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleListMaterials(const httplib::Request& request, httplib::Response& response);
    void handleGetMaterial(const httplib::Request& request, httplib::Response& response);
    void handleSaveMaterial(const httplib::Request& request, httplib::Response& response, bool isNew);
    void handleMoveStock(const httplib::Request& request, httplib::Response& response);
    void handleListSuppliers(const httplib::Request& request, httplib::Response& response);
    void handleGetSupplier(const httplib::Request& request, httplib::Response& response);
    void handleSaveSupplier(const httplib::Request& request, httplib::Response& response, bool isNew);
    void handleListPurchases(const httplib::Request& request, httplib::Response& response);
    void handleGetPurchase(const httplib::Request& request, httplib::Response& response);
    void handleCreatePurchase(const httplib::Request& request, httplib::Response& response);
    void handleReceivePurchase(const httplib::Request& request, httplib::Response& response);
    void handleCancelPurchase(const httplib::Request& request, httplib::Response& response);
    void handleListOrders(const httplib::Request& request, httplib::Response& response);
    void handleGetOrder(const httplib::Request& request, httplib::Response& response);
    void handleIssue(const httplib::Request& request, httplib::Response& response, bool all);
    void handleShopOrders(const httplib::Request& request, httplib::Response& response);
    void handleShopOrder(const httplib::Request& request, httplib::Response& response);
    void handleShopOrderAction(const httplib::Request& request, httplib::Response& response, const string& action);

    optional<SessionUser> requireStoreOfficer(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    StoreService service_;
    PurchaseService purchases_;
    OrderMaterialsService materials_;
    FulfilmentService fulfilment_;
};
