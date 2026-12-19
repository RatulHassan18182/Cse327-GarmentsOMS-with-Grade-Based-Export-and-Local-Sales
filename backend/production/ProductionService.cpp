#include "production/ProductionService.h"

#include <map>
#include <set>

#include "core/Database.h"
#include "notifications/NotificationService.h"
#include "grading/InspectionRepository.h"
#include "orders/Pricing.h"

using namespace std;

namespace {
    const set<string> PLANNING_STEPS = {"Confirmed", "Sampling", "In Production"};
    const long long MAX_PIECES_PER_RECORD = 100000;

    ProductionResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    string shortDate(const string& date) {
        static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        if (date.size() != 10) return date;
        int month = stoi(date.substr(5, 2));
        return to_string(stoi(date.substr(8, 2))) + " " + (month >= 1 && month <= 12 ? MONTHS[month - 1] : "");
    }

    bool isDate(const string& date) {
        return date.size() == 10 && Pricing::daysUntil(date) != -100000;
    }
}

vector<ProductionOrder> ProductionService::listOrders() {
    auto plans = production_.plansByOrder();
    auto totals = production_.totalsByOrder();
    vector<ProductionOrder> list;
    for (const OrderSummary& order : orders_.listAll("")) {
        ProductionOrder item;
        item.order = order;
        if (plans.count(order.id)) item.plan = plans[order.id];
        if (totals.count(order.id)) item.totals = totals[order.id];
        list.push_back(item);
    }
    return list;
}

optional<ProductionOrderWork> ProductionService::getOrder(long long poId) {
    auto order = orders_.findById(poId);
    if (!order) return nullopt;

    ProductionOrderWork work;
    work.item.order = *order;
    work.item.plan = production_.planForOrder(poId);
    if (work.item.plan) {
        work.item.totals = production_.totalsOf(work.item.plan->id);
        work.records = production_.recordsOf(work.item.plan->id);
    }
    work.sizes = orders_.linesOf(poId);
    work.lines = production_.lines();
    work.graded = InspectionRepository().gradedCount(poId);
    work.materials = materials_.statusOf(poId);
    work.canPlan = PLANNING_STEPS.count(order->status) > 0;
    work.canRecord = order->status == "In Production" && work.item.plan.has_value();
    return work;
}

