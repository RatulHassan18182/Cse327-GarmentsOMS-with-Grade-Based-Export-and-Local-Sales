#pragma once
#include <httplib.h>

#include "auth/AuthService.h"
#include "shop/CheckoutService.h"
#include "shop/ShopService.h"

using namespace std;

class ShopController {
public:
    void addRoutes(httplib::Server& server);

private:
    void handleProducts(const httplib::Request& request, httplib::Response& response);
    void handleProduct(const httplib::Request& request, httplib::Response& response);
    void handleCart(const httplib::Request& request, httplib::Response& response);
    void handleCartChange(const httplib::Request& request, httplib::Response& response, bool add);
    void handleCheckoutInfo(const httplib::Request& request, httplib::Response& response);
    void handlePlaceOrder(const httplib::Request& request, httplib::Response& response);
    void handleOrders(const httplib::Request& request, httplib::Response& response);
    void handleOrder(const httplib::Request& request, httplib::Response& response);
    void handlePay(const httplib::Request& request, httplib::Response& response);
    void handleCancel(const httplib::Request& request, httplib::Response& response);

    long long requireCustomer(const httplib::Request& request, httplib::Response& response);

    AuthService auth_;
    ShopService service_;
    CheckoutService checkout_;
};
