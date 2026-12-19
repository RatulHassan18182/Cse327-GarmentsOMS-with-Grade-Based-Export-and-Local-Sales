#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct Material {
    long long id = 0;
    string name;
    string category;
    string unit;
    double unitPrice = 0;
    long long supplierId = 0;
    string supplierName;
    bool isActive = true;
    double onHand = 0;
    double reorderLevel = 0;
    double onOrder = 0;
};

struct MaterialForm {
    string name, category, unit;
    double unitPrice = 0;
    long long supplierId = 0;
    double reorderLevel = 0;
    bool isActive = true;
};

struct StockMove {
    long long id = 0;
    string type;
    double quantity = 0;
    string note;
    string poNumber;
    string movedAt;
    string movedBy;
};

struct Supplier {
    long long id = 0;
    string name, contact, phone, address;
    bool isActive = true;
    long long materials = 0;
};

class StoreRepository {
public:
    vector<Material> materials();
    optional<Material> findMaterial(long long id);
    vector<Material> materialsOfSupplier(long long supplierId);
    bool materialNameTaken(const string& name, long long exceptId);
    long long createMaterial(const MaterialForm& form);
    void updateMaterial(long long id, const MaterialForm& form);

    vector<StockMove> movesOf(long long materialId, int limit);
    double lockStock(long long materialId);
    void addMove(long long materialId, long long poId, long long userId, const string& type,
                 double quantity, const string& note);

    vector<Supplier> suppliers();
    optional<Supplier> findSupplier(long long id);
    bool supplierNameTaken(const string& name, long long exceptId);
    long long createSupplier(const Supplier& supplier);
    void updateSupplier(const Supplier& supplier);
};
