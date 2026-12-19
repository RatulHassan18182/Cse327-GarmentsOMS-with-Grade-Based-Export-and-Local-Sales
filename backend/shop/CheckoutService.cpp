#include "shop/CheckoutService.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "core/Database.h"
#include "facade/PaymentFacade.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    CheckoutResult problem(const string& field, const string& message) {
        return {false, field, message, 0, ""};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    double money(double value) { return round(value * 100) / 100; }

    string digitsOnly(const string& text) {
        string out;
        for (char c : text) if (isdigit(static_cast<unsigned char>(c))) out += c;
        return out;
    }

    bool allDigits(const string& text, size_t length) {
        return text.size() == length && all_of(text.begin(), text.end(), [](char c) { return isdigit(static_cast<unsigned char>(c)); });
    }

    bool isMobile(const string& number) {
        return allDigits(number, 11) && number[0] == '0' && number[1] == '1' && number[2] >= '3';
    }

    // The check digit every real card number passes (Luhn)
    bool luhnOk(const string& number) {
        int sum = 0;
        bool twice = false;
        for (auto it = number.rbegin(); it != number.rend(); ++it) {
            int d = *it - '0';
            if (twice) { d *= 2; if (d > 9) d -= 9; }
            sum += d;
            twice = !twice;
        }
        return sum % 10 == 0;
    }

    string walletHint(const string& number) { return number.substr(0, 3) + "•••••" + number.substr(8); }
    string cardHint(const string& number) { return "•••• " + number.substr(number.size() - 4); }
}

const vector<string>& CheckoutService::districts() {
    static const vector<string> LIST = {
        "Bagerhat", "Bandarban", "Barguna", "Barishal", "Bhola", "Bogura", "Brahmanbaria", "Chandpur",
        "Chapai Nawabganj", "Chattogram", "Chuadanga", "Cox's Bazar", "Cumilla", "Dhaka", "Dinajpur", "Faridpur",
        "Feni", "Gaibandha", "Gazipur", "Gopalganj", "Habiganj", "Jamalpur", "Jashore", "Jhalokati",
        "Jhenaidah", "Joypurhat", "Khagrachhari", "Khulna", "Kishoreganj", "Kurigram", "Kushtia", "Lakshmipur",
        "Lalmonirhat", "Madaripur", "Magura", "Manikganj", "Meherpur", "Moulvibazar", "Munshiganj", "Mymensingh",
        "Naogaon", "Narail", "Narayanganj", "Narsingdi", "Natore", "Netrokona", "Nilphamari", "Noakhali",
        "Pabna", "Panchagarh", "Patuakhali", "Pirojpur", "Rajbari", "Rajshahi", "Rangamati", "Rangpur",
        "Satkhira", "Shariatpur", "Sherpur", "Sirajganj", "Sunamganj", "Sylhet", "Tangail", "Thakurgaon"};
    return LIST;
}

Charges CheckoutService::charges(double subtotal, const string& district, const string& deliveryType) {
    Charges c;
    c.subtotal = money(subtotal);
    c.vat = money(subtotal * VAT_RATE);
    c.delivery = district == "Dhaka" ? DHAKA_DELIVERY : OUTSIDE_DELIVERY;
    c.express = deliveryType == "Express" ? EXPRESS_FEE : 0;
    c.total = money(c.subtotal + c.vat + c.delivery + c.express);
    return c;
}

optional<CustomerInfo> CheckoutService::customer(long long customerId) {
    return checkout_.customer(customerId);
}

