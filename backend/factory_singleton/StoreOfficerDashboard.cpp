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

Dashboard StoreOfficerDashboard::build() {
    Dashboard d;
    d.role = "Store Officer";

    OrderMaterialsService materials;
    auto statuses = materials.statusByOrder();
    vector<pair<OrderSummary, MaterialStatus>> toGive;
    for (const OrderSummary& o : materials.orders()) {
        if (!OrderMaterialsService::isOpen(o.status) || !statuses.count(o.id)) continue;
        if (!statuses[o.id].complete) toGive.push_back({o, statuses[o.id]});
    }

    vector<Material> low;
    for (const Material& m : StoreService().listMaterials())
        if (m.isActive && m.reorderLevel > 0 && m.onHand < m.reorderLevel) low.push_back(m);

    vector<pair<int, Purchase>> due;
    for (const Purchase& p : PurchaseService().listPurchases()) {
        if (p.status != "Ordered" || p.expectedDate.empty()) continue;
        int days = Pricing::daysUntil(p.expectedDate);
        if (days != -100000 && days <= 3) due.push_back({days, p});
    }
    sort(due.begin(), due.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    long long dueNow = count_if(due.begin(), due.end(), [](const auto& x) { return x.first <= 0; });

    vector<LocalOrder> toSend;
    for (const LocalOrder& o : FulfilmentService().listOrders())
        if (o.deliveryStatus == "Pending" && (o.status == "Paid" || (o.status == "Pending" && o.paymentMethod == "COD")))
            toSend.push_back(o);

    DashChart movesChart = dailyChart(repo_.lastDays(CHART_DAYS), repo_.stockMovesPerDay(CHART_DAYS),
                                 {{"IN", "Moves in"}, {"OUT", "Moves out"}});
    movesChart.title = "Stock moves";
    movesChart.note = "per day, last 14 days";
    movesChart.palette = "pair";
    movesChart.unit = "moves";
    movesChart.link = "stock.html";
    movesChart.emptyText = "No stock moved in the last 14 days.";
    d.charts.push_back(movesChart);

    long long stockOk = 0, stockLow = 0, stockOut = 0;
    for (const Material& m : StoreService().listMaterials()) {
        if (!m.isActive) continue;
        if (m.onHand <= 0) stockOut++;
        else if (m.reorderLevel > 0 && m.onHand < m.reorderLevel) stockLow++;
        else stockOk++;
    }
    DashChart levels;
    levels.title = "Stock levels";
    levels.note = "materials in use";
    levels.type = "donut";
    levels.palette = "stock";
    levels.unit = "materials";
    levels.link = "stock.html";
    levels.emptyText = "No materials yet.";
    levels.labels = {"Enough", "Low", "None left"};
    levels.series.push_back({"Materials", {static_cast<double>(stockOk), static_cast<double>(stockLow), static_cast<double>(stockOut)}});
    d.charts.push_back(levels);

    d.todo = {
        {"Orders waiting for materials", num(toGive.size()), "give them to production", "issues.html", !toGive.empty()},
        {"Shop orders to send out", num(toSend.size()), "pack and hand to the courier", "shop-orders.html", !toSend.empty()},
        {"Purchases due or late", num(dueNow), "should have arrived by today", "purchases.html", dueNow > 0},
        {"Materials low on stock", num(low.size()), "buy more before they run out", "stock.html", !low.empty()},
    };

    DashSection give{"Materials for orders", "issues.html", {}, {}, "Every order has all its materials."};
    for (const auto& [o, s] : toGive) {
        if (give.items.size() >= LIST_MAX) break;
        DashItem item{orderTitle(o), o.buyerName + " · " + num(s.issuedLines) + " of " + num(s.lines) + " materials given out",
                      o.status, "issues.html#" + num(o.id), false};
        item.done = s.issuedLines;
        item.total = s.lines;
        give.items.push_back(item);
    }
    d.sections.push_back(give);

    DashSection stock{"Low stock", "stock.html", {}, {}, "No material is below its low-stock level."};
    for (const Material& m : low) {
        if (stock.items.size() >= LIST_MAX) break;
        stock.items.push_back({m.name, qty(m.onHand) + " " + m.unit + " left · alert below " + qty(m.reorderLevel) + " " + m.unit +
                               (m.onOrder > 0 ? " · " + qty(m.onOrder) + " " + m.unit + " on order" : ""),
                               m.onOrder > 0 ? "On order" : "Buy more",
                               m.onOrder > 0 ? "stock.html#" + num(m.id) : "purchases.html#new-" + num(m.id), m.onOrder <= 0});
    }
    d.sections.push_back(stock);

    DashSection buys{"Purchases arriving", "purchases.html", {}, {}, "No purchase is due in the next 3 days."};
    for (const auto& [days, p] : due) {
        if (buys.items.size() >= LIST_MAX) break;
        buys.items.push_back({p.number + " · " + p.supplierName, p.materialsText + " · expected " + shortDate(p.expectedDate),
                              days < 0 ? dueText(days) : "Due " + dueText(days), "purchases.html#" + num(p.id), days < 0});
    }
    d.sections.push_back(buys);

    DashSection send{"Shop orders to send out", "shop-orders.html", {}, {}, "No shop order is waiting to be sent."};
    for (const LocalOrder& o : toSend) {
        if (send.items.size() >= LIST_MAX) break;
        send.items.push_back({o.number + " · " + o.recipientName, o.district + " · " + taka(o.total) +
                              (o.paymentMethod == "COD" ? " · cash on delivery" : " · paid"),
                              o.deliveryType == "Express" ? "Express" : "", "shop-orders.html#" + num(o.id), o.deliveryType == "Express"});
    }
    d.sections.push_back(send);

    auto moves = repo_.stockMovesSince(WEEK);
    DashSection week{"This week in the store", "stock.html", {}, {}, "No stock moved in the last 7 days."};
    week.numbers = {{"Moves in", num(moves["IN"]), "received or added", "", false},
                    {"Moves out", num(moves["OUT"]), "given out or removed", "", false}};
    for (const RecentMove& m : repo_.latestMoves(WEEK, LIST_MAX))
        week.items.push_back({m.material, (m.type == "IN" ? "+" : "−") + qty(m.quantity) + " " + m.unit +
                              (m.note.empty() ? "" : " · " + m.note), shortDate(m.when.substr(0, 10)),
                              "stock.html#" + num(m.materialId), false});
    d.sections.push_back(week);
    return d;
}
