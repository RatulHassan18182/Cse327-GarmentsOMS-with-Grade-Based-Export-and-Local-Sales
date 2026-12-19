#include "orders/OrderDesignService.h"

using namespace std;

namespace {
    bool isStaff(const string& role) {
        return role == "Merchandiser" || role == "Production Manager" || role == "QC Inspector" ||
               role == "Store Officer" || role == "Admin";
    }
}

optional<OrderDesign> OrderDesignService::forUser(const SessionUser& user, long long poId) {
    optional<OrderSummary> order;
    if (isStaff(user.role)) {
        order = orders_.findById(poId);
    } else if (user.role == "Buyer") {
        auto buyer = buyers_.findByUserId(user.id);
        if (buyer) order = orders_.findForBuyer(buyer->buyerId, poId);
    }
    if (!order || order->inquiryId == 0) return nullopt;

    auto inquiry = inquiries_.findById(order->inquiryId);
    if (!inquiry) return nullopt;
    OrderDesign design;
    design.printMethod = inquiry->printMethod;
    design.prints = inquiries_.printsOf(order->inquiryId);
    design.designFile = inquiries_.designFileOf(order->inquiryId);
    return design;
}
