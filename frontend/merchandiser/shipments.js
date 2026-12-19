// =========================================================
// GarmentsOMS: Export shipments (Merchandiser)
//   GET  /api/merch/shipments                 orders from Inspected on, with their shipment
//   GET  /api/merch/shipments/{poId}          export pieces per size, packing list, what can be done
//   POST /api/merch/shipments/{poId}/pack     auto-pack { pcsPerCarton, kgPerPiece }
//   POST /api/merch/shipments/{poId}/ship     { mode, carrier, trackingNo, destination, shipDate }
//   POST /api/merch/shipments/{poId}/deliver  { deliveredDate }
// (backend/merchandiser/MerchandiserController.cpp, rules in backend/orders/ShipmentService.cpp)
//
// Only A1 pieces are shipped (A2/B/C go to the local shop). Auto-pack puts one size
// in each carton. Ship -> the order is Shipped; Delivered -> the order is complete.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "To pack",       has: (o) => o.status === "Inspected" && !(o.shipment && o.shipment.cartons) },
  { name: "Ready to ship", has: (o) => o.status === "Inspected" && o.shipment && o.shipment.cartons > 0 },
  { name: "Shipped",       has: (o) => o.status === "Shipped" },
  { name: "Delivered",     has: (o) => o.status === "Closed" },
  { name: "All",           has: () => true },
];
const MODES = [
  { id: "Sea",  note: "Container ship. Cheapest, about 3–5 weeks to Europe." },
  { id: "Air",  note: "Fast (days) but costly. For rush or small orders." },
  { id: "Road", note: "Truck, e.g. to India or Nepal." },
];

let orders = [];
let tab = "To pack";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;
let mode = "Sea";

