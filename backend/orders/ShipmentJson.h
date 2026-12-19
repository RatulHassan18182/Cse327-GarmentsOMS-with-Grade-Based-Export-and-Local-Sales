#pragma once
#include <nlohmann/json.hpp>

#include "orders/ShipmentRepository.h"

using namespace std;

inline nlohmann::json shipmentToJson(const Shipment& s) {
    nlohmann::json cartons = nlohmann::json::array();
    long long pieces = 0;
    double weight = 0;
    for (const Carton& c : s.cartons) {
        cartons.push_back({{"cartonNo", c.cartonNo}, {"size", c.size}, {"poItemId", c.poItemId},
                           {"pieces", c.pieces}, {"grossWeight", c.grossWeight}});
        pieces += c.pieces;
        weight += c.grossWeight;
    }
    return {{"id", s.id}, {"status", s.status}, {"mode", s.mode}, {"carrier", s.carrier},
            {"trackingNo", s.trackingNo}, {"destination", s.destination}, {"shipDate", s.shipDate},
            {"deliveredDate", s.deliveredDate}, {"createdBy", s.createdBy}, {"shippedBy", s.shippedBy},
            {"pcsPerCarton", s.pcsPerCarton}, {"kgPerPiece", s.kgPerPiece},
            {"cartons", cartons}, {"pieces", pieces}, {"grossWeight", weight}};
}
