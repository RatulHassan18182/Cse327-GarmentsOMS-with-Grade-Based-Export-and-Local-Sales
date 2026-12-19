#include "store/StoreService.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "core/Database.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    const double MAX_PRICE = 1000000;
    const double MAX_QUANTITY = 10000000;
    const int MOVES_SHOWN = 100;

    StoreResult problem(const string& field, const string& message) {
        return {false, field, message, 0};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    string amount(double value) {
        char text[40];
        snprintf(text, sizeof text, "%.3f", value);
        string s = text;
        s.erase(s.find_last_not_of('0') + 1);
        if (s.back() == '.') s.pop_back();
        return s;
    }

    double rounded(double value, int places) {
        double scale = pow(10, places);
        return round(value * scale) / scale;
    }

    bool isPhone(const string& text) {
        return all_of(text.begin(), text.end(), [](char c) {
            return isdigit(static_cast<unsigned char>(c)) || c == ' ' || c == '+' || c == '-';
        });
    }
}

const vector<string>& StoreService::categories() {
    static const vector<string> LIST = {"Fabric", "Trim", "Packaging", "Other"};
    return LIST;
}

void StoreService::warnIfLow(const Material& m, double before, double after) {
    if (m.reorderLevel <= 0 || before < m.reorderLevel || after >= m.reorderLevel) return;
    NotificationService().toRole("Store Officer", "LOW_STOCK", "Low stock: " + m.name,
        m.name + " is down to " + amount(after) + " " + m.unit + " (alert below " + amount(m.reorderLevel) + "). Time to buy more.",
        "/store/stock.html#" + to_string(m.id));
}

vector<Material> StoreService::listMaterials() {
    return store_.materials();
}

optional<MaterialWork> StoreService::getMaterial(long long id) {
    auto material = store_.findMaterial(id);
    if (!material) return nullopt;
    return MaterialWork{*material, store_.movesOf(id, MOVES_SHOWN)};
}

StoreResult StoreService::saveMaterial(long long id, MaterialForm form) {
    if (id < 0) return problem("", "Material not found.");
    form.name = trim(form.name);
    form.unit = trim(form.unit);
    if (form.name.size() < 2) return problem("name", "Please enter the material's name.");
    if (form.name.size() > 160) return problem("name", "The name is too long (160 characters max).");
    const auto& list = categories();
    if (find(list.begin(), list.end(), form.category) == list.end()) return problem("category", "Please choose a category.");
    if (form.unit.empty()) return problem("unit", "Please enter the unit, e.g. kg, m or pcs.");
    if (form.unit.size() > 20) return problem("unit", "The unit is too long (20 characters max).");
    if (!(form.unitPrice >= 0) || form.unitPrice > MAX_PRICE) return problem("unitPrice", "Please enter a price from 0 to 10,00,000 taka.");
    if (!(form.reorderLevel >= 0) || form.reorderLevel > MAX_QUANTITY) return problem("reorderLevel", "Please enter a stock alert level of 0 or more.");
    form.unitPrice = rounded(form.unitPrice, 2);
    form.reorderLevel = rounded(form.reorderLevel, 3);

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        optional<Material> old;
        if (id != 0) {
            old = store_.findMaterial(id);
            if (!old) return fail("", "Material not found.");
        }
        if (store_.materialNameTaken(form.name, id)) return fail("name", "There is already a material called \"" + form.name + "\".");

        if (form.supplierId != 0) {
            auto supplier = store_.findSupplier(form.supplierId);
            if (!supplier) return fail("supplierId", "Please choose a supplier from the list.");
            if (!supplier->isActive && !(old && old->supplierId == form.supplierId))
                return fail("supplierId", supplier->name + " is switched off. Choose another supplier.");
        }

        if (id == 0) {
            id = store_.createMaterial(form);
            db.commit();
            return {true, "", form.name + " added. Use Stock in to enter what is in the store.", id};
        }
        store_.updateMaterial(id, form);
        db.commit();
        return {true, "", form.name + " saved.", id};
    } catch (...) {
        db.rollback();
        throw;
    }
}

StoreResult StoreService::moveStock(long long materialId, const string& type, double quantity,
                                    const string& note, long long userId) {
    if (type != "IN" && type != "OUT") return problem("type", "Choose stock in or stock out.");
    quantity = rounded(quantity, 3);
    if (!(quantity > 0)) return problem("quantity", "Enter a quantity above 0.");
    if (quantity > MAX_QUANTITY) return problem("quantity", "That quantity is too large.");
    string why = trim(note);
    if (why.size() < 3) return problem("note", "Write why the stock moved, e.g. \"Opening stock\" or \"Damaged\".");
    if (why.size() > 255) return problem("note", "The note is too long (255 characters max).");

    // Checked and saved in one transaction: the stock row is locked, so two moves can't overdraw it
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto material = store_.findMaterial(materialId);
        if (!material) return fail("", "Material not found.");
        if (!material->isActive) return fail("", material->name + " is switched off. Switch it on to move stock.");

        double onHand = store_.lockStock(materialId);
        if (type == "OUT" && quantity > onHand + 1e-9)
            return fail("quantity", "Only " + amount(onHand) + " " + material->unit + " in stock.");

        store_.addMove(materialId, 0, userId, type, quantity, why);
        db.commit();

        double now = type == "IN" ? onHand + quantity : onHand - quantity;
        warnIfLow(*material, onHand, now);
        string message = (type == "IN" ? "Added " : "Took out ") + amount(quantity) + " " + material->unit + ". " +
                              "Now " + amount(now) + " " + material->unit + " in stock.";
        if (material->reorderLevel > 0 && now < material->reorderLevel) message += " Stock is low.";
        return {true, "", message, materialId};
    } catch (...) {
        db.rollback();
        throw;
    }
}

vector<Supplier> StoreService::listSuppliers() {
    return store_.suppliers();
}

optional<SupplierWork> StoreService::getSupplier(long long id) {
    auto supplier = store_.findSupplier(id);
    if (!supplier) return nullopt;
    return SupplierWork{*supplier, store_.materialsOfSupplier(id)};
}

StoreResult StoreService::saveSupplier(Supplier supplier) {
    supplier.name = trim(supplier.name);
    supplier.contact = trim(supplier.contact);
    supplier.phone = trim(supplier.phone);
    supplier.address = trim(supplier.address);
    if (supplier.name.size() < 2) return problem("name", "Please enter the supplier's name.");
    if (supplier.name.size() > 160) return problem("name", "The name is too long (160 characters max).");
    if (supplier.contact.size() > 120) return problem("contact", "The contact is too long (120 characters max).");
    if (supplier.phone.size() > 30 || !isPhone(supplier.phone))
        return problem("phone", "Use digits, spaces, + and - only (30 characters max).");
    if (supplier.address.size() > 500) return problem("address", "The address is too long (500 characters max).");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        if (supplier.id != 0 && !store_.findSupplier(supplier.id)) {
            db.rollback();
            return problem("", "Supplier not found.");
        }
        if (store_.supplierNameTaken(supplier.name, supplier.id)) {
            db.rollback();
            return problem("name", "There is already a supplier called \"" + supplier.name + "\".");
        }
        bool isNew = supplier.id == 0;
        if (isNew) supplier.id = store_.createSupplier(supplier);
        else store_.updateSupplier(supplier);
        db.commit();
        return {true, "", supplier.name + (isNew ? " added." : " saved."), supplier.id};
    } catch (...) {
        db.rollback();
        throw;
    }
}
