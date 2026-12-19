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

Dashboard QcDashboard::build() {
    Dashboard d;
    d.role = "QC Inspector";

    map<long long, long long> finished;
    for (const ProductionOrder& p : ProductionService().listOrders()) finished[p.order.id] = p.totals.finishing;
    vector<pair<QcOrder, long long>> waiting;
    long long piecesWaiting = 0;
    for (const QcOrder& q : InspectionService().listOrders()) {
        if (q.order.status != "In Production") continue;
        long long w = finished[q.order.id] - q.graded;
        if (w > 0) { waiting.push_back({q, w}); piecesWaiting += w; }
    }

    auto week = repo_.gradesSince(WEEK);
    long long weekTotal = week["A1"] + week["A2"] + week["B"] + week["C"];
    auto all = repo_.gradesAllTime();
    long long allTotal = all["A1"] + all["A2"] + all["B"] + all["C"];
    auto pct = [](long long part, long long total) {
        return total ? num(llround(100.0 * part / total)) + "%" : "–";
    };

    d.todo = {
        {"Pieces waiting to be graded", num(piecesWaiting), "finished by production", "inspections.html", piecesWaiting > 0},
        {"Orders with pieces waiting", num(waiting.size()), "", "inspections.html", false},
        {"Graded this week", num(weekTotal), "pieces in the last 7 days", "inspections.html", false},
        {"Pass rate this week", pct(week["A1"], weekTotal), "came out A1 (perfect)", "inspections.html", false},
    };

    DashChart perDayGrades = dailyChart(repo_.lastDays(CHART_DAYS), repo_.gradesPerDay(CHART_DAYS),
                                        {{"A1", "A1 perfect"}, {"A2", "A2"}, {"B", "B"}, {"C", "C"}});
    perDayGrades.title = "Pieces graded";
    perDayGrades.note = "per day, last 14 days";
    perDayGrades.palette = "grades";
    perDayGrades.unit = "pieces";
    perDayGrades.stacked = true;
    perDayGrades.link = "inspections.html";
    perDayGrades.emptyText = "No pieces graded in the last 14 days.";
    d.charts.push_back(perDayGrades);

    DashChart gradeShare;
    gradeShare.title = "Grades since the start";
    gradeShare.note = "every piece checked";
    gradeShare.type = "donut";
    gradeShare.palette = "grades";
    gradeShare.unit = "pieces";
    gradeShare.link = "inspections.html";
    gradeShare.emptyText = "No pieces graded yet.";
    gradeShare.labels = {"A1 perfect", "A2", "B", "C"};
    gradeShare.series.push_back({"Pieces", {static_cast<double>(all["A1"]), static_cast<double>(all["A2"]),
                                            static_cast<double>(all["B"]), static_cast<double>(all["C"])}});
    d.charts.push_back(gradeShare);

    DashChart flaws;
    flaws.title = "Most common flaws";
    flaws.note = "last 7 days, pieces";
    flaws.type = "bars";
    flaws.palette = "single";
    flaws.unit = "pieces";
    flaws.link = "inspections.html";
    flaws.emptyText = "No flaws found in the last 7 days.";
    DashSeries flawCounts{"Pieces", {}};
    for (const DefectCount& f : repo_.topDefectsSince(WEEK, static_cast<int>(LIST_MAX))) {
        flaws.labels.push_back(f.name);
        flawCounts.values.push_back(static_cast<double>(f.pieces));
    }
    flaws.series.push_back(flawCounts);
    d.charts.push_back(flaws);

    DashSection grade{"Waiting for grading", "inspections.html", {}, {}, "No finished pieces are waiting. Well done."};
    for (const auto& [q, w] : waiting) {
        if (grade.items.size() >= LIST_MAX) break;
        DashItem item{orderTitle(q.order), q.order.buyerName + " · " + num(q.graded) + " of " + num(q.order.toMake()) + " graded",
                      plural(w, "piece") + " waiting", "inspections.html#" + num(q.order.id), false};
        item.done = q.graded;
        item.total = q.order.toMake();
        grade.items.push_back(item);
    }
    d.sections.push_back(grade);

    DashSection results{"This week's results", "inspections.html", {}, {}, ""};
    results.numbers = {{"A1 perfect", num(week["A1"]), "export", "", false},
                       {"A2", num(week["A2"]), "very minor flaw", "", false},
                       {"B", num(week["B"]), "visible flaw", "", false},
                       {"C", num(week["C"]), "major flaw", "", week["C"] > 0}};
    results.items.push_back({"Pass rate this week", pct(week["A1"], weekTotal) + " of " + plural(weekTotal, "piece") + " came out A1",
                             "", "inspections.html", false});
    results.items.push_back({"Pass rate since the start", pct(all["A1"], allTotal) + " of " + plural(allTotal, "piece") + " came out A1",
                             "", "inspections.html", false});
    d.sections.push_back(results);

    return d;
}
