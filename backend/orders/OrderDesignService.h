#pragma once
#include <optional>
#include <string>
#include <vector>

#include "auth/SessionRepository.h"
#include "buyer/BuyerRepository.h"
#include "orders/InquiryRepository.h"
#include "orders/PurchaseOrderRepository.h"

using namespace std;

struct OrderDesign {
    string printMethod;
    vector<SavedPrint> prints;
    SavedDesignFile designFile;
};

class OrderDesignService {
public:
    optional<OrderDesign> forUser(const SessionUser& user, long long poId);

private:
    PurchaseOrderRepository orders_;
    InquiryRepository inquiries_;
    BuyerRepository buyers_;
};
