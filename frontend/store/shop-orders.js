// =========================================================
// GarmentsOMS: Shop orders (Store Officer) — pack and deliver the surplus shop's orders
//   GET  /api/store/shop-orders                 every shop order (+ the courier list)
//   GET  /api/store/shop-orders/{id}            one order: picking list, address, payments
//   POST /api/store/shop-orders/{id}/dispatch   { courier, trackingCode }  ("" = the system makes one)
//   POST /api/store/shop-orders/{id}/in-transit
//   POST /api/store/shop-orders/{id}/deliver    cash on delivery: the cash was collected
//   POST /api/store/shop-orders/{id}/cancel     { reason }  the customer sees it
// (backend/store/StoreController.cpp, rules in backend/shop/FulfilmentService.cpp)
// =========================================================

const el = (id) => document.getElementById(id);

const isReady = (o) => o.deliveryStatus === "Pending" && (o.status === "Paid" || (o.status === "Pending" && o.paymentMethod === "COD"));
const TABS = [
  { name: "To pack",             has: (o) => o.status !== "Cancelled" && isReady(o) },
  { name: "Waiting for payment", has: (o) => o.status === "Pending" && o.paymentMethod !== "COD" && o.deliveryStatus === "Pending" },
  { name: "On the way",          has: (o) => o.status !== "Cancelled" && ["Dispatched", "In Transit"].includes(o.deliveryStatus) },
  { name: "Delivered",           has: (o) => o.deliveryStatus === "Delivered" },
  { name: "Cancelled",           has: (o) => o.status === "Cancelled" },
  { name: "All",                 has: () => true },
];
const PAY_TEXT = { COD: "Cash on delivery", bKash: "bKash", Nagad: "Nagad", Card: "Card" };

let orders = [];
let couriers = [];
let tab = "To pack";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;

function stateOf(o) {
  if (o.status === "Cancelled") return `<span class="badge badge-closed">Cancelled</span>`;
  if (o.deliveryStatus === "Delivered") return `<span class="badge badge-delivered">Delivered</span>`;
  if (o.deliveryStatus === "In Transit") return `<span class="badge badge-shipped">In transit</span>`;
  if (o.deliveryStatus === "Dispatched") return `<span class="badge badge-shipped">Sent out</span>`;
  if (isReady(o)) return `<span class="badge badge-ordered">To pack</span>`;
  return `<span class="badge badge-pending">Unpaid</span>`;
}

const payText = (o) => o.paymentMethod === "COD"
  ? (o.status === "Completed" ? "Cash collected" : "Cash on delivery")
  : (o.status === "Paid" || o.status === "Completed" ? `Paid by ${PAY_TEXT[o.paymentMethod] || o.paymentMethod}` : `Unpaid (${PAY_TEXT[o.paymentMethod] || o.paymentMethod})`);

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
    [o.number, o.recipientName, o.customerName, o.phone, o.district, o.trackingCode].some((t) => (t || "").toLowerCase().includes(words))));
}

