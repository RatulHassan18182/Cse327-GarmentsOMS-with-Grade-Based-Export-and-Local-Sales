#include "factory_singleton/RoleDashboard.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "grading/InspectionService.h"
#include "merchandiser/MerchandiserService.h"
#include "notifications/NotificationService.h"
#include "orders/InvoiceService.h"
#include "orders/OrderMaterialsService.h"
#include "orders/Pricing.h"
#include "orders/ShipmentService.h"
#include "production/ProductionService.h"
#include "shop/FulfilmentService.h"
#include "store/PurchaseService.h"
#include "store/StoreService.h"

#include "dashboard/DashboardHelpers.h"

using namespace std;
using namespace DashboardHelpers;

Dashboard ProductionDashboard::build() {
    Dashboard d;
    d.role = "Production Manager";
    auto materialStatus = OrderMaterialsService().statusByOrder();
    vector<ProductionOrder> orders = ProductionService().listOrders();

    vector<ProductionOrder> toPlan, readyToCut, running;
    for (const ProductionOrder& p : orders) {
        const string& s = p.order.status;
        bool planning = s == "Confirmed" || s == "Sampling" || s == "In Production";
        if (planning && !p.plan) toPlan.push_back(p);
        if (s == "In Production") {
            running.push_back(p);
            bool complete = materialStatus.count(p.order.id) && materialStatus[p.order.id].complete;
            if (p.plan && complete && p.totals.cutting == 0) readyToCut.push_back(p);
        }
    }
    auto isLate = [](const ProductionOrder& p) {
        return p.plan && p.totals.finishing < p.order.toMake() && Pricing::daysUntil(p.plan->deadline) < 0;
    };
    long long late = count_if(running.begin(), running.end(), isLate);
    auto today = repo_.piecesRecordedToday();
    long long doneToday = today["Cutting"] + today["Sewing"] + today["Finishing"];

    d.todo = {
        {"Orders to plan", num(toPlan.size()), "put them on a sewing line", "orders.html", !toPlan.empty()},
        {"Ready to cut", num(readyToCut.size()), "all materials are here", "orders.html", !readyToCut.empty()},
        {"Late orders", num(late), "past the plan's deadline", "orders.html", late > 0},
        {"Pieces recorded today", num(doneToday), "cut, sewn and finished", "orders.html", false},
    };

    DashChart made = dailyChart(repo_.lastDays(WEEK), repo_.piecesPerDay(WEEK),
                                {{"Cutting", "Cut"}, {"Sewing", "Sewn"}, {"Finishing", "Finished"}});
    made.title = "Pieces made";
    made.note = "per day, last 7 days";
    made.palette = "stages";
    made.unit = "pieces";
    made.link = "orders.html";
    made.emptyText = "No pieces recorded in the last 7 days.";
    d.charts.push_back(made);

    DashChart progressChart;
    progressChart.title = "Finished so far";
    progressChart.note = "orders in production, % of pieces finished";
    progressChart.type = "bars";
    progressChart.palette = "single";
    progressChart.unit = "%";
    progressChart.link = "orders.html";
    progressChart.emptyText = "No order is in production right now.";
    DashSeries finishedShare{"Finished", {}};
    for (const ProductionOrder& p : running) {
        if (progressChart.labels.size() >= LIST_MAX) break;
        progressChart.labels.push_back(p.order.poNumber);
        long long total = p.order.toMake();
        finishedShare.values.push_back(total > 0 ? min(100.0, round(100.0 * p.totals.finishing / total)) : 0);
    }
    progressChart.series.push_back(finishedShare);

    DashSection lines{"Sewing lines", "orders.html", {}, {}, "No sewing line is switched on."};
    for (const ActiveLine& line : repo_.activeLines()) {
        const ProductionOrder* now = nullptr;
        const ProductionOrder* next = nullptr;
        for (const ProductionOrder& p : orders) {
            if (!p.plan || p.plan->lineId != line.id) continue;
            if (p.order.status == "In Production" && (!now || p.plan->startDate < now->plan->startDate)) now = &p;
            else if ((p.order.status == "Confirmed" || p.order.status == "Sampling") &&
                     (!next || p.plan->startDate < next->plan->startDate)) next = &p;
        }
        DashItem item{line.name, "Free", "Free", "orders.html", false};
        if (now) {
            item.detail = orderTitle(now->order) + " · until " + shortDate(now->plan->deadline) +
                          (next ? " · next: " + next->order.poNumber : "");
            item.tag = isLate(*now) ? "Late" : "Busy";
            item.warn = isLate(*now);
            item.link = "orders.html#" + num(now->order.id);
            item.done = now->totals.finishing;
            item.total = now->order.toMake();
        } else if (next) {
            item.detail = "Next: " + orderTitle(next->order) + " from " + shortDate(next->plan->startDate);
            item.tag = "Planned";
            item.link = "orders.html#" + num(next->order.id);
        }
        lines.items.push_back(item);
    }
    long long busy = 0, planned = 0, free = 0;
    for (const DashItem& item : lines.items) {
        if (item.tag == "Busy" || item.tag == "Late") busy++;
        else if (item.tag == "Planned") planned++;
        else free++;
    }
    DashChart lineChart;
    lineChart.title = "Sewing lines";
    lineChart.note = "lines switched on";
    lineChart.type = "donut";
    lineChart.palette = "lines";
    lineChart.unit = "lines";
    lineChart.link = "orders.html";
    lineChart.emptyText = "No sewing line is switched on.";
    lineChart.labels = {"Busy", "Planned next", "Free"};
    lineChart.series.push_back({"Lines", {static_cast<double>(busy), static_cast<double>(planned), static_cast<double>(free)}});
    d.charts.push_back(lineChart);
    d.charts.push_back(progressChart);
    d.sections.push_back(lines);

    DashSection progress{"In production", "orders.html", {}, {}, "No order is in production right now."};
    for (const ProductionOrder& p : running) {
        if (progress.items.size() >= LIST_MAX) break;
        DashItem item{orderTitle(p.order), "cut " + num(p.totals.cutting) + " · sewn " + num(p.totals.sewing) + " · finished " +
                      num(p.totals.finishing) + " of " + num(p.order.toMake()) +
                      (p.plan ? " · " + p.plan->lineName + ", due " + shortDate(p.plan->deadline) : " · not planned"),
                      isLate(p) ? "Late" : "", "orders.html#" + num(p.order.id), isLate(p)};
        item.done = p.totals.finishing;
        item.total = p.order.toMake();
        progress.items.push_back(item);
    }
    d.sections.push_back(progress);

    DashSection todaySection{"Today", "orders.html", {}, {}, ""};
    todaySection.numbers = {{"Cut", num(today["Cutting"]), "pieces", "", false},
                            {"Sewn", num(today["Sewing"]), "pieces", "", false},
                            {"Finished", num(today["Finishing"]), "pieces", "", false}};
    d.sections.push_back(todaySection);

    DashSection plan{"Orders to plan", "orders.html", {}, {}, "Every order is planned on a line."};
    for (const ProductionOrder& p : toPlan) {
        if (plan.items.size() >= LIST_MAX) break;
        plan.items.push_back({orderTitle(p.order), p.order.buyerName + " · " + num(p.order.toMake()) + " pcs to make" +
                              (p.order.deliveryDate.empty() ? "" : " · buyer wants it by " + shortDate(p.order.deliveryDate)),
                              p.order.status, "orders.html#" + num(p.order.id), false});
    }
    d.sections.push_back(plan);
    return d;
}
