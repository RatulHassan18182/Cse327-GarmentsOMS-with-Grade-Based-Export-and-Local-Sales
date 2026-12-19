#pragma once
#include <optional>
#include <string>
#include <vector>

#include "orders/InvoiceRepository.h"

using namespace std;

struct PaymentForm {
    double amount = 0;
    string method;
    string bankRef;
    string receivedOn;
    string note;
};

struct BuyerPaymentForm {
    double amount = 0;
    string method;
    string bankName;
    string lcNumber;
    string fromAccount;
};

struct FactoryAccount {
    string accountName = "GarmentsOMS BD Ltd.";
    string bankName    = "Demo Bank Bangladesh Ltd. (Gulshan branch, Dhaka)";
    string accountNo   = "1021 0045 7788 3301";
    string swift       = "DEMOBDDH";
    string routingNo   = "095 261 724";
};

struct InvoiceResult {
    bool ok = false;
    string field;
    string message;
    string reference;
};

class InvoiceService {
public:
    static constexpr int DUE_DAYS = 30;
    static FactoryAccount factoryAccount() { return {}; }

    string issueForShipment(long long poId, long long shipmentId, const string& shipDate, long long userId);

    vector<Invoice> listInvoices(long long buyerId);
    optional<Invoice> getInvoice(long long id);
    optional<Invoice> invoiceOfOrder(long long poId);
    InvoiceResult recordPayment(long long invoiceId, PaymentForm form, long long userId);
    InvoiceResult submitBuyerPayment(long long buyerId, long long userId, long long invoiceId, BuyerPaymentForm form);
    InvoiceResult confirmPayment(long long paymentId, long long userId);
    InvoiceResult rejectPayment(long long paymentId, long long userId, const string& reason);

    static bool isOverdue(const Invoice& invoice);

private:
    InvoiceRepository invoices_;
};
