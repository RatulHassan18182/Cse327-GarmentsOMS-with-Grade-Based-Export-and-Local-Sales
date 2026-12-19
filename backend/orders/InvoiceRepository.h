#pragma once
#include <optional>
#include <utility>
#include <string>
#include <vector>

using namespace std;

struct InvoiceLine {
    string size;
    long long pieces = 0;
    double unitPrice = 0;
};

struct ExportPayment {
    long long id = 0;
    double amount = 0;
    string method;
    string bankRef;
    string bankName;
    string fromAccount;
    string receivedOn;
    string note;
    string status;
    string source;
    string recordedBy;
    string decidedBy;
    string decidedAt;
    string rejectReason;
};

struct NewExportPayment {
    long long invoiceId = 0;
    double amount = 0;
    string method, bankRef, bankName, receivedOn, note;
    string status;
    string source;
    long long userId = 0;
    string fromAccount;
};

struct Invoice {
    long long id = 0;
    string invoiceNo;
    string status;
    string currency;
    double amount = 0;
    double paid = 0;
    double pending = 0;
    string issuedOn;
    string dueDate;
    long long poId = 0;
    string poNumber, styleNo, styleName, garment, colorName, colorHex;
    long long buyerId = 0;
    string buyerName, buyerCountry, buyerAddress;
    string shipDate, mode, carrier, trackingNo, destination;
    long long cartons = 0;
    vector<InvoiceLine> lines;
    vector<ExportPayment> payments;
};

class InvoiceRepository {
public:
    vector<Invoice> list(long long buyerId);
    optional<Invoice> findById(long long id);
    optional<Invoice> findByOrder(long long poId);

    vector<InvoiceLine> shippedLines(long long poId);
    long long create(long long shipmentId, const string& currency, double amount,
                     const string& shipDate, int dueDays, long long userId);

    string lockStatus(long long id);
    void addPayment(const NewExportPayment& payment);
    pair<long long, string> lockPayment(long long paymentId);
    void decidePayment(long long paymentId, const string& status, long long userId, const string& reason);
    void markPaid(long long id);

    static string numberOf(long long id);
};
