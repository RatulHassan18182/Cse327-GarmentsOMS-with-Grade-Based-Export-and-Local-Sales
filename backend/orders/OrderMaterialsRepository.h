#pragma once
#include <string>
#include <vector>

using namespace std;

struct OrderMaterialRow {
    long long poId = 0;
    long long materialId = 0;
    string name, unit, category;
    bool isActive = true;
    double qtyPerPiece = 0;
    double wastagePct = 0;
    long long pieces = 0;
    double onHand = 0;
    double onOrder = 0;
    double issued = 0;
};

struct BomLine {
    long long materialId = 0;
    double qtyPerPiece = 0;
    double wastagePct = 0;
};

class OrderMaterialsRepository {
public:
    vector<OrderMaterialRow> rows(long long poId);
    vector<OrderMaterialRow> issuedOffList(long long poId);

    long long styleIdOf(long long poId);
    long long bomIdOf(long long styleId);
    long long createBom(long long styleId);
    void replaceLines(long long bomId, const vector<BomLine>& lines);
};
