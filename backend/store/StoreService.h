#pragma once
#include <optional>
#include <string>
#include <vector>

#include "store/StoreRepository.h"

using namespace std;

struct MaterialWork {
    Material material;
    vector<StockMove> moves;
};

struct SupplierWork {
    Supplier supplier;
    vector<Material> materials;
};

struct StoreResult {
    bool ok = false;
    string field;
    string message;
    long long id = 0;
};

class StoreService {
public:
    static const vector<string>& categories();
    static void warnIfLow(const Material& material, double before, double after);

    vector<Material> listMaterials();
    optional<MaterialWork> getMaterial(long long id);
    StoreResult saveMaterial(long long id, MaterialForm form);
    StoreResult moveStock(long long materialId, const string& type, double quantity,
                          const string& note, long long userId);

    vector<Supplier> listSuppliers();
    optional<SupplierWork> getSupplier(long long id);
    StoreResult saveSupplier(Supplier supplier);

private:
    StoreRepository store_;
};
