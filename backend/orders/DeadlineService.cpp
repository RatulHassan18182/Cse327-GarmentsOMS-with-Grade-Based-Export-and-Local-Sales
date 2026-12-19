#include "orders/DeadlineService.h"

#include <string>

#include "notifications/NotificationService.h"
#include "orders/InvoiceService.h"
#include "orders/Pricing.h"
#include "orders/PurchaseOrderRepository.h"
#include "production/ProductionService.h"

using namespace std;

int DeadlineService::sendAlerts() {
    NotificationService notify;
    int sent = 0;

    for (const ProductionOrder& p : ProductionService().listOrders()) {
        if (p.order.status != "In Production" || !p.plan) continue;
        if (p.totals.finishing >= p.order.toMake() || Pricing::daysUntil(p.plan->deadline) >= 0) continue;
        string title = "Production deadline missed: " + p.order.poNumber + " (" + NotificationService::niceDate(p.plan->deadline) + ")";
        if (!notify.firstTime(title, p.order.id)) continue;
        string message = p.order.poNumber + " (" + p.order.styleName + ") on " + p.plan->lineName + " should have been finished on " +
            NotificationService::niceDate(p.plan->deadline) + ": " + to_string(p.totals.finishing) + " of " +
            to_string(p.order.toMake()) + " pieces are finished. Change the plan or speed it up.";
        string link = "/production/orders.html#" + to_string(p.order.id);
        notify.toRole("Production Manager", "DEADLINE_MISSED", title, message, link, p.order.id);
        notify.toRole("Merchandiser", "DEADLINE_MISSED", title, message, "/merchandiser/orders.html#" + to_string(p.order.id), p.order.id);
        sent++;
    }

    for (const OrderSummary& o : PurchaseOrderRepository().listAll("")) {
        bool open = o.status == "Confirmed" || o.status == "Sampling" || o.status == "In Production" || o.status == "Inspected";
        if (!open || o.deliveryDate.empty() || Pricing::daysUntil(o.deliveryDate) >= 0) continue;
        string title = "Delivery date missed: " + o.poNumber + " (" + NotificationService::niceDate(o.deliveryDate) + ")";
        if (!notify.firstTime(title, o.id)) continue;
        notify.toRole("Merchandiser", "DEADLINE_MISSED", title,
            o.poNumber + " (" + o.styleName + ") for " + o.buyerName + " should have been delivered by " +
            NotificationService::niceDate(o.deliveryDate) + " but is still at \"" + o.status +
            "\". Agree a new date with the buyer and change it on the order.",
            "/merchandiser/orders.html#" + to_string(o.id), o.id);
        sent++;
    }

    for (const Invoice& v : InvoiceService().listInvoices(0)) {
        if (!InvoiceService::isOverdue(v)) continue;
        string title = "Invoice overdue: " + v.invoiceNo;
        if (!notify.firstTime(title, v.poId)) continue;
        notify.toRole("Merchandiser", "INVOICE", title,
            v.invoiceNo + " for " + v.buyerName + " was due on " + NotificationService::niceDate(v.dueDate) +
            " and isn't fully paid. Remind the buyer.", "/merchandiser/invoices.html#" + to_string(v.id), v.poId);
        sent++;
    }
    return sent;
}
