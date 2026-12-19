#ifndef SHOPSTOCK_H
#define SHOPSTOCK_H

#include "shop/CheckoutRepository.h"

using namespace std;

// Subsystem: the pieces in stock
class ShopStock
{
private:
    CheckoutRepository repository;

public:
    void markSold(long long orderId)
    {
        repository.setPiecesStatus(orderId, "SOLD");
    }
};

#endif
