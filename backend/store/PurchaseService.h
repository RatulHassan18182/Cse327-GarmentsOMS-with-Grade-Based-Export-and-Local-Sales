#pragma once
#include <optional>
#include <string>
#include <vector>

#include "orders/PurchaseOrderRepository.h"
#include "store/PurchaseRepository.h"
#include "store/StoreRepository.h"
#include "store/StoreService.h"

using namespace std;

class PurchaseService {
public:
    vector<Purchase> listPurchases();
    optional<Purchase> getPurchase(long long id);
    StoreResult createPurchase(NewPurchase purchase);
    StoreResult receivePurchase(long long id, const string& receivedDate, long long userId);
    StoreResult cancelPurchase(long long id);

private:
    PurchaseRepository purchases_;
    StoreRepository store_;
    PurchaseOrderRepository orders_;
};
