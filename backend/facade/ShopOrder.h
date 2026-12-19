#ifndef SHOPORDER_H
#define SHOPORDER_H

#include <optional>

#include "shop/CheckoutRepository.h"

using namespace std;

// Subsystem: the shop order
class ShopOrder
{
private:
    CheckoutRepository repository;

public:
    optional<LocalOrder> lock(long long orderId)
    {
        return repository.lockOrder(orderId);
    }

    void markPaid(long long orderId)
    {
        repository.setOrderStatus(orderId, "Paid");
    }
};

#endif