function todayText() {
  const now = new Date();
  return new Date(now.getTime() - now.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
}

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${orders.filter(t.has).length}</span>
    </button>`).join("");
}

el("statusTabs").addEventListener("click", (event) => {
  const button = event.target.closest("[data-tab]");
  if (!button) return;
  tab = button.dataset.tab;
  drawTabs();
  drawList();
});
el("searchInput").addEventListener("input", drawList);

function visibleOrders() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  return orders.filter((o) => inTab(o) && (!words ||
    [o.styleName, o.buyerName, o.poNumber].some((text) => text.toLowerCase().includes(words))));
}

function listLine(o) {
  if (!o.shipment || !o.shipment.cartons) return "Not packed yet";
  return `${o.shipment.pieces} pcs in ${o.shipment.cartons} cartons`;
}

function drawList() {
  const items = visibleOrders();
  if (items.length === 0) {
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No orders to ship yet. Orders appear here once quality inspection is done."}</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => `
    <button type="button" class="inq-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(o.styleName)}</strong>${badgeHtml(o.status, ORDER_LABELS)}</span>
        <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)}</span>
        <span class="inq-meta">${listLine(o)}</span>
      </span>
    </button>`).join("");
}

el("orderList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectOrder(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && orders.some((o) => o.id === id)) selectOrder(id);
});

// ---------- One order ----------
async function selectOrder(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("shipDetail").innerHTML = el("shipPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/shipments/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("shipDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("shipPanel").innerHTML = "";
      return;
    }
    current = result.order;
    if (current.shipment && current.shipment.mode) mode = current.shipment.mode;
    drawDetail();
    drawPanel();
  } catch (error) {
    el("shipDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("shipPanel").innerHTML = "";
  }
}

const exportTotal = () => current.sizes.reduce((sum, s) => sum + s.exportPieces, 0);

function drawDetail() {
  const o = current;
  const garment = GARMENTS[o.garment] || {};
  const s = o.shipment;
  const toShip = exportTotal();
  const surplus = o.sizes.reduce((sum, x) => sum + x.surplus, 0);
  const spare = o.sizes.reduce((sum, x) => sum + (x.spare || 0), 0);

  const sizes = o.sizes.map((x) => `
    <tr><td class="left"><strong>${safe(x.size)}</strong></td><td>${x.ordered}</td><td><strong>${x.exportPieces}</strong></td><td>${x.surplus}</td><td>${x.spare || 0}</td></tr>`).join("");

  el("shipDetail").innerHTML = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="chip-dot" style="background:${safe(o.colorHex)}" title="${safe(o.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badgeHtml(o.status, ORDER_LABELS)}
        <h2>${safe(o.styleName)}</h2>
        <p>${safe(o.poNumber)} · ${safe(o.buyerName)}${o.buyerCountry ? ", " + safe(o.buyerCountry) : ""}</p>
        <p>Buyer delivery ${o.deliveryDate ? niceDate(o.deliveryDate) : "not fixed"}</p>
      </div>
    </div>

    <div class="stat-tiles">
      <div><span>Export (A1)</span><strong>${toShip}</strong><small>of ${o.quantity} ordered</small></div>
      <div><span>Local shop</span><strong>${surplus}</strong><small>A2 / B / C, not shipped</small></div>
      <div><span>Spare A1</span><strong>${spare}</strong><small>extra perfect pieces, to the shop</small></div>
      ${s && s.cartons.length ? `<div class="wide"><span>Packed</span><strong>${s.cartons.length} cartons</strong><small>${s.pieces} pcs · ${kg(s.grossWeight)} total weight</small></div>` : ""}
    </div>
    ${toShip < o.quantity ? `<p class="order-note waiting-note">Short shipment: ${o.quantity - toShip} of the ${o.quantity} ordered pieces did not pass as export quality.</p>` : ""}

    <div class="detail-section">
      <h4>Pieces by size</h4>
      <table class="size-table line-table">
        <thead><tr><th class="left">Size</th><th>Ordered</th><th>To buyer (A1)</th><th>Shop (A2/B/C)</th><th>Spare A1</th></tr></thead>
        <tbody>${sizes}</tbody>
      </table>
      ${spare ? `<p class="date-state">The buyer gets only what they ordered. The ${spare} spare perfect pieces ${s && s.status !== "Preparing" ? "are now in the surplus shop" : "go to the surplus shop once the order ships"}.</p>` : ""}
    </div>

    <div class="detail-section">
      <h4>Packing list ${s ? badgeHtml(s.status, SHIPMENT_LABELS) : ""}</h4>
      ${packingListHtml(s)}
      ${s && s.cartons.length ? `<p class="date-state">${s.pcsPerCarton} pcs per full carton · ${s.kgPerPiece} kg per piece + ${o.emptyCartonKg} kg carton · packed by ${safe(s.createdBy)}</p>` : ""}
    </div>

    ${s && s.status !== "Preparing" ? `
      <div class="detail-section">
        <h4>Shipment</h4>
        ${shipmentFactsHtml(s)}
      </div>` : ""}`;
}

