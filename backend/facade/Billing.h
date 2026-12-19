#ifndef BILLING_H
#define BILLING_H

#include "shop/CheckoutRepository.h"

using namespace std;

// Subsystem: the invoice
class Billing
{
private:
    CheckoutRepository repository;

public:
    void createInvoice(long long orderId, double amount)
    {
        repository.createPaidInvoice(orderId, amount);
    }
};

#endif
