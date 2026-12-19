#include "factory_singleton/RoleDashboard.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "grading/InspectionService.h"
#include "merchandiser/MerchandiserService.h"
#include "notifications/NotificationService.h"
#include "orders/InvoiceService.h"
#include "orders/OrderMaterialsService.h"
#include "orders/Pricing.h"
#include "orders/ShipmentService.h"
#include "production/ProductionService.h"
#include "shop/FulfilmentService.h"
#include "store/PurchaseService.h"
#include "store/StoreService.h"

#include "dashboard/DashboardHelpers.h"

using namespace std;
using namespace DashboardHelpers;

Dashboard MerchandiserDashboard::build() {
    MerchandiserService merch;
    Dashboard d;
    d.role = "Merchandiser";

    auto inquiries = merch.listInquiries("Open");

    map<long long, Sample> latest;
    for (const Sample& s : merch.listSamples())
        if (!latest.count(s.poId) || s.id > latest[s.poId].id) latest[s.poId] = s;
    vector<Sample> answered;
    for (const auto& [poId, s] : latest)
        if (s.orderStatus == "Sampling" && (s.status == "Approved" || s.status == "Rejected")) answered.push_back(s);

    vector<OrderSummary> graded;
    for (const QcOrder& q : InspectionService().listOrders())
        if (q.order.status == "In Production" && q.order.toMake() > 0 && q.graded >= q.order.toMake()) graded.push_back(q.order);

    long long toPack = 0, toShip = 0;
    for (const ShippingOrder& s : ShipmentService().listOrders()) {
        if (s.order.status != "Inspected") continue;
        if (s.shipment && s.shipment->cartons > 0) toShip++; else toPack++;
    }

    vector<Invoice> invoices = InvoiceService().listInvoices(0);
    double owed = 0;
    long long toConfirm = 0;
    vector<Invoice> overdue;
    for (const Invoice& v : invoices) {
        if (v.status == "Issued") owed += max(0.0, v.amount - v.paid);
        if (v.pending > 0.005) toConfirm++;
        if (InvoiceService::isOverdue(v)) overdue.push_back(v);
    }

    d.todo = {
        {"New inquiries to price", num(inquiries.size()), "send the buyer a quotation", "inquiries.html", false},
        {"Samples the buyer answered", num(answered.size()), "move on or make a new sample", "samples.html", !answered.empty()},
        {"Fully graded by QC", num(graded.size()), "mark them quality checked", "orders.html", !graded.empty()},
        {"To pack / to ship", num(toPack) + " / " + num(toShip), "quality-checked orders", "shipments.html", toPack + toShip > 0},
        {"Buyer payments to confirm", num(toConfirm), "check the bank, then confirm", "invoices.html", toConfirm > 0},
    };

    vector<OrderSummary> allOrders = merch.listOrders("");
    map<string, long long> perStep;
    for (const OrderSummary& o : allOrders) perStep[o.status]++;
    DashChart steps;
    steps.title = "Orders by step";
    steps.note = "every export order";
    steps.type = "bars";
    steps.palette = "single";
    steps.unit = "orders";
    steps.link = "orders.html";
    steps.emptyText = "No orders yet.";
    DashSeries stepCounts{"Orders", {}};
    for (const auto& [status, label] : vector<pair<string, string>>{
             {"Confirmed", "Confirmed"}, {"Sampling", "Sampling"}, {"In Production", "In production"},
             {"Inspected", "Quality checked"}, {"Shipped", "Shipped"}, {"Closed", "Delivered"}, {"Cancelled", "Cancelled"}}) {
        steps.labels.push_back(label);
        stepCounts.values.push_back(static_cast<double>(perStep[status]));
    }
    steps.series.push_back(stepCounts);
    d.charts.push_back(steps);

    DashChart newInquiries = dailyChart(repo_.lastDays(CHART_DAYS), repo_.inquiriesPerDay(CHART_DAYS), {{"all", "Inquiries"}});
    newInquiries.title = "New inquiries";
    newInquiries.note = "per day, last 14 days";
    newInquiries.palette = "single";
    newInquiries.unit = "inquiries";
    newInquiries.link = "inquiries.html";
    newInquiries.emptyText = "No inquiries in the last 14 days.";
    d.charts.push_back(newInquiries);

    double paidTotal = 0, overdueTotal = 0;
    for (const Invoice& v : invoices) {
        if (v.status == "Void") continue;
        paidTotal += v.paid;
        if (InvoiceService::isOverdue(v)) overdueTotal += max(0.0, v.amount - v.paid);
    }
    DashChart moneyChart;
    moneyChart.title = "Invoice money";
    moneyChart.note = "all export invoices, in taka";
    moneyChart.type = "donut";
    moneyChart.palette = "money";
    moneyChart.unit = "৳";
    moneyChart.link = "invoices.html";
    moneyChart.emptyText = "No invoices yet.";
    moneyChart.labels = {"Paid", "Due later", "Overdue"};
    moneyChart.series.push_back({"Taka", {paidTotal, max(0.0, owed - overdueTotal), overdueTotal}});
    d.charts.push_back(moneyChart);

    DashSection waiting{"Waiting for you", "", {}, {}, "Nothing is waiting for you right now."};
    for (const Sample& s : answered)
        waiting.items.push_back({s.poNumber + " · " + s.styleName, s.buyerName + (s.status == "Approved"
            ? " approved the " + s.type + ": move the order to production." : " rejected the " + s.type + ": make a new sample."),
            s.status, "samples.html#" + num(s.id), s.status == "Rejected"});
    for (const OrderSummary& o : graded)
        waiting.items.push_back({orderTitle(o), "All " + num(o.toMake()) + " pieces are graded: mark it quality checked.",
                                 "QC done", "orders.html#" + num(o.id), false});
    for (const InquirySummary& i : inquiries)
        waiting.items.push_back({"Inquiry #" + num(i.id) + " · " + i.styleName,
                                 i.buyerName + " · " + num(i.quantity) + " pcs · sent " + shortDate(i.createdAt),
                                 "To price", "inquiries.html#" + num(i.id), false});
    if (waiting.items.size() > LIST_MAX) waiting.items.resize(LIST_MAX);
    d.sections.push_back(waiting);

    DashSection orders{"Orders", "orders.html", {}, {}, "No order is late or due in the next 7 days."};
    vector<pair<int, OrderSummary>> dated;
    for (const OrderSummary& o : allOrders) {
        if (!isOpenOrder(o.status) || o.deliveryDate.empty()) continue;
        int days = Pricing::daysUntil(o.deliveryDate);
        if (days != -100000 && days <= DUE_SOON_DAYS) dated.push_back({days, o});
    }
    orders.title = "Due soon or late";
    sort(dated.begin(), dated.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [days, o] : dated) {
        if (orders.items.size() >= LIST_MAX) break;
        orders.items.push_back({orderTitle(o), o.buyerName + " · " + o.status + " · due " + shortDate(o.deliveryDate),
                                days < 0 ? "Late" : "Due " + dueText(days), "orders.html#" + num(o.id), days < 0});
    }
    d.sections.push_back(orders);

    DashSection money{"Money from buyers", "invoices.html", {}, {}, "No invoice is overdue."};
    money.numbers = {{"Still owed", taka(owed), "", "", false},
                     {"Overdue invoices", num(overdue.size()), "", "", !overdue.empty()}};
    for (const Invoice& v : overdue) {
        if (money.items.size() >= LIST_MAX) break;
        int days = Pricing::daysUntil(v.dueDate);
        money.items.push_back({v.invoiceNo + " · " + v.buyerName, taka(v.amount - v.paid) + " still to pay · was due " +
                               shortDate(v.dueDate), dueText(days), "invoices.html#" + num(v.id), true});
    }
    d.sections.push_back(money);

    DashSection quotes{"Prices running out", "inquiries.html", {}, {},
                       "No quotation runs out in the next " + num(QUOTE_WARN_HOURS) + " hours."};
    for (const EndingQuote& q : repo_.quotesEndingWithin(QUOTE_WARN_HOURS)) {
        if (quotes.items.size() >= LIST_MAX) break;
        long long h = q.minutesLeft / 60, m = q.minutesLeft % 60;
        quotes.items.push_back({"Inquiry #" + num(q.inquiryId) + " · " + q.styleName,
                                q.buyerName + " hasn't answered yet · runs out at " + time12(q.validUntil.substr(11)),
                                (h > 0 ? num(h) + " h " : "") + num(m) + " min left", "inquiries.html#" + num(q.inquiryId), h < 2});
    }
    d.sections.push_back(quotes);
    return d;
}
