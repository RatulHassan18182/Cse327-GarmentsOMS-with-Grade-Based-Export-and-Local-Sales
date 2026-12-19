#include "orders/InvoiceService.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <random>

#include "core/Database.h"
#include "notifications/NotificationService.h"
#include "orders/Pricing.h"

using namespace std;

namespace {
    const double PAISA = 0.005;   // half a paisa: rounding tolerance for money

    InvoiceResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    string todayText() {
        time_t now = time(nullptr);
        tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char text[16];
        strftime(text, sizeof text, "%Y-%m-%d", &local);
        return text;
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    double money(double value) { return round(value * 100) / 100; }

    string amountText(double value) {
        char text[40];
        snprintf(text, sizeof text, "%.2f", value);
        string s = text;
        auto dot = s.find('.');
        for (long i = static_cast<long>(dot) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
        return s;
    }
}

string InvoiceService::issueForShipment(long long poId, long long shipmentId, const string& shipDate,
                                             long long userId) {
    double amount = 0;
    for (const InvoiceLine& line : invoices_.shippedLines(poId)) amount += line.pieces * line.unitPrice;
    long long id = invoices_.create(shipmentId, "BDT", money(amount), shipDate, DUE_DAYS, userId);
    return InvoiceRepository::numberOf(id);
}

vector<Invoice> InvoiceService::listInvoices(long long buyerId) {
    return invoices_.list(buyerId);
}

optional<Invoice> InvoiceService::getInvoice(long long id) {
    return invoices_.findById(id);
}

optional<Invoice> InvoiceService::invoiceOfOrder(long long poId) {
    return invoices_.findByOrder(poId);
}

bool InvoiceService::isOverdue(const Invoice& invoice) {
    return invoice.status == "Issued" && invoice.amount - invoice.paid > PAISA &&
           !invoice.dueDate.empty() && Pricing::daysUntil(invoice.dueDate) < 0;
}

InvoiceResult InvoiceService::recordPayment(long long invoiceId, PaymentForm form, long long userId) {
    form.amount = money(form.amount);
    form.bankRef = trim(form.bankRef);
    form.note = trim(form.note);
    if (!(form.amount > 0)) return problem("amount", "Enter the amount received.");
    if (form.method != "TT" && form.method != "LC") return problem("method", "Choose TT (bank transfer) or LC.");
    if (form.bankRef.size() < 3 || form.bankRef.size() > 100) return problem("bankRef", "Enter the bank's reference for this payment.");
    if (form.note.size() > 255) return problem("note", "The note is too long (255 characters max).");
    if (form.receivedOn.size() != 10 || Pricing::daysUntil(form.receivedOn) == -100000)
        return problem("receivedOn", "Please pick a valid date.");
    if (Pricing::daysUntil(form.receivedOn) > 0) return problem("receivedOn", "The date can't be in the future.");

    // One transaction with the invoice locked: two people can't overpay it together
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        string status = invoices_.lockStatus(invoiceId);
        if (status.empty()) return fail("", "Invoice not found.");
        if (status == "Paid") return fail("", "This invoice is already paid in full.");
        if (status != "Issued") return fail("", "Payments can only be recorded on an issued invoice.");
        auto invoice = invoices_.findById(invoiceId);
        if (form.receivedOn < invoice->issuedOn) return fail("receivedOn", "The date can't be before the invoice date.");

        double open = money(invoice->amount - invoice->paid - invoice->pending);
        if (form.amount > open + PAISA)
            return fail("amount", "That is more than the " + string(invoice->pending > 0 ? "unclaimed " : "") +
                                  "balance of " + invoice->currency + " " + amountText(open) +
                                  (invoice->pending > 0 ? " (a buyer payment is waiting for confirmation)." : "."));

        invoices_.addPayment({invoiceId, form.amount, form.method, form.bankRef, "", form.receivedOn, form.note,
                              "Confirmed", "Merchandiser", userId});
        double left = money(invoice->amount - invoice->paid - form.amount);
        if (left <= PAISA) invoices_.markPaid(invoiceId);
        db.commit();

        NotificationService().toBuyer(invoice->buyerId, "PAYMENT", "Payment received",
            "We received " + invoice->currency + " " + amountText(form.amount) + " for invoice " + invoice->invoiceNo +
            (left <= PAISA ? ". The invoice is paid in full." : ". Still to pay: " + invoice->currency + " " + amountText(left) + "."),
            "/buyer/orders.html#" + to_string(invoice->poId), invoice->poId);

        string message = invoice->currency + " " + amountText(form.amount) + " recorded on " + invoice->invoiceNo + ".";
        message += left <= PAISA ? " The invoice is paid in full." : " Balance: " + invoice->currency + " " + amountText(left) + ".";
        return {true, "", message, ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}

InvoiceResult InvoiceService::submitBuyerPayment(long long buyerId, long long userId, long long invoiceId,
                                                 BuyerPaymentForm form) {
    form.amount = money(form.amount);
    form.bankName = trim(form.bankName);
    form.lcNumber = trim(form.lcNumber);
    string digits;
    for (char c : form.fromAccount) {
        if (isdigit(static_cast<unsigned char>(c))) digits += c;
        else if (c != ' ' && c != '-') return problem("fromAccount", "An account number has only digits.");
    }
    if (!(form.amount > 0)) return problem("amount", "Enter how much you are paying.");
    if (form.method != "TT" && form.method != "LC") return problem("method", "Choose bank transfer (TT) or letter of credit (LC).");
    if (form.bankName.size() < 2 || form.bankName.size() > 120) return problem("bankName", "Enter the name of your bank.");
    if (form.method == "LC" && (form.lcNumber.size() < 3 || form.lcNumber.size() > 60))
        return problem("lcNumber", "Enter the LC number from your bank.");
    if (digits.size() < 8 || digits.size() > 20) return problem("fromAccount", "Enter your account number (8 to 20 digits).");
    // Only the last 4 digits are kept, like on a bank statement
    string masked = "•••• " + digits.substr(digits.size() - 4);

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        string status = invoices_.lockStatus(invoiceId);
        auto invoice = status.empty() ? nullopt : invoices_.findById(invoiceId);
        if (!invoice || invoice->buyerId != buyerId) return fail("", "Invoice not found.");
        if (status == "Paid") return fail("", "This invoice is already paid in full.");
        if (status != "Issued") return fail("", "This invoice can't be paid.");

        double open = money(invoice->amount - invoice->paid - invoice->pending);
        if (open <= PAISA) return fail("amount", "Your earlier payment covers the rest. We will confirm it when it arrives.");
        if (form.amount > open + PAISA)
            return fail("amount", "You can pay up to " + invoice->currency + " " + amountText(open) + " on this invoice.");

        string today = todayText();
        string reference;
        if (form.method == "TT") {
            static mt19937 random{random_device{}()};
            char digits[8];
            snprintf(digits, sizeof digits, "%06u", static_cast<unsigned>(random() % 1000000));
            reference = "TT-" + today.substr(0, 4) + today.substr(5, 2) + today.substr(8, 2) + "-" + digits;
        } else {
            bool hasPrefix = form.lcNumber.size() >= 2 && toupper(static_cast<unsigned char>(form.lcNumber[0])) == 'L' &&
                             toupper(static_cast<unsigned char>(form.lcNumber[1])) == 'C';
            reference = hasPrefix ? form.lcNumber : "LC " + form.lcNumber;
        }

        invoices_.addPayment({invoiceId, form.amount, form.method, reference, form.bankName, today,
                              "Sent from the buyer portal (simulated)", "Pending", "Buyer", userId, masked});
        db.commit();

        NotificationService().toRole("Merchandiser", "PAYMENT", "Buyer payment to confirm",
            invoice->buyerName + " sent " + invoice->currency + " " + amountText(form.amount) + " for " + invoice->invoiceNo +
            " from account " + masked + " (ref " + reference + "). Check the bank, then confirm it.", "/merchandiser/invoices.html#" + to_string(invoiceId),
            invoice->poId);
        return {true, "", invoice->currency + " " + amountText(form.amount) + " sent for " + invoice->invoiceNo +
                          ". We will confirm it when it reaches our bank.", reference};
    } catch (...) {
        db.rollback();
        throw;
    }
}

InvoiceResult InvoiceService::confirmPayment(long long paymentId, long long userId) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& message) {
            db.rollback();
            return problem("", message);
        };

