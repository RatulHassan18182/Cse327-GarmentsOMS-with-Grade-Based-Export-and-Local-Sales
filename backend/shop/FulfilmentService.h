#pragma once
#include <optional>
#include <string>
#include <vector>

#include "shop/CheckoutRepository.h"

using namespace std;

struct FulfilmentResult {
    bool ok = false;
    string field;
    string message;
};

class FulfilmentService {
public:
    static const vector<string>& couriers();

    vector<LocalOrder> listOrders();
    optional<LocalOrder> getOrder(long long orderId);

    FulfilmentResult dispatch(long long orderId, const string& courier, string trackingCode);
    FulfilmentResult markInTransit(long long orderId);
    FulfilmentResult markDelivered(long long orderId);
    FulfilmentResult cancel(long long orderId, const string& reason);

private:
    CheckoutRepository orders_;
};
