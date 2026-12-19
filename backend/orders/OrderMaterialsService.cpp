#include "orders/OrderMaterialsService.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <cstdio>
#include <set>

#include "core/Database.h"
#include "notifications/NotificationService.h"
#include "store/StoreService.h"

using namespace std;

namespace {
    const size_t MAX_LINES = 40;
    const double MAX_PER_PIECE = 10000;
    const double MAX_WASTAGE = 50;
    const double TINY = 1e-6;

    const set<string> WHOLE_UNITS = {"pcs", "pc", "cone", "cones", "roll", "rolls", "set", "sets",
                                               "box", "boxes", "pair", "pairs", "dozen", "gross"};

    MaterialsResult problem(const string& field, const string& message) {
        return {false, field, message};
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
}

bool OrderMaterialsService::isOpen(const string& orderStatus) {
    return orderStatus == "Confirmed" || orderStatus == "Sampling" || orderStatus == "In Production";
}

OrderMaterial OrderMaterialsService::work(const OrderMaterialRow& row) {
    OrderMaterial m;
    m.row = row;
    double raw = row.qtyPerPiece * row.pieces * (1 + row.wastagePct / 100);
    // Round UP so the floor never runs short: whole units for pieces, else to 3 decimals
    m.needed = WHOLE_UNITS.count(row.unit) ? ceil(raw - TINY) : ceil(raw * 1000 - TINY) / 1000;
    m.remaining = max(0.0, rounded(m.needed - row.issued, 3));
    return m;
}

MaterialStatus OrderMaterialsService::statusOfLines(const vector<OrderMaterial>& lines) {
    MaterialStatus status;
    status.lines = static_cast<int>(lines.size());
    for (const OrderMaterial& m : lines)
        if (m.remaining <= TINY) status.issuedLines++;
    status.complete = status.lines > 0 && status.issuedLines == status.lines;
    return status;
}

vector<OrderSummary> OrderMaterialsService::orders() {
    return orders_.listAll("");
}

optional<OrderSummary> OrderMaterialsService::order(long long poId) {
    return orders_.findById(poId);
}

vector<Material> OrderMaterialsService::catalog() {
    return store_.materials();
}

vector<OrderMaterial> OrderMaterialsService::materialsOf(long long poId) {
    vector<OrderMaterial> list;
    for (const OrderMaterialRow& row : repo_.rows(poId)) list.push_back(work(row));
    return list;
}

vector<OrderMaterialRow> OrderMaterialsService::issuedOffList(long long poId) {
    return repo_.issuedOffList(poId);
}

MaterialStatus OrderMaterialsService::statusOf(long long poId) {
    return statusOfLines(materialsOf(poId));
}

map<long long, MaterialStatus> OrderMaterialsService::statusByOrder() {
    map<long long, vector<OrderMaterial>> byOrder;
    for (const OrderMaterialRow& row : repo_.rows(0)) byOrder[row.poId].push_back(work(row));
    map<long long, MaterialStatus> result;
    for (const auto& [poId, lines] : byOrder) result[poId] = statusOfLines(lines);
    return result;
}

namespace {
    struct Recipe { string find; double perPiece; double wastagePct; };

    vector<Recipe> recipeFor(const string& garment, const string& fabric) {
        bool fleece = fabric == "fleece";
        vector<Recipe> list;
        if (garment == "tshirt")          list = {{fleece ? "fleece" : "single jersey", fleece ? 0.40 : 0.20, 5}, {"rib", 0.02, 5}};
        else if (garment == "polo")       list = {{fleece ? "fleece" : "pique", fleece ? 0.45 : 0.28, 5}, {"rib", 0.03, 5}, {"button", 3, 3}};
        else if (garment == "shirt")      list = {{"poplin", 1.60, 6}, {"button", 10, 3}};
        else if (garment == "hoodie")     list = {{"fleece", 0.55, 6}, {"rib", 0.05, 5}};
        else if (garment == "sweatshirt") list = {{"fleece", 0.45, 6}, {"rib", 0.05, 5}};
        else if (garment == "jacket")     list = {{"twill", 1.80, 6}, {"zipper", 1, 2}};
        else if (garment == "pant")       list = {{"twill", 1.30, 6}, {"button", 1, 3}, {"zipper", 1, 2}};
        else if (garment == "shorts")     list = {{"twill", 0.80, 6}, {"button", 1, 3}, {"zipper", 1, 2}};

        bool heavy = garment == "hoodie" || garment == "sweatshirt" || garment == "jacket" || fleece;
        bool woven = garment == "shirt" || garment == "jacket" || garment == "pant" || garment == "shorts";
        list.push_back({"thread", woven ? 0.06 : 0.04, 3});
        list.push_back({"main woven label", 1, 2});
        list.push_back({"care label", 1, 2});
        list.push_back({"hang tag", 1, 2});
        list.push_back({"polybag", 1, 2});
        list.push_back({"carton", heavy ? 0.05 : 0.025, 0});
        return list;
    }