        auto [invoiceId, status] = invoices_.lockPayment(paymentId);
        if (invoiceId == 0) return fail("Payment not found.");
        if (status != "Pending") return fail("This payment was already " + string(status == "Confirmed" ? "confirmed." : "rejected."));
        invoices_.lockStatus(invoiceId);
        auto invoice = invoices_.findById(invoiceId);
        double amount = 0;
        for (const ExportPayment& p : invoice->payments) if (p.id == paymentId) amount = p.amount;

        invoices_.decidePayment(paymentId, "Confirmed", userId, "");
        double left = money(invoice->amount - invoice->paid - amount);
        if (left <= PAISA) invoices_.markPaid(invoiceId);
        db.commit();

        NotificationService().toBuyer(invoice->buyerId, "PAYMENT", "Payment confirmed",
            "Your payment of " + invoice->currency + " " + amountText(amount) + " for " + invoice->invoiceNo + " reached our bank" +
            (left <= PAISA ? ". The invoice is paid in full." : ". Still to pay: " + invoice->currency + " " + amountText(left) + "."),
            "/buyer/orders.html#" + to_string(invoice->poId), invoice->poId);

        string message = invoice->currency + " " + amountText(amount) + " from " + invoice->buyerName + " confirmed.";
        message += left <= PAISA ? " " + invoice->invoiceNo + " is paid in full." : " Balance: " + invoice->currency + " " + amountText(left) + ".";
        return {true, "", message, ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}

InvoiceResult InvoiceService::rejectPayment(long long paymentId, long long userId, const string& reason) {
    string why = trim(reason);
    if (why.size() < 3) return problem("reason", "Tell the buyer why, e.g. \"Not received at our bank\".");
    if (why.size() > 255) return problem("reason", "The reason is too long (255 characters max).");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto [invoiceId, status] = invoices_.lockPayment(paymentId);
        if (invoiceId == 0 || status != "Pending") {
            db.rollback();
            return problem("", invoiceId == 0 ? "Payment not found." : "Only a payment waiting for confirmation can be rejected.");
        }
        invoices_.decidePayment(paymentId, "Rejected", userId, why);
        db.commit();

        auto invoice = invoices_.findById(invoiceId);
        if (invoice)
            NotificationService().toBuyer(invoice->buyerId, "PAYMENT", "Payment not received",
                "We could not confirm your payment for " + invoice->invoiceNo + ": " + why + ". Please check with your bank or pay again.",
                "/buyer/orders.html#" + to_string(invoice->poId), invoice->poId);
        return {true, "", "Payment rejected. The buyer sees your reason.", ""};
    } catch (...) {
        db.rollback();
        throw;
    }
}