function drawList() {
  const items = visibleOrders();
  if (!items.length) {
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No shop orders yet."}</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => `
    <button type="button" class="inq-card buyer-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
      <span class="buyer-avatar">${safe(initials(o.recipientName))}</span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(o.number)}</strong>${stateOf(o)}</span>
        <span class="inq-meta">${safe(o.recipientName)} · ${safe(o.district)}</span>
        <span class="inq-meta">${o.pieces} ${o.pieces === 1 ? "piece" : "pieces"} · ${taka(o.total)} · ${payText(o)}</span>
        ${o.deliveryType === "Express" && o.deliveryStatus === "Pending" && o.status !== "Cancelled" ? `<span class="review-tag">Express</span>` : ""}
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
  el("orderDetail").innerHTML = el("actionPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;
  try {
    const response = await fetch("/api/store/shop-orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;
    if (!result.ok) {
      el("orderDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("actionPanel").innerHTML = "";
      return;
    }
    current = result.order;
    drawDetail();
    drawActions();
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

function drawDetail() {
  const o = current;
  // The picking list: where each piece is in the surplus stock
  const picks = o.lines.map((l) => `
    <tr class="${l.active ? "" : "gone"}">
      <td class="left"><span class="pick-dot" style="background:${safe(l.colorHex)}"></span>${safe(l.colorName)} ${garmentName(l.garment)}</td>
      <td><strong>${safe(l.size)}</strong></td>
      <td><span class="grade-chip grade-${l.grade.toLowerCase()}">${l.grade}</span></td>
      <td>${safe(l.styleNo)}<small>${safe(l.poNumber)}</small></td>
      <td>${taka(l.price)}</td>
    </tr>`).join("");
  const payments = o.payments.map((p) => `
    <li><div class="batch-head"><strong>${PAY_TEXT[p.method] || p.method} · ${taka(p.amount)}</strong>
      <span class="badge ${p.status === "Success" ? "badge-paid" : p.status === "Failed" ? "badge-closed" : "badge-pending"}">${p.status === "Success" ? "Paid" : p.status === "Failed" ? "Failed" : "At delivery"}</span></div>
      <p class="batch-defects">${niceDate(p.createdAt.slice(0, 10))} ${p.createdAt.slice(11)}${p.accountHint ? " · " + safe(p.accountHint) : ""}${p.txnRef ? " · ID " + safe(p.txnRef) : ""}${p.failureReason ? " · " + safe(p.failureReason) : ""}</p></li>`).join("");

  el("orderDetail").innerHTML = `
    <div class="detail-top">
      <span class="buyer-avatar big">${safe(initials(o.recipientName))}</span>
      <div class="detail-head">
        ${stateOf(o)}
        <h2>${safe(o.number)}</h2>
        <p>Ordered ${niceDate(o.orderedAt.slice(0, 10))} ${o.orderedAt.slice(11)} by ${safe(o.customerName)} · ${o.deliveryType} delivery</p>
      </div>
    </div>
    ${o.status === "Cancelled" ? `<p class="rejected-note waiting-note">Cancelled ${o.cancelledAt ? niceDate(o.cancelledAt.slice(0, 10)) : ""}${o.cancelReason ? ": " + safe(o.cancelReason) : ""}. The pieces went back to the shop.</p>` : ""}

    <div class="detail-section">
      <h4>Picking list <small>${o.lines.filter((l) => l.active).length} pieces</small></h4>
      <table class="size-table line-table pick-table">
        <thead><tr><th class="left">Piece</th><th>Size</th><th>Grade</th><th>Style / PO</th><th>Price</th></tr></thead>
        <tbody>${picks}</tbody>
      </table>
    </div>

    <div class="detail-section">
      <h4>Deliver to</h4>
      <dl class="detail-spec contact-spec">
        <div><dt>Receiver</dt><dd>${safe(o.recipientName)}</dd></div>
        <div><dt>Phone</dt><dd><a href="${safe(telHref(o.phone))}">${safe(o.phone)}</a></dd></div>
        <div><dt>Address</dt><dd class="address">${safe(o.address)}</dd></div>
        <div><dt>District</dt><dd>${safe(o.district)}</dd></div>
        ${o.courier ? `<div><dt>Courier</dt><dd>${safe(o.courier)}</dd></div>` : ""}
        ${o.trackingCode ? `<div><dt>Tracking code</dt><dd>${safe(o.trackingCode)}</dd></div>` : ""}
        ${o.dispatchedAt ? `<div><dt>Sent out</dt><dd>${niceDate(o.dispatchedAt.slice(0, 10))} ${o.dispatchedAt.slice(11)}</dd></div>` : ""}
        ${o.deliveredAt ? `<div><dt>Delivered</dt><dd>${niceDate(o.deliveredAt.slice(0, 10))} ${o.deliveredAt.slice(11)}</dd></div>` : ""}
      </dl>
    </div>

    <div class="detail-section">
      <h4>Money</h4>
      <dl class="detail-spec">
        <div><dt>Items</dt><dd>${taka(o.subtotal)}</dd></div>
        <div><dt>VAT</dt><dd>${taka(o.vat)}</dd></div>
        <div><dt>Delivery</dt><dd>${taka(o.deliveryCharge + o.expressFee)}</dd></div>
        <div><dt>Total</dt><dd>${taka(o.total)}</dd></div>
      </dl>
      ${payments ? `<ul class="batch-list pay-list">${payments}</ul>` : ""}
    </div>`;
}

// ---------- What the store officer can do now ----------
function drawActions() {
  const o = current;
  const cash = o.paymentMethod === "COD" && o.status === "Pending";
  const cancelBlock = (label, note) => `
    <h3 class="work-title">${label}</h3>
    <p class="date-state">${note}</p>
    <label class="cost-field ship-field"><span>Reason <small>the customer sees this</small></span>
      <input type="text" id="reasonInput" maxlength="255" placeholder="e.g. Customer refused the parcel"></label>
    <button type="button" class="btn btn-outline btn-wide edit-btn" id="cancelBtn">${label}</button>`;
  let html;

  if (o.status === "Cancelled") {
    html = `<h3>Cancelled</h3><p class="date-state">Nothing more to do.</p>`;
  } else if (o.deliveryStatus === "Delivered") {
    html = `<h3>Delivered</h3><p class="order-note">${safe(o.number)} reached ${safe(o.recipientName)}${o.deliveredAt ? " on " + niceDate(o.deliveredAt.slice(0, 10)) : ""}. ${o.paymentMethod === "COD" ? "The cash was collected." : ""} The order is complete.</p>`;
  } else if (o.deliveryStatus === "Dispatched" || o.deliveryStatus === "In Transit") {
    html = `
      <h3>On the way</h3>
      <p class="date-state">${safe(o.courier)} · tracking <strong>${safe(o.trackingCode)}</strong></p>
      <div class="quote-actions">
        <p class="form-message" id="actionMessage" role="status"></p>
        ${o.deliveryStatus === "Dispatched" ? `<button type="button" class="btn btn-outline btn-wide" id="transitBtn">Mark in transit</button>` : ""}
        <button type="button" class="btn btn-dark btn-wide" id="deliverBtn">${cash ? `Delivered · ${taka(o.total)} cash collected` : "Mark delivered"}</button>
      </div>
      ${cash ? cancelBlock("Returned to store", "The courier brought it back (refused or not reachable). The pieces go back on sale.") : ""}`;
  } else if (isReady(o)) {
    html = `
      <h3>Pack and send out ${o.deliveryType === "Express" ? `<small>Express</small>` : ""}</h3>
      <p class="date-state">Pick the pieces on the list, pack them, then hand the parcel to the courier.
        ${cash ? `The courier collects <strong>${taka(o.total)}</strong> in cash.` : ""}</p>
      <label class="cost-field ship-field"><span>Courier</span>
        <select id="courierSelect"><option value="">Choose…</option>${couriers.map((c) => `<option>${safe(c)}</option>`).join("")}</select></label>
      <label class="cost-field ship-field"><span>Tracking code <small>leave empty to make one</small></span>
        <input type="text" id="trackingInput" maxlength="60" placeholder="From the courier's receipt"></label>
      <div class="quote-actions">
        <p class="form-message" id="actionMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="dispatchBtn">Send out</button>
      </div>
      ${cancelBlock("Cancel order", "Only if the order can't be sent. The pieces go back on sale.")}`;
  } else {
    // Unpaid online order: it holds pieces until paid or cancelled
    html = `
      <h3>Waiting for payment</h3>
      <p class="date-state">The customer chose ${safe(PAY_TEXT[o.paymentMethod] || o.paymentMethod)} but hasn't paid. The pieces are held for them.</p>
      ${cancelBlock("Cancel and release pieces", "If the customer won't pay, cancel to put the pieces back on sale.")}`;
  }
  el("actionPanel").innerHTML = html;

  if (el("dispatchBtn")) el("dispatchBtn").addEventListener("click", () => {
    const courier = el("courierSelect").value;
    if (!courier) return showActionMessage("Choose the courier.");
    act("dispatch", { courier, trackingCode: el("trackingInput").value.trim() }, el("dispatchBtn"));
  });
  if (el("transitBtn")) el("transitBtn").addEventListener("click", () => act("in-transit", {}, el("transitBtn")));
  if (el("deliverBtn")) el("deliverBtn").addEventListener("click", () => {
    if (!confirm(cash ? `Delivered and ${taka(o.total)} cash collected for ${o.number}?` : `Mark ${o.number} delivered?`)) return;
    act("deliver", {}, el("deliverBtn"));
  });
  if (el("cancelBtn")) el("cancelBtn").addEventListener("click", () => {
    const reason = el("reasonInput").value.trim();
    if (reason.length < 3) return showToast("Write the reason; the customer will see it.");
    if (!confirm(`Cancel ${o.number}? Its pieces go back on sale.`)) return;
    act("cancel", { reason }, el("cancelBtn"));
  });
}

function showActionMessage(text) {
  if (!el("actionMessage")) return showToast(text);
  el("actionMessage").className = "form-message fail";
  el("actionMessage").textContent = text;
}

async function act(action, body, button) {
  button.disabled = true;
  try {
    const result = await sendJson(`/api/store/shop-orders/${current.id}/${action}`, "POST", body);
    if (!result) return;
    if (!result.ok) {
      showActionMessage(result.message);
      button.disabled = false;
      return;
    }
    await loadOrders();
    const o = orders.find((x) => x.id === current.id);
    if (o && !TABS.find((t) => t.name === tab).has(o)) { tab = TABS.find((t) => t.name !== "All" && t.has(o)).name; drawTabs(); drawList(); }
    await selectOrder(current.id);
    showToast(result.message);
  } catch (error) {
    showActionMessage("Can't reach the server. Please try again.");
    button.disabled = false;
  }
}

// ---------- Start ----------
async function loadOrders() {
  const response = await fetch("/api/store/shop-orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  couriers = result.couriers;
  drawTabs();
  drawList();
}

async function startPage() {
  await startStorePage("shop-orders");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load shop orders. Please refresh the page.</p></div>`;
    return;
  }
  const chosen = orders.find((o) => o.id === selectedId) || orders.find(TABS[0].has) || orders.find(TABS[2].has) || orders[0];
  if (chosen) {
    tab = TABS.find((t) => t.name !== "All" && t.has(chosen)).name;
    drawTabs();
    drawList();
    selectOrder(chosen.id);
  } else {
    el("orderDetail").innerHTML = `<div class="empty"><p>No shop orders yet. They appear here when customers check out in the surplus shop.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

startPage();