    string lower(string text) {
        for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        return text;
    }
}

vector<BomLine> OrderMaterialsService::suggestFor(const OrderSummary& order) {
    vector<Material> materials = store_.materials();
    vector<BomLine> lines;
    set<long long> used;
    for (const Recipe& recipe : recipeFor(order.garment, order.fabric)) {
        for (const Material& m : materials) {
            if (!m.isActive || used.count(m.id) || lower(m.name).find(recipe.find) == string::npos) continue;
            lines.push_back({m.id, recipe.perPiece, recipe.wastagePct});
            used.insert(m.id);
            break;
        }
    }
    return lines;
}

MaterialsResult OrderMaterialsService::saveBom(long long poId, vector<BomLine> lines) {
    if (lines.empty()) return problem("lines", "Add at least one material.");
    if (lines.size() > MAX_LINES) return problem("lines", "A bill can have 40 materials at most.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (!isOpen(order->status)) return fail("", "This order is past production; its materials can't change.");

        set<long long> current;
        for (const OrderMaterialRow& row : repo_.rows(poId)) current.insert(row.materialId);

        set<long long> seen;
        for (BomLine& line : lines) {
            auto material = store_.findMaterial(line.materialId);
            if (!material) return fail("lines", "Please choose a material on every line.");
            if (!material->isActive && !current.count(line.materialId))
                return fail("lines", material->name + " is switched off in the store.");
            if (!seen.insert(line.materialId).second) return fail("lines", material->name + " is on two lines. Put it on one.");
            line.qtyPerPiece = rounded(line.qtyPerPiece, 4);
            line.wastagePct = rounded(line.wastagePct, 2);
            if (!(line.qtyPerPiece > 0) || line.qtyPerPiece > MAX_PER_PIECE)
                return fail("lines", "Enter how much of " + material->name + " one piece needs (above 0).");
            if (!(line.wastagePct >= 0) || line.wastagePct > MAX_WASTAGE)
                return fail("lines", "Extra for waste on " + material->name + " must be from 0 to 50%.");
        }

        // A material the store already issued for this order can't leave the bill
        for (const OrderMaterialRow& row : repo_.rows(poId))
            if (row.issued > TINY && !seen.count(row.materialId))
                return fail("lines", row.name + " was already given out for this order (" + amount(row.issued) + " " +
                                     row.unit + "), so it must stay on the list.");

        long long styleId = repo_.styleIdOf(poId);
        if (styleId == 0) return fail("", "This order has no style.");
        long long bomId = repo_.bomIdOf(styleId);
        if (bomId == 0) bomId = repo_.createBom(styleId);
        repo_.replaceLines(bomId, lines);
        db.commit();
        NotificationService().toRole("Store Officer", "MATERIALS", "Materials list for " + order->poNumber,
            "The merchandiser saved the materials for " + order->poNumber + " (" + order->styleName + ", " +
            to_string(order->toMake()) + " pcs to make): " + to_string(lines.size()) + " materials to issue.",
            "/store/issues.html#" + to_string(poId), poId);
        return {true, "", "Materials for " + order->poNumber + " saved: " + to_string(lines.size()) +
                          (lines.size() == 1 ? " material." : " materials.")};
    } catch (...) {
        db.rollback();
        throw;
    }
}

void OrderMaterialsService::materialsReady(const OrderSummary& order) {
    NotificationService().toRole("Production Manager", "MATERIALS", "Materials ready: " + order.poNumber,
        "The store gave out every material for " + order.poNumber + " (" + order.styleName + "). Cutting can start.",
        "/production/orders.html#" + to_string(order.id), order.id);
}

MaterialsResult OrderMaterialsService::issue(long long poId, long long materialId, double quantity, long long userId) {
    quantity = rounded(quantity, 3);
    if (!(quantity > 0)) return problem("quantity", "Enter a quantity above 0.");

    // One transaction with the stock row locked: two officers can't issue the same stock twice
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (!isOpen(order->status)) return fail("", "This order is past production; nothing more can be given out.");

        optional<OrderMaterial> line;
        for (const OrderMaterialRow& row : repo_.rows(poId))
            if (row.materialId == materialId) line = work(row);
        if (!line) return fail("", "That material is not on this order's list.");
        const string& unit = line->row.unit;

        if (WHOLE_UNITS.count(unit) && fabs(quantity - round(quantity)) > TINY)
            return fail("quantity", line->row.name + " is counted in whole " + unit + ".");
        if (line->remaining <= TINY) return fail("quantity", line->row.name + " is already given out in full.");
        if (quantity > line->remaining + TINY)
            return fail("quantity", "Only " + amount(line->remaining) + " " + unit + " of " + line->row.name + " is still needed.");
        double onHand = store_.lockStock(materialId);
        if (quantity > onHand + TINY)
            return fail("quantity", "Only " + amount(onHand) + " " + unit + " of " + line->row.name + " in stock. Buy the rest first.");

        store_.addMove(materialId, poId, userId, "OUT", quantity, "Given to " + order->poNumber);
        bool complete = statusOf(poId).complete;
        db.commit();

        if (auto m = store_.findMaterial(materialId)) StoreService::warnIfLow(*m, onHand, onHand - quantity);
        if (complete) materialsReady(*order);

        string message = "Gave " + amount(quantity) + " " + unit + " of " + line->row.name + " to " + order->poNumber + ".";
        if (complete) message += " All materials are given out: production can start cutting.";
        return {true, "", message};
    } catch (...) {
        db.rollback();
        throw;
    }
}

