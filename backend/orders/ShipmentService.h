#pragma once
#include <optional>
#include <string>
#include <vector>

#include "orders/InvoiceService.h"
#include "orders/PurchaseOrderRepository.h"
#include "orders/ShipmentRepository.h"

using namespace std;

struct ShippingOrder {
    OrderSummary order;
    optional<ShipmentSummary> shipment;
};

struct ShippingWork {
    OrderSummary order;
    vector<ExportSize> sizes;
    optional<Shipment> shipment;
    bool canPack = false;
    bool canShip = false;
    bool canDeliver = false;
};

struct ShipForm {
    string mode;
    string carrier;
    string trackingNo;
    string destination;
    string shipDate;
};

struct ShippingResult {
    bool ok = false;
    string field;
    string message;
};

class ShipmentService {
public:
    static constexpr double EMPTY_CARTON_KG = 0.8;

    vector<ShippingOrder> listOrders();
    optional<ShippingWork> getWork(long long poId);
    optional<Shipment> shipmentOf(long long poId);

    ShippingResult pack(long long poId, long long pcsPerCarton, double kgPerPiece, long long userId);
    ShippingResult ship(long long poId, ShipForm form, long long userId);
    ShippingResult deliver(long long poId, const string& deliveredDate, long long userId);

private:
    ShipmentRepository shipments_;
    PurchaseOrderRepository orders_;
    InvoiceService invoices_;
};
