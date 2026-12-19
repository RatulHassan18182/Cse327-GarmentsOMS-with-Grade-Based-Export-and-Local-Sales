// =========================================================
// GarmentsOMS: Admin overview (the admin's start page)
//   GET /api/admin/overview   counts from every part of the system
// (backend/admin/AdminController.cpp)
// =========================================================

const ROLES = ["Buyer", "Customer", "Merchandiser", "Store Officer", "QC Inspector", "Production Manager", "Admin"];
const STEPS = [
  ["Confirmed", "Confirmed"], ["Sampling", "Sampling"], ["In Production", "In production"],
  ["Inspected", "Quality checked"], ["Shipped", "Shipped"], ["Closed", "Delivered"],
];

// The three charts at the top (drawn by shared/charts.js)
function overviewCharts(o) {
  const dayLabel = (iso) => new Date(iso + "T00:00").toLocaleDateString("en-GB", { day: "numeric", month: "short" });
  const notDue = Math.max(0, o.exportOwed - o.exportOverdue);
  const grades = o.gradesAllTime || {};
  return [
    { title: "Shop sales", note: "paid orders per day, last 14 days, in taka", type: "columns", palette: "single", unit: "৳",
      link: "../shop/index.html", labels: o.shopSalesDaily.map(([day]) => dayLabel(day)),
      series: [{ name: "Sales", values: o.shopSalesDaily.map(([, amount]) => amount) }],
      emptyText: "No paid shop orders in the last 14 days." },
    { title: "Export invoice money", note: "all export invoices, in taka", type: "donut", palette: "money", unit: "৳", link: "",
      labels: ["Paid", "Due later", "Overdue"], series: [{ name: "Taka", values: [o.exportPaid, notDue, o.exportOverdue] }],
      emptyText: "No export invoices yet." },
    { title: "Quality grades", note: "every piece checked since the start", type: "donut", palette: "grades", unit: "pieces", link: "",
      labels: ["A1 perfect", "A2", "B", "C"],
      series: [{ name: "Pieces", values: ["A1", "A2", "B", "C"].map((g) => grades[g] || 0) }],
      emptyText: "No pieces graded yet." },
  ];
}

const rows = (list) => `<ul class="ov-rows">${list.map(([label, value, warn]) =>
  `<li><span>${label}</span><strong class="${warn ? "warn" : ""}">${value}</strong></li>`).join("")}</ul>`;

function draw(o) {
  const users = ROLES.reduce((sum, r) => sum + (o.usersByRole[r] || 0), 0);
  const orders = STEPS.reduce((sum, [s]) => sum + (o.ordersByStatus[s] || 0), 0);
  const most = Math.max(1, ...STEPS.map(([s]) => o.ordersByStatus[s] || 0));

  const attention = o.waitingStaff
    ? `<section class="attention">
         <p><strong>${o.waitingStaff} staff ${o.waitingStaff === 1 ? "account is" : "accounts are"} waiting</strong> for your approval.
            They can't log in until you approve them.</p>
         <a class="btn" href="users.html#waiting">Review now</a>
       </section>`
    : `<section class="attention calm"><p><strong>✓ No accounts waiting.</strong> New staff sign-ups show up here for approval.</p></section>`;

  const password = o.starterPassword
    ? `<section class="attention warn-pass">
         <p><strong>You still use the starter password</strong> (Admin@123, written in the database file).
            Anyone who reads the project can log in as admin. Change it now.</p>
         <a class="btn" href="../auth/change-password.html">Change password</a>
       </section>` : "";

  el("overview").innerHTML = `
    ${password}
    ${attention}
    <div class="dash-charts ov-charts">${overviewCharts(o).map(chartHtml).join("")}</div>
    <div class="ov-grid">
      <section class="ov-card">
        <h3>People <a href="users.html">Manage users →</a></h3>
        <div class="ov-big"><strong>${users}</strong><small>active accounts${o.switchedOff ? ` · ${o.switchedOff} switched off` : ""}</small></div>
        ${rows(ROLES.map((r) => [r === "Customer" ? "Shop customers" : r === "Buyer" ? "Buyers" : r, o.usersByRole[r] || 0]))}
      </section>

      <section class="ov-card">
        <h3>Export orders</h3>
        <div class="ov-big"><strong>${orders}</strong><small>orders in total</small></div>
        <div class="ov-bars">${STEPS.map(([s, label]) => {
          const n = o.ordersByStatus[s] || 0;
          return `<div class="ov-bar"><span>${label}</span><i><b style="width:${(n / most) * 100}%"></b></i><strong>${n}</strong></div>`;
        }).join("")}</div>
        ${rows([["Cancelled orders", o.ordersByStatus.Cancelled || 0], ["New inquiries to price", o.openInquiries], ["Prices waiting for the buyer", o.quotesWaiting],
                ["Late (past the delivery date)", o.lateOrders, o.lateOrders > 0]])}
      </section>

      <section class="ov-card">
        <h3>Money from buyers</h3>
        <div class="ov-big"><strong>${taka(o.exportOwed)}</strong><small>still owed on export invoices</small></div>
        ${rows([["Overdue invoices", o.overdueInvoices, o.overdueInvoices > 0],
                ["Buyer payments to confirm", o.paymentsToConfirm, o.paymentsToConfirm > 0]])}
      </section>

      <section class="ov-card">
        <h3>Surplus shop <a href="../shop/index.html">Open shop →</a></h3>
        <div class="ov-big"><strong>${taka(o.shopSalesMonth)}</strong><small>sold this month (paid orders)</small></div>
        ${rows([["Shop orders this month", o.shopOrdersMonth], ["Waiting to be sent out", o.shopToSend, o.shopToSend > 0],
                ["Pieces for sale now", o.piecesInShop]])}
      </section>

      <section class="ov-card">
        <h3>Store and production <a href="settings.html">Settings →</a></h3>
        <div class="ov-big"><strong>${o.linesBusy} of ${o.linesActive}</strong><small>sewing lines busy with an order</small></div>
        ${rows([["Materials low on stock", o.lowStock, o.lowStock > 0]])}
      </section>
    </div>`;
}

async function load() {
  try {
    const result = await getJson("/api/admin/overview");
    if (!result.ok) throw new Error(result.message);
    draw(result.overview);
  } catch (error) {
    el("overview").innerHTML = `<div class="empty"><p>Can't load the numbers right now. Please try again.</p></div>`;
  }
}

async function startPage() {
  await startAdminPage("overview");
  el("today").textContent = new Date().toLocaleDateString("en-GB", { weekday: "long", day: "numeric", month: "long" });
  el("refreshBtn").addEventListener("click", load);
  load();
}

startPage();
