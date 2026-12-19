#pragma once
#include <nlohmann/json.hpp>

#include "orders/OrderMaterialsService.h"

using namespace std;

inline nlohmann::json orderMaterialToJson(const OrderMaterial& m) {
    const OrderMaterialRow& r = m.row;
    return {{"materialId", r.materialId}, {"name", r.name}, {"unit", r.unit}, {"category", r.category},
            {"isActive", r.isActive}, {"qtyPerPiece", r.qtyPerPiece}, {"wastagePct", r.wastagePct},
            {"pieces", r.pieces}, {"onHand", r.onHand}, {"onOrder", r.onOrder}, {"issued", r.issued},
            {"needed", m.needed}, {"remaining", m.remaining}};
}

inline nlohmann::json materialStatusToJson(const MaterialStatus& s) {
    return {{"lines", s.lines}, {"issuedLines", s.issuedLines}, {"complete", s.complete}};
}
