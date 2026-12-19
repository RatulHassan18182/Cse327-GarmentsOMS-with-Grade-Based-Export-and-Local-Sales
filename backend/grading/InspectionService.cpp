#include "grading/InspectionService.h"

#include <cmath>
#include <set>
#include <stdexcept>

#include "core/Database.h"
#include "strategy/ExportStrategy.h"
#include "strategy/ProductRouter.h"
#include "strategy/SurplusShopStrategy.h"
#include "notifications/NotificationService.h"
#include "shop/ShopService.h"

using namespace std;

namespace {
    const set<string> QC_STEPS = {"In Production", "Inspected", "Shipped", "Closed"};
    const size_t MAX_DEFECT_LINES = 50;
    const size_t MAX_REMARKS = 255;

    InspectionResult problem(const string& field, const string& message) {
        return {false, field, message, 0};
    }

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }
}

vector<QcOrder> InspectionService::listOrders() {
    map<long long, long long> graded = inspections_.gradedCountsByOrder();
    vector<QcOrder> list;
    for (const OrderSummary& order : orders_.listAll("")) {
        if (!QC_STEPS.count(order.status)) continue;
        list.push_back({order, graded.count(order.id) ? graded[order.id] : 0});
    }
    return list;
}

optional<QcOrderWork> InspectionService::getOrder(long long poId) {
    auto order = orders_.findById(poId);
    if (!order || !QC_STEPS.count(order->status)) return nullopt;

    QcOrderWork work;
    work.order = *order;
    work.sizes = inspections_.sizesOf(poId);
    work.gradeTotals = inspections_.gradeTotals(poId);
    work.inspections = inspections_.inspectionsOf(poId);
    work.grades = inspections_.grades();
    work.defectTypes = inspections_.activeDefectTypes();
    work.finished = production_.finishedCount(poId);
    work.canInspect = order->status == "In Production";
    return work;
}

