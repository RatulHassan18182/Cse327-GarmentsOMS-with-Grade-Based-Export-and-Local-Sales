#ifndef PAYMENTFACADE_H
#define PAYMENTFACADE_H

#include <optional>
#include <string>

#include "core/Database.h"
#include "facade/Billing.h"
#include "facade/PaymentNotifier.h"
#include "facade/PaymentRecord.h"
#include "facade/ShopOrder.h"
#include "facade/ShopStock.h"
#include "shop/CheckoutService.h"

using namespace std;

// Facade
class PaymentFacade
{
private:
    ShopOrder order;
    PaymentRecord payment;
    ShopStock stock;
    Billing billing;
    PaymentNotifier notifier;

    CheckoutResult stop(const string& field, const string& message)
    {
        Database::instance().rollback();
        return {false, field, message, 0, ""};
    }

public:
    CheckoutResult payOrder(long long customerId, long long orderId, const string& method,
                            const string& accountHint, const string& failure, char referencePrefix)
    {
        // one transaction, so an order can never be paid twice (e.g. a double click)
        Database& db = Database::instance();
        db.beginTransaction();
        try
        {
            optional<LocalOrder> found = order.lock(orderId);
            if (!found || found->customerId != customerId) return stop("", "Order not found.");
            if (found->status == "Paid" || found->status == "Completed") return stop("", "This order is already paid.");
            if (found->status != "Pending") return stop("", "This order was cancelled.");
            if (found->paymentMethod == "COD") return stop("", "This order is cash on delivery: you pay when it arrives.");

            if (!failure.empty())
            {
                payment.saveFailed(orderId, method, found->total, accountHint, failure);
                db.commit();
                return {false, "declined", failure, 0, ""};
            }

            string reference = payment.saveSuccess(orderId, method, found->total, accountHint, referencePrefix);
            order.markPaid(orderId);
            stock.markSold(orderId);
            billing.createInvoice(orderId, found->total);
            db.commit();

            notifier.tellStoreOfficer(*found, method);
            notifier.tellCustomer(*found, method, reference);
            return {true, "", "Payment received. " + found->number + " is paid and will be packed for delivery.", orderId, reference};
        }
        catch (...)
        {
            db.rollback();
            throw;
        }
    }
};

#endif