ProductionResult ProductionService::savePlan(long long poId, long long lineId,
                                             const string& startDate, const string& deadline) {
    if (!isDate(startDate)) return problem("startDate", "Please pick a valid start date.");
    if (!isDate(deadline)) return problem("deadline", "Please pick a valid deadline.");
    if (deadline < startDate) return problem("deadline", "The deadline can't be before the start date.");
    if (Pricing::daysUntil(deadline) > 730) return problem("deadline", "Pick a deadline within two years.");

    // Checked and saved in one transaction, so two people can't book the same line at once
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (!PLANNING_STEPS.count(order->status)) return fail("", "This order is already through production.");
        if (startDate < order->orderDate)
            return fail("startDate", "Production can't start before the order date (" + shortDate(order->orderDate) + ").");
        // Production must finish by the buyer's delivery date (unless that date has already passed:
        // then the order is late anyway and must still be planned)
        if (!order->deliveryDate.empty() && deadline > order->deliveryDate && Pricing::daysUntil(order->deliveryDate) >= 0)
            return fail("deadline", "The deadline is after the buyer's delivery date (" + shortDate(order->deliveryDate) +
                                    "). Finish earlier, or ask the merchandiser to agree a later date with the buyer.");

        auto plan = production_.planForOrder(poId);
        string lineName;
        for (const ProductionLine& line : production_.lines())
            if (line.id == lineId && (line.isActive || (plan && plan->lineId == lineId))) lineName = line.name;
        if (lineName.empty()) return fail("lineId", "Please choose a sewing line.");

        auto busy = production_.clash(lineId, startDate, deadline, plan ? plan->id : 0);
        if (busy)
            return fail("lineId", lineName + " is booked for " + busy->poNumber + " (" + busy->styleName + ") from " +
                                  shortDate(busy->startDate) + " to " + shortDate(busy->deadline) + ".");

        if (plan) {
            string firstRecord = production_.firstRecordDate(plan->id);
            if (!firstRecord.empty() && startDate > firstRecord)
                return fail("startDate", "Work was already recorded on " + shortDate(firstRecord) +
                                         ", so the start date can't be later than that.");
        }

        if (plan) {
            production_.updatePlan(plan->id, lineId, startDate, deadline);
        } else {
            long long styleId = production_.styleIdOf(poId);
            if (styleId == 0) return fail("", "This order has no style.");
            long long planId = production_.createPlan(styleId, lineId, startDate, deadline);
            production_.linkBatches(planId, styleId);
        }
        db.commit();
        return {true, "", order->poNumber + " planned on " + lineName + ", " + shortDate(startDate) +
                          " to " + shortDate(deadline) + "."};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ProductionResult ProductionService::addRecord(long long poId, const string& stage, long long quantity,
                                              const string& recordDate, long long userId) {
    if (stage != "Cutting" && stage != "Sewing" && stage != "Finishing") return problem("stage", "Please choose a stage.");
    if (quantity <= 0) return problem("quantity", "Enter at least 1 piece.");
    if (quantity > MAX_PIECES_PER_RECORD) return problem("quantity", "That is too many pieces for one entry.");
    if (!isDate(recordDate)) return problem("recordDate", "Please pick a valid date.");
    if (Pricing::daysUntil(recordDate) > 0) return problem("recordDate", "The date can't be in the future.");

    // Checked and saved in one transaction, so the totals can't be passed by two entries at once
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto fail = [&](const string& field, const string& message) {
            db.rollback();
            return problem(field, message);
        };

        auto order = orders_.findById(poId);
        if (!order) return fail("", "Order not found.");
        if (order->status != "In Production") return fail("", "Work can only be recorded while the order is in production.");
        auto plan = production_.planForOrder(poId);
        if (!plan) return fail("", "Plan the order on a line first.");
        if (recordDate < plan->startDate)
            return fail("recordDate", "The date can't be before the plan's start (" + shortDate(plan->startDate) + ").");

        if (stage == "Cutting") {
            MaterialStatus materials = materials_.statusOf(poId);
            if (materials.lines == 0)
                return fail("stage", "Cutting can't start yet: the merchandiser hasn't listed this order's materials.");
            if (!materials.complete)
                return fail("stage", "Cutting can't start yet: the store has given out " + to_string(materials.issuedLines) +
                                     " of " + to_string(materials.lines) + " materials.");
        }

        StageTotals totals = production_.totalsOf(plan->id);
        long long limit = 0, done = 0;
        string limitText;
        if (stage == "Cutting") {
            limit = order->toMake();  done = totals.cutting;   limitText = "to make";
        } else if (stage == "Sewing") {
            limit = totals.cutting;   done = totals.sewing;    limitText = "cut";
        } else {
            limit = totals.sewing;    done = totals.finishing; limitText = "sewn";
        }
        long long room = limit - done;
        if (quantity > room) {
            if (room <= 0 && stage != "Cutting")
                return fail("quantity", "No pieces are waiting for " + stage + ": first record more pieces " + limitText + ".");
            return fail("quantity", "Only " + to_string(room < 0 ? 0 : room) + " more pieces can be recorded for " + stage +
                                    " (" + to_string(limit) + " " + limitText + ", " + to_string(done) + " done).");
        }

        production_.addRecord(plan->id, stage, quantity, recordDate, userId);
        db.commit();

        if (stage == "Finishing")
            NotificationService().toRole("QC Inspector", "STAGE_CHANGE", "Pieces ready for inspection",
                to_string(quantity) + " finished pieces of " + order->poNumber + " (" + order->styleName +
                ") are waiting for grading.", "/grading/inspections.html#" + to_string(poId), poId);

        static const map<string, string> PAST = {{"Cutting", "cut"}, {"Sewing", "sewn"}, {"Finishing", "finished"}};
        return {true, "", to_string(quantity) + " pieces " + PAST.at(stage) + " on " + shortDate(recordDate) + " saved."};
    } catch (...) {
        db.rollback();
        throw;
    }
}
