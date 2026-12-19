#ifndef PAYMENTNOTIFIER_H
#define PAYMENTNOTIFIER_H

#include <cstdio>
#include <string>

#include "notifications/NotificationService.h"
#include "shop/CheckoutRepository.h"

using namespace std;

// Subsystem: the notifications
class PaymentNotifier
{
private:
    NotificationService notifications;

public:
    void tellStoreOfficer(const LocalOrder& order, const string& method)
    {
        string express = order.deliveryType == "Express" ? ", EXPRESS" : "";
        notifications.toRole("Store Officer", "SHOP_ORDER", "New shop order " + order.number,
            order.number + " is paid (" + method + "): " + to_string(order.pieces) + " pieces to " + order.district +
            express + ". Pack and dispatch it.",
            "/store/shop-orders.html#" + to_string(order.id));
    }

    void tellCustomer(const LocalOrder& order, const string& method, const string& reference)
    {
        char total[32];
        snprintf(total, sizeof total, "%.2f", order.total);
        notifications.toCustomer(order.customerId, "PAYMENT", "Payment received for " + order.number,
            "We received BDT " + string(total) + " by " + method + " (transaction " + reference + "). We are packing your order.",
            "/shop/orders.html#" + to_string(order.id));
    }
};

#endif
