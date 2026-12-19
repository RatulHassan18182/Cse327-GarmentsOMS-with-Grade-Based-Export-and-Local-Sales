#pragma once
#include <optional>
#include <string>
#include <vector>

#include "shop/CheckoutRepository.h"
#include "shop/ShopService.h"

using namespace std;

struct Charges {
    double subtotal = 0, vat = 0, delivery = 0, express = 0, total = 0;
};

struct CheckoutForm {
    string recipientName, phone, district, address;
    string deliveryType;
    string paymentMethod;
};

struct PayForm {
    string method;
    string wallet, otp, pin;
    string cardNumber, expiry, cvv, cardName;
};

struct CheckoutResult {
    bool ok = false;
    string field;
    string message;
    long long orderId = 0;
    string reference;
};

class CheckoutService {
public:
    static constexpr double VAT_RATE = 0.075;
    static constexpr double DHAKA_DELIVERY = 70;
    static constexpr double OUTSIDE_DELIVERY = 130;
    static constexpr double EXPRESS_FEE = 100;
    static const vector<string>& districts();

    static Charges charges(double subtotal, const string& district, const string& deliveryType);
    optional<CustomerInfo> customer(long long customerId);

    CheckoutResult placeOrder(long long customerId, CheckoutForm form);
    CheckoutResult pay(long long customerId, long long orderId, PayForm form);
    CheckoutResult cancel(long long customerId, long long orderId);

    static constexpr int PAY_WITHIN_HOURS = 24;
    int cancelUnpaidOrders();

    vector<LocalOrder> orders(long long customerId);
    optional<LocalOrder> order(long long customerId, long long orderId);

private:
    CheckoutRepository checkout_;
    ShopRepository shop_;
};