InspectionResult InspectionService::recordInspection(long long poId, long long inspectorId, const InspectionForm& form) {
    if (form.defects.size() > MAX_DEFECT_LINES) return problem("defects", "Too many defect lines (50 max).");

    // one transaction so the same pieces can't be graded twice
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (order->status != "In Production") return fail("", "Only orders in production can be inspected.");

        map<long long, SizeProgress> sizes;
        for (const SizeProgress& size : inspections_.sizesOf(poId)) sizes[size.poItemId] = size;

        map<long long, long long> batch;
        long long batchTotal = 0;
        for (const BatchSize& line : form.sizes) {
            auto found = sizes.find(line.poItemId);
            if (found == sizes.end() || batch.count(line.poItemId)) return fail("sizes", "Please check the sizes.");
            if (line.quantity < 0) return fail("sizes", "Quantities can't be negative.");
            long long left = found->second.ordered - found->second.graded;
            if (line.quantity > left)
                return fail("sizes", "Size " + found->second.size + " has only " + to_string(left) + " pieces left to inspect.");
            batch[line.poItemId] = line.quantity;
            batchTotal += line.quantity;
        }
        if (batchTotal == 0) return fail("sizes", "Enter how many pieces of each size are in this batch.");

        long long graded = 0;
        for (const auto& [poItemId, size] : sizes) graded += size.graded;
        long long ready = production_.finishedCount(poId) - graded;
        if (ready <= 0) return fail("sizes", "No finished pieces are waiting. Production must record finished pieces first.");
        if (batchTotal > ready)
            return fail("sizes", "Only " + to_string(ready) + " finished pieces are waiting for inspection.");

        map<string, Grade> grades;
        for (const Grade& grade : inspections_.grades()) grades[grade.code] = grade;
        map<long long, DefectType> defectTypes;
        for (const DefectType& type : inspections_.activeDefectTypes()) defectTypes[type.id] = type;

        map<long long, long long> defective;
        for (const DefectLine& line : form.defects) {
            if (!defectTypes.count(line.defectTypeId)) return fail("defects", "Please choose the defect for every line.");
            if (!batch.count(line.poItemId) || batch[line.poItemId] == 0)
                return fail("defects", "A defect line uses a size that is not in this batch.");
            if (line.pieces <= 0) return fail("defects", "Every defect line needs at least 1 piece.");
            if (!grades.count(line.grade) || grades[line.grade].destination != "SURPLUS")
                return fail("defects", "A piece with a defect gets grade A2, B or C.");
            if (trim(line.remarks).size() > MAX_REMARKS) return fail("defects", "A remark is too long (255 characters max).");
            defective[line.poItemId] += line.pieces;
            if (defective[line.poItemId] > batch[line.poItemId])
                return fail("defects", "Size " + sizes[line.poItemId].size + " has more defective pieces than pieces in the batch.");
        }

        // grades of this order already on sale: they were announced before, so no second email
        vector<string> alreadyInShop = ShopService().gradesInShop(poId);

        long long styleId = inspections_.styleIdOf(poId);
        string batchNo = inspections_.nextBatchNo(styleId);
        long long batchId = inspections_.createBatch(styleId, batchNo, batchTotal);
        long long inspectionId = inspections_.createInspection(batchId, inspectorId, batchTotal);

        map<string, long long> result;
        map<string, string> destinationOf;
        for (const DefectLine& line : form.defects) {
            destinationOf[line.grade] = savePieces(inspectionId, order->unitPrice, grades[line.grade],
                                                   line.poItemId, line.pieces, line.defectTypeId, trim(line.remarks));
            result[line.grade] += line.pieces;
        }
        for (const auto& [poItemId, quantity] : batch) {
            long long perfect = quantity - (defective.count(poItemId) ? defective[poItemId] : 0);
            if (perfect > 0) {
                destinationOf["A1"] = savePieces(inspectionId, order->unitPrice, grades["A1"], poItemId, perfect, 0, "");
                result["A1"] += perfect;
            }
        }
        db.commit();

        long long gradedNow = 0;
        for (const SizeProgress& size : inspections_.sizesOf(poId)) gradedNow += size.graded;
        if (gradedNow >= order->toMake())
            NotificationService().toRole("Merchandiser", "GRADE_ASSIGNED", "Quality check finished: " + order->poNumber,
                "All " + to_string(order->toMake()) + " pieces of " + order->poNumber + " (" + order->styleName +
                ") are graded. Mark the order inspected, then pack and ship it.",
                "/merchandiser/orders.html#" + to_string(poId), poId);

        // email users about the new surplus products (observer)
        vector<string> shopGrades;
        for (const auto& [grade, destination] : destinationOf) {
            bool announced = false;
            for (size_t i = 0; i < alreadyInShop.size(); i++)
                if (alreadyInShop[i] == grade) announced = true;
            if (destination == "SURPLUS" && !announced) shopGrades.push_back(grade);
        }
        if (!shopGrades.empty()) ShopService().announceNewProducts(poId, shopGrades);

        string summary;
        for (const auto& [grade, count] : result) summary += (summary.empty() ? "" : ", ") + to_string(count) + " " + grade;
        return {true, "", "Batch " + batchNo + " graded: " + summary + ".", inspectionId};
    } catch (...) {
        db.rollback();
        throw;
    }
}

// Strategy pattern: A1 goes to export, the rest go to the surplus shop
string InspectionService::savePieces(long long inspectionId, double orderPrice, const Grade& grade,
                                          long long poItemId, long long count,
                                          long long defectTypeId, const string& remarks) {
    // made with new, like the lecture's k.setStrategy(new Strategy1())
    GradeStrategy* exportStrategy = new ExportStrategy();
    GradeStrategy* surplusStrategy = new SurplusShopStrategy(grade.pricePercent);

    map<string, GradeStrategy*> strategyFor;
    strategyFor["A1"] = exportStrategy;
    strategyFor["A2"] = surplusStrategy;
    strategyFor["B"] = surplusStrategy;
    strategyFor["C"] = surplusStrategy;

    ProductRouter router;
    router.setStrategy(strategyFor[grade.code]);

    RouteResult route = router.routeProduct(orderPrice);

    // made with new, so they are deleted here (no memory leak)
    delete exportStrategy;
    delete surplusStrategy;

    if (!route.ok) throw runtime_error("No grading strategy was chosen for grade " + grade.code);

    PieceGroup group;
    group.poItemId = poItemId;
    group.grade = grade.code;
    group.destination = route.destination;
    group.basePrice = orderPrice;
    group.finalPrice = route.price;
    group.count = count;
    group.defectTypeId = defectTypeId;
    group.remarks = remarks;
    inspections_.addPieces(inspectionId, group);

    return route.destination;
}
