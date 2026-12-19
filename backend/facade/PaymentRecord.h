#ifndef PAYMENTRECORD_H
#define PAYMENTRECORD_H

#include <random>
#include <string>

#include "shop/CheckoutRepository.h"

using namespace std;

// Subsystem: the payment record
class PaymentRecord
{
private:
    CheckoutRepository repository;

    string transactionId(char first)
    {
        static mt19937 random{random_device{}()};
        static const char* SET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        string id(1, first);
        for (int i = 0; i < 9; i++)
        {
            id += SET[random() % 32];
        }
        return id;
    }

public:
    void saveFailed(long long orderId, const string& method, double amount, const string& accountHint,
                    const string& reason)
    {
        int methodId = repository.methodId(method);
        repository.addPayment(orderId, methodId, amount, "", accountHint, "Failed", reason);
    }

    string saveSuccess(long long orderId, const string& method, double amount, const string& accountHint,
                       char referencePrefix)
    {
        int methodId = repository.methodId(method);
        string reference = transactionId(referencePrefix);
        repository.addPayment(orderId, methodId, amount, reference, accountHint, "Success", "");
        repository.setPaymentMethod(orderId, methodId);
        return reference;
    }
};

#endif
