#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct ExportSize {
    long long poItemId = 0;
    string size;
    long long ordered = 0;
    long long exportPieces = 0;
    long long surplus = 0;
    long long spare = 0;
};

struct Carton {
    long long id = 0;
    string cartonNo;
    long long poItemId = 0;
    string size;
    long long pieces = 0;
    double grossWeight = 0;
};

struct Shipment {
    long long id = 0;
    long long poId = 0;
    string status;
    string mode;
    string carrier, trackingNo, destination;
    string shipDate;
    string deliveredDate;
    string createdBy, shippedBy;
    long long packingListId = 0;
    long long pcsPerCarton = 0;
    double kgPerPiece = 0;
    vector<Carton> cartons;
};

struct ShipmentSummary {
    string status;
    long long cartons = 0;
    long long pieces = 0;
};

class ShipmentRepository {
public:
    vector<ExportSize> exportSizes(long long poId);
    optional<Shipment> findByOrder(long long poId);
    map<long long, ShipmentSummary> summaries();

    optional<Shipment> lockByOrder(long long poId);
    long long createShipment(long long poId, long long userId, const string& destination);
    long long createPackingList(long long shipmentId, long long pcsPerCarton, double kgPerPiece);
    void deletePackingList(long long shipmentId);
    long long addCarton(long long packingListId, const string& cartonNo, double grossWeight);
    void addCartonItem(long long cartonId, long long poItemId, long long pieces);

    void markShipped(long long shipmentId, const string& mode, const string& carrier,
                     const string& trackingNo, const string& destination,
                     const string& shipDate, long long userId);
    long long markExportPiecesShipped(long long poId, long long shipmentId);
    void markDelivered(long long shipmentId, const string& deliveredDate);
};
