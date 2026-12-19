#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct CustomerInfo {
    long long id = 0;
    string name, phone, district, address;
};

struct LockedPiece {
    long long itemId = 0;
    string status;
    double price = 0;
};

struct NewLocalOrder {
    long long customerId = 0;
    string recipientName, phone, district, address;
    string deliveryType;
    double subtotal = 0, vat = 0, deliveryCharge = 0, expressFee = 0, total = 0;
    int paymentMethodId = 0;
};

struct LocalOrderLine {
    long long itemId = 0;
    string garment, fabric, colorName, colorHex, size, grade;
    double price = 0;
    bool active = true;
    string poNumber, styleNo;
};

struct LocalPayment {
    long long id = 0;
    string method;
    double amount = 0;
    string txnRef, accountHint, status, failureReason;
    string paidAt, createdAt;
};

struct LocalOrder {
    long long id = 0;
    string number;
    long long customerId = 0;
    string recipientName, phone, district, address;
    string orderedAt;
    string deliveryType;
    double subtotal = 0, vat = 0, deliveryCharge = 0, expressFee = 0, total = 0;
    string paymentMethod;
    string status;
    string deliveryStatus;
    string trackingCode, deliveredAt, cancelledAt;
    string courier, dispatchedAt, cancelReason;
    string customerName;
    long long pieces = 0;
    vector<LocalOrderLine> lines;
    vector<LocalPayment> payments;
    string invoiceNo, invoiceDate;
};

class CheckoutRepository {
public:
    optional<CustomerInfo> customer(long long customerId);
    void rememberDelivery(long long customerId, const string& phone, const string& district,
                          const string& address);

    vector<LockedPiece> lockCartPieces(long long cartId);
    void removeFromCart(long long cartId, long long itemId);
    void clearCart(long long cartId);

    int methodId(const string& name);
    long long createOrder(const NewLocalOrder& order);
    void addOrderItem(long long orderId, long long itemId, double price);
    void setPiecesStatus(long long orderId, const string& status);

    vector<LocalOrder> ordersOf(long long customerId);
    vector<LocalOrder> allOrders();
    optional<LocalOrder> findById(long long orderId);
    optional<LocalOrder> findForCustomer(long long customerId, long long orderId);
    optional<LocalOrder> lockOrder(long long orderId);

    long long addPayment(long long orderId, int methodId, double amount, const string& txnRef,
                         const string& accountHint, const string& status, const string& failureReason);
    void setOrderStatus(long long orderId, const string& status);
    void setPaymentMethod(long long orderId, int methodId);
    void cancelOrder(long long orderId);
    vector<long long> unpaidOlderThan(int hours);
    void failPendingPayments(long long orderId, const string& reason);
    void setCancelReason(long long orderId, const string& reason);

    bool trackingTaken(const string& code);
    void dispatch(long long orderId, const string& courier, const string& trackingCode);
    void setDeliveryStatus(long long orderId, const string& status);
    void markDelivered(long long orderId);
    void confirmCashPayment(long long orderId, const string& txnRef);
    void createPaidInvoice(long long orderId, double amount);

    static string numberOf(long long id);
};