// ---------- Pack, ship, delivered ----------
function drawPanel() {
  const o = current;
  const s = o.shipment;

  // Once shipped, the order has an invoice
  const invoice = o.invoice ? `
    <p class="quote-sub">Invoice</p>
    <ul class="mini-list"><li><a href="invoices.html#${o.invoice.id}">
      <span><strong>${safe(o.invoice.invoiceNo)}</strong><small>${taka(o.invoice.amount)} · due ${niceDate(o.invoice.dueDate)}</small></span>
      ${o.invoice.status === "Paid" ? `<span class="badge badge-paid">Paid</span>` : o.invoice.overdue ? `<span class="badge badge-overdue">Overdue</span>` : `<span class="badge badge-unpaid">${o.invoice.paid > 0 ? "Part paid" : "Unpaid"}</span>`}
    </a></li></ul>` : "";

  if (o.status === "Closed") {
    el("shipPanel").innerHTML = `<h3>Delivered</h3>
      <p class="order-note">${safe(o.poNumber)} reached the buyer on ${niceDate(s ? s.deliveredDate : "")}. The order is complete.</p>
      ${invoice}`;
    return;
  }

  if (o.canDeliver) {
    el("shipPanel").innerHTML = `
      <h3>On its way</h3>
      ${shipmentFactsHtml(s)}
      ${invoice}
      <p class="quote-sub">Arrived?</p>
      <div class="plan-dates one">
        <label class="cost-field"><span>Delivered on</span>
          <input type="date" id="deliveredInput" min="${s.shipDate}" max="${todayText()}" value="${todayText()}"></label>
      </div>
      <div class="quote-actions">
        <p class="form-message" id="panelMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="deliverBtn">Mark delivered</button>
      </div>`;
    el("deliverBtn").addEventListener("click", deliver);
    return;
  }

  if (!o.canPack) {
    el("shipPanel").innerHTML = `<h3>Shipping</h3><p class="date-state">Nothing to do here.</p>`;
    return;
  }

  // Inspected: pack (or repack), then ship
  const packed = s && s.cartons.length > 0;
  const pcs = s && s.pcsPerCarton ? s.pcsPerCarton : 24;
  const perPiece = s && s.kgPerPiece ? s.kgPerPiece : (PACKED_KG[o.garment] || 0.3);

  el("shipPanel").innerHTML = `
    <h3>${packed ? "Repack" : "1. Pack"} <small>${exportTotal()} export pcs</small></h3>
    <div class="plan-dates">
      <label class="cost-field"><span>Pcs per carton</span><input type="number" id="pcsInput" min="1" max="500" step="1" value="${pcs}"></label>
      <label class="cost-field"><span>Kg per piece</span><input type="number" id="kgInput" min="0.01" max="10" step="0.01" value="${perPiece}"></label>
    </div>
    <p class="date-state" id="packPreview"></p>
    <button type="button" class="btn ${packed ? "btn-outline" : "btn-dark"} btn-wide" id="packBtn">${packed ? "Repack" : "Pack into cartons"}</button>

    <h3 class="work-title">2. Ship</h3>
    ${packed ? `
      <div class="stage-pick" role="group" aria-label="Mode">
        ${MODES.map((m) => `<button type="button" class="${m.id === mode ? "active" : ""}" data-mode="${m.id}">${m.id}<small>shipping</small></button>`).join("")}
      </div>
      <p class="date-state">${MODES.find((m) => m.id === mode).note}</p>
      <label class="cost-field ship-field"><span>${mode === "Air" ? "Airline / forwarder" : mode === "Sea" ? "Shipping line / forwarder" : "Transport company"}</span>
        <input type="text" id="carrierInput" maxlength="100" value="${safe(s.carrier || "")}"></label>
      <label class="cost-field ship-field"><span>${mode === "Air" ? "Air shipping document no. (air waybill)" : mode === "Sea" ? "Sea shipping document no. (bill of lading)" : "Delivery note no."} <small>optional</small></span>
        <input type="text" id="trackingInput" maxlength="80" value="${safe(s.trackingNo || "")}"></label>
      <div class="plan-dates">
        <label class="cost-field"><span>Destination</span><input type="text" id="destinationInput" maxlength="120" value="${safe(s.destination || o.buyerCountry || "")}"></label>
        <label class="cost-field"><span>Ship date</span><input type="date" id="shipDateInput" min="${o.orderDate}" max="${todayText()}" value="${todayText()}"></label>
      </div>
      <div class="quote-actions">
        <p class="form-message" id="panelMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="shipBtn">Ship ${s.pieces} pcs</button>
      </div>`
    : `<p class="date-state">Pack the order first.</p><p class="form-message" id="panelMessage" role="status"></p>`}`;

  el("pcsInput").addEventListener("input", drawPackPreview);
  el("kgInput").addEventListener("input", drawPackPreview);
  el("packBtn").addEventListener("click", pack);
  if (el("shipBtn")) el("shipBtn").addEventListener("click", ship);
  drawPackPreview();
}

// How many cartons the settings give (same sums as the server)
function drawPackPreview() {
  const pcs = Math.floor(Number(el("pcsInput").value) || 0);
  const perPiece = Number(el("kgInput").value) || 0;
  if (pcs < 1 || perPiece <= 0) {
    el("packPreview").textContent = "Enter pieces per carton and the weight of one piece.";
    return;
  }
  const cartons = current.sizes.reduce((sum, s) => sum + Math.ceil(s.exportPieces / pcs), 0);
  const weight = exportTotal() * perPiece + cartons * current.emptyCartonKg;
  el("packPreview").textContent = `${cartons} cartons, one size each · about ${kg(weight)} in total · a full carton weighs ${kg(pcs * perPiece + current.emptyCartonKg)}`;
}