CheckoutResult CheckoutService::placeOrder(long long customerId, CheckoutForm form) {
    form.recipientName = trim(form.recipientName);
    form.phone = digitsOnly(form.phone);
    form.address = trim(form.address);
    if (form.recipientName.size() < 2 || form.recipientName.size() > 120) return problem("recipientName", "Enter the name of the person receiving the parcel.");
    if (!isMobile(form.phone)) return problem("phone", "Enter an 11-digit mobile number, e.g. 01712345678.");
    const auto& list = districts();
    if (find(list.begin(), list.end(), form.district) == list.end()) return problem("district", "Choose your district.");
    if (form.address.size() < 10 || form.address.size() > 500) return problem("address", "Enter the full address: house, road, area.");
    if (form.deliveryType != "Standard" && form.deliveryType != "Express") return problem("deliveryType", "Choose standard or express delivery.");
    int methodId = checkout_.methodId(form.paymentMethod);
    if (methodId == 0) return problem("paymentMethod", "Choose how you will pay.");

    // Lock the cart's pieces and place the order in one transaction
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        long long cartId = shop_.cartIdOf(customerId);
        vector<LockedPiece> pieces = checkout_.lockCartPieces(cartId);
        if (pieces.empty()) {
            db.rollback();
            return problem("", "Your cart is empty.");
        }

        // Pieces someone else bought since they went into the cart leave it; the customer checks the new total
        long long gone = 0;
        for (const LockedPiece& p : pieces)
            if (p.status != "AVAILABLE") { checkout_.removeFromCart(cartId, p.itemId); gone++; }
        if (gone > 0) {
            db.commit();
            return problem("cart", to_string(gone) + (gone == 1 ? " piece was" : " pieces were") +
                                   " just bought by someone else and left your cart. Please check your cart again.");
        }

        double subtotal = 0;
        for (const LockedPiece& p : pieces) subtotal += p.price;
        Charges c = charges(subtotal, form.district, form.deliveryType);

        NewLocalOrder order{customerId, form.recipientName, form.phone, form.district, form.address, form.deliveryType,
                            c.subtotal, c.vat, c.delivery, c.express, c.total, methodId};
        long long orderId = checkout_.createOrder(order);
        for (const LockedPiece& p : pieces) checkout_.addOrderItem(orderId, p.itemId, p.price);
        checkout_.setPiecesStatus(orderId, "RESERVED");
        checkout_.clearCart(cartId);
        checkout_.rememberDelivery(customerId, form.phone, form.district, form.address);
        if (form.paymentMethod == "COD") checkout_.addPayment(orderId, methodId, c.total, "", "", "Pending", "");
        db.commit();

        string number = CheckoutRepository::numberOf(orderId);
        if (form.paymentMethod == "COD")
            NotificationService().toRole("Store Officer", "SHOP_ORDER", "New shop order " + number,
                number + ": " + to_string(pieces.size()) + (pieces.size() == 1 ? " piece" : " pieces") + " to " +
                form.district + ", cash on delivery" + (form.deliveryType == "Express" ? ", EXPRESS" : "") + ". Pack and dispatch it.",
                "/store/shop-orders.html#" + to_string(orderId));
        return {true, "", form.paymentMethod == "COD"
                    ? number + " placed. Pay in cash when it arrives."
                    : number + " placed. Complete the payment to confirm it.", orderId, ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}

CheckoutResult CheckoutService::pay(long long customerId, long long orderId, PayForm form) {
    string hint;
    string failure;
    char refPrefix = 'C';
    if (form.method == "bKash" || form.method == "Nagad") {
        string wallet = digitsOnly(form.wallet);
        if (!isMobile(wallet)) return problem("wallet", "Enter your 11-digit " + form.method + " number.");
        if (!allDigits(form.otp, 6)) return problem("otp", "Enter the 6-digit code sent to your phone.");
        size_t pinLength = form.method == "bKash" ? 5 : 4;
        if (!allDigits(form.pin, pinLength)) return problem("pin", "Enter your " + to_string(pinLength) + "-digit PIN.");
        if (form.pin == string(pinLength, '0')) failure = "Wrong PIN. No money was taken.";
        hint = walletHint(wallet);
        refPrefix = form.method == "bKash" ? 'B' : 'N';
    } else if (form.method == "Card") {
        string number = digitsOnly(form.cardNumber);
        if (number.size() < 13 || number.size() > 19 || !luhnOk(number)) return problem("cardNumber", "That card number isn't valid. Please check it.");
        if (form.expiry.size() != 5 || form.expiry[2] != '/' || !allDigits(form.expiry.substr(0, 2), 2) || !allDigits(form.expiry.substr(3), 2))
            return problem("expiry", "Enter the expiry date as MM/YY.");
        int month = stoi(form.expiry.substr(0, 2)), year = 2000 + stoi(form.expiry.substr(3));
        time_t now = time(nullptr);
        tm today{};
#ifdef _WIN32
        localtime_s(&today, &now);
#else
        localtime_r(&now, &today);
#endif
        if (month < 1 || month > 12) return problem("expiry", "Enter the expiry date as MM/YY.");
        if (year < today.tm_year + 1900 || (year == today.tm_year + 1900 && month < today.tm_mon + 1))
            return problem("expiry", "This card has expired.");
        if (!allDigits(form.cvv, 3)) return problem("cvv", "Enter the 3-digit code on the back of the card.");
        if (trim(form.cardName).size() < 2) return problem("cardName", "Enter the name on the card.");
        if (number == "4000000000000002") failure = "Your bank declined the card. No money was taken.";
        hint = cardHint(number);
    } else {
        return problem("method", "Choose bKash, Nagad or a card.");
    }

    // Facade client: one call does the payment, order, stock, invoice and notifications
    PaymentFacade facade;
    return facade.payOrder(customerId, orderId, form.method, hint, failure, refPrefix);
}

CheckoutResult CheckoutService::cancel(long long customerId, long long orderId) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto order = checkout_.lockOrder(orderId);
        auto fail = [&](const string& message) {
            db.rollback();
            return problem("", message);
        };
        if (!order || order->customerId != customerId) return fail("Order not found.");
        if (order->status == "Cancelled") return fail("This order is already cancelled.");
        if (order->status != "Pending") return fail("A paid order can't be cancelled here. Please contact us.");
        if (order->deliveryStatus != "Pending") return fail("This order is already on its way.");
        checkout_.cancelOrder(orderId);
        checkout_.failPendingPayments(orderId, "Order cancelled");
        db.commit();
        return {true, "", order->number + " cancelled. Its pieces are back in the shop.", orderId, ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}

int CheckoutService::cancelUnpaidOrders() {
    int cancelled = 0;
    for (long long orderId : checkout_.unpaidOlderThan(PAY_WITHIN_HOURS)) {
        optional<LocalOrder> order;
        Database& db = Database::instance();
        db.beginTransaction();
        try {
            order = checkout_.lockOrder(orderId);
            // Checked again under the lock: the customer may have just paid
            if (!order || order->status != "Pending" || order->paymentMethod == "COD" || order->deliveryStatus != "Pending") {
                db.rollback();
                continue;
            }
            checkout_.cancelOrder(orderId);
            checkout_.failPendingPayments(orderId, "Not paid in time");
            checkout_.setCancelReason(orderId, "Not paid within " + to_string(PAY_WITHIN_HOURS) + " hours");
            db.commit();
        } catch (...) {
            db.rollback();
            throw;
        }
        cancelled++;
        NotificationService().toCustomer(order->customerId, "ORDER_STATUS", "Order " + order->number + " cancelled",
            "Your order " + order->number + " was not paid within " + to_string(PAY_WITHIN_HOURS) +
            " hours, so it was cancelled and its pieces went back to the shop. You can order them again if they are still there.",
            "/shop/orders.html#" + to_string(orderId));
    }
    return cancelled;
}

vector<LocalOrder> CheckoutService::orders(long long customerId) {
    return checkout_.ordersOf(customerId);
}

optional<LocalOrder> CheckoutService::order(long long customerId, long long orderId) {
    return checkout_.findForCustomer(customerId, orderId);
}