MaterialsResult OrderMaterialsService::issueAllInStock(long long poId, long long userId) {
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& message) {
            db.rollback();
            return problem("", message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("Order not found.");
        if (!isOpen(order->status)) return fail("This order is past production; nothing more can be given out.");

        int issued = 0;
        struct Moved { long long materialId; double before, after; };
        vector<Moved> moved;
        vector<string> short_;
        for (const OrderMaterialRow& row : repo_.rows(poId)) {
            OrderMaterial line = work(row);
            if (line.remaining <= TINY) continue;
            double onHand = store_.lockStock(row.materialId);
            double give = min(line.remaining, onHand);
            if (WHOLE_UNITS.count(row.unit)) give = floor(give + TINY);
            give = rounded(give, 3);
            if (give > TINY) {
                store_.addMove(row.materialId, poId, userId, "OUT", give, "Given to " + order->poNumber);
                issued++;
                moved.push_back({row.materialId, onHand, onHand - give});
            }
            if (give < line.remaining - TINY) short_.push_back(row.name);
        }
        if (issued == 0)
            return fail(short_.empty() ? "Everything is already given out." : "Nothing could be given out: none of the missing materials is in stock.");
        db.commit();

        for (const Moved& m : moved)
            if (auto material = store_.findMaterial(m.materialId)) StoreService::warnIfLow(*material, m.before, m.after);
        if (short_.empty()) materialsReady(*order);

        string message = "Gave " + to_string(issued) + (issued == 1 ? " material" : " materials") + " to " + order->poNumber + ".";
        if (short_.empty()) {
            message += " All materials are given out: production can start cutting.";
        } else {
            message += " Still short: ";
            for (size_t i = 0; i < short_.size(); i++) message += (i ? ", " : "") + short_[i];
            message += ".";
        }
        return {true, "", message};
    } catch (...) {
        db.rollback();
        throw;
    }
}