el("shipPanel").addEventListener("click", (event) => {
  const button = event.target.closest("[data-mode]");
  if (!button || button.dataset.mode === mode) return;
  // keep what was typed while the labels change
  const typed = { carrier: el("carrierInput").value, tracking: el("trackingInput").value,
                  destination: el("destinationInput").value, date: el("shipDateInput").value };
  mode = button.dataset.mode;
  drawPanel();
  el("carrierInput").value = typed.carrier;
  el("trackingInput").value = typed.tracking;
  el("destinationInput").value = typed.destination;
  el("shipDateInput").value = typed.date;
});

function showPanelMessage(text) {
  el("panelMessage").className = "form-message fail";
  el("panelMessage").textContent = text;
}

async function post(url, body, button) {
  button.disabled = true;
  try {
    const response = await fetch(url, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadOrders();
      const o = orders.find((x) => x.id === current.id);
      if (o && !TABS.find((t) => t.name === tab).has(o)) { tab = TABS.find((t) => t.name !== "All" && t.has(o)).name; drawTabs(); drawList(); }
      await selectOrder(current.id);
      showToast(result.message);
      return;
    }
    showPanelMessage(result.message);
  } catch (error) {
    showPanelMessage("Can't reach the server. Please try again.");
  }
  button.disabled = false;
}

function pack() {
  const pcsPerCarton = Math.floor(Number(el("pcsInput").value) || 0);
  const kgPerPiece = Number(el("kgInput").value) || 0;
  if (pcsPerCarton < 1 || pcsPerCarton > 500) return showPanelMessage("Pieces per carton must be from 1 to 500.");
  if (kgPerPiece <= 0 || kgPerPiece > 10) return showPanelMessage("Weight per piece must be above 0 and at most 10 kg.");
  if (current.shipment && current.shipment.cartons.length && !confirm("Repack? The current packing list is replaced.")) return;
  post(`/api/merch/shipments/${current.id}/pack`, { pcsPerCarton, kgPerPiece }, el("packBtn"));
}

function ship() {
  const body = {
    mode,
    carrier: el("carrierInput").value.trim(),
    trackingNo: el("trackingInput").value.trim(),
    destination: el("destinationInput").value.trim(),
    shipDate: el("shipDateInput").value,
  };
  if (body.carrier.length < 2) return showPanelMessage("Enter the carrier or forwarder.");
  if (body.destination.length < 2) return showPanelMessage("Enter where the goods are going.");
  if (!body.shipDate) return showPanelMessage("Pick the ship date.");
  const s = current.shipment;
  if (!confirm(`Ship ${current.poNumber}: ${s.pieces} pcs in ${s.cartons.length} cartons by ${mode}? The order moves to Shipped, the buyer sees it and the invoice is issued.`)) return;
  post(`/api/merch/shipments/${current.id}/ship`, body, el("shipBtn"));
}

function deliver() {
  const deliveredDate = el("deliveredInput").value;
  if (!deliveredDate) return showPanelMessage("Pick the date it arrived.");
  if (!confirm(`Mark ${current.poNumber} delivered? This completes the order.`)) return;
  post(`/api/merch/shipments/${current.id}/deliver`, { deliveredDate }, el("deliverBtn"));
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}

// ---------- Start ----------
async function loadOrders() {
  const response = await fetch("/api/merch/shipments");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startMerchandiserPage("shipments");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  const chosen = orders.find((o) => o.id === selectedId) || orders.find(TABS[0].has) || orders.find(TABS[1].has) || orders.find(TABS[2].has) || orders[0];
  if (chosen) {
    tab = TABS.find((t) => t.name !== "All" && t.has(chosen)).name;
    drawTabs();
    drawList();
    selectOrder(chosen.id);
  } else {
    el("shipDetail").innerHTML = `<div class="empty"><p>No orders to ship yet. Orders appear here once quality inspection is done.</p></div>`;
    el("shipPanel").innerHTML = "";
  }
}

startPage();
