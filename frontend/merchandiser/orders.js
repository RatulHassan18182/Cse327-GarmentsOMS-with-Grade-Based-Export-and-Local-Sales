// =========================================================
// GarmentsOMS: Purchase orders (Merchandiser)
//   GET  /api/merch/orders                       every buyer's orders
//   GET  /api/merch/orders/{id}                  one order + buyer + sizes + status history
//   POST /api/merch/orders/{id}/advance          move the order one step on
//   PUT  /api/merch/orders/{id}/delivery-date    change the delivery date
// (backend/merchandiser/MerchandiserController.cpp)
//
// Three columns: orders | the order and the buyer | next step, delivery date, steps.
// The steps themselves are in ../shared/order-view.js.
// Opening orders.html#5 selects order 5; orders.html#inquiry-17 the order made from inquiry 17.
// =========================================================

const el = (id) => document.getElementById(id);

// "Active" = everything not delivered yet; the other tabs are one step each
const TABS = [
  { name: "Active",        label: "Active",        has: (o) => o.status !== "Closed" && o.status !== "Cancelled" },
  { name: "Confirmed",     label: "Confirmed",     has: (o) => o.status === "Confirmed" },
  { name: "Sampling",      label: "Sampling",      has: (o) => o.status === "Sampling" },
  { name: "In Production", label: "In production", has: (o) => o.status === "In Production" },
  { name: "Inspected",     label: "Quality checked", has: (o) => o.status === "Inspected" },
  { name: "Shipped",       label: "Shipped",       has: (o) => o.status === "Shipped" },
  { name: "Closed",        label: "Delivered",     has: (o) => o.status === "Closed" },
  { name: "Cancelled",     label: "Cancelled",     has: (o) => o.status === "Cancelled" },
];

// What moving to each step means (shown on the button panel)
const STEP_MEANING = {
  "Sampling":      "Start making the sample for the buyer to approve.",
  "In Production": "The sample is approved: cutting and sewing start.",
  "Inspected":     "Production is done and the quality check passed.",
  "Shipped":       "The goods have left the factory.",
  "Closed":        "The buyer has received the goods. This finishes the order.",
};

let orders = [];
let tab = "Active";
let selectedId = null;
let current = null;   // the order that is open (full details)

const stepLabel = (status) => ORDER_LABELS[status] || status;
const badge = (status) => badgeHtml(status, ORDER_LABELS);

// Late = the delivery date has passed but the goods have not shipped
const isLate = (o) => o.deliveryDate && !["Shipped", "Closed", "Cancelled"].includes(o.status) && daysUntil(o.deliveryDate) < 0;

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.label}<span>${orders.filter(t.has).length}</span>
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
  return orders.filter((o) => inTab(o) &&
    (!words || o.styleName.toLowerCase().includes(words) || o.buyerName.toLowerCase().includes(words) ||
     o.poNumber.toLowerCase().includes(words)));
}

function drawList() {
  const items = visibleOrders();
  if (items.length === 0) {
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No orders yet. They appear when a buyer accepts a quotation."}</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => `
    <button type="button" class="inq-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(o.styleName)}</strong></span>
        <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)}</span>
        <span class="inq-meta">${o.quantity} pcs · ${o.deliveryDate ? "due " + niceDate(o.deliveryDate) : "no date"}${isLate(o) ? ' · <b class="late">late</b>' : ""}</span>
        ${tab === "Active" ? badge(o.status) : ""}
      </span>
    </button>`).join("");
}

el("orderList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectOrder(Number(card.dataset.id));
});

// "#5" = order 5, "#inquiry-17" = the order made from inquiry 17 (null if there is none)
function orderFromAddress() {
  const hash = location.hash.slice(1);
  const found = hash.startsWith("inquiry-")
    ? orders.find((o) => o.inquiryId === Number(hash.slice(8)))
    : orders.find((o) => o.id === Number(hash));
  return found ? found.id : null;
}

window.addEventListener("hashchange", () => {
  const id = orderFromAddress();
  if (id && id !== selectedId) selectOrder(id);
});

// ---------- One order ----------
async function selectOrder(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("orderDetail").innerHTML = el("actionPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("orderDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("actionPanel").innerHTML = "";
      return;
    }
    current = result.order;
    drawDetail();
    drawActionPanel();
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

function drawDetail() {
  const o = current;
  const buyer = o.buyer;
  const garment = GARMENTS[o.garment] || {};
  const contact = [
    buyer.contactPerson && `<span>${safe(buyer.contactPerson)}</span>`,
    buyer.email && `<a href="mailto:${safe(buyer.email)}">${safe(buyer.email)}</a>`,
    buyer.phone && `<a href="${safe(telHref(buyer.phone))}">${safe(buyer.phone)}</a>`,
  ].filter(Boolean).join("");

  el("orderDetail").innerHTML = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="chip-dot" style="background:${safe(o.colorHex)}" title="${safe(o.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badge(o.status)}
        <h2>${safe(o.styleName)}</h2>
        <p>${safe(o.poNumber)} · ordered ${niceDate(o.orderDate)}</p>
      </div>
    </div>

    <div class="buyer-box">
      ${personAvatarHtml(buyer.companyName, buyer.photo, "mini")}
      <div class="buyer-box-text">
        <div><small>Buyer</small><strong>${safe(buyer.companyName)}</strong>${buyer.country ? `<em>${safe(buyer.country)}</em>` : ""}</div>
        <div class="buyer-contact">${contact || "<span>No contact details yet</span>"}</div>
      </div>
    </div>

    <div class="detail-columns">
      <div class="detail-section">
        <h4>Garment</h4>
        <dl class="detail-spec">
          <div><dt>Garment</dt><dd>${garmentName(o.garment)}</dd></div>
          <div><dt>Fabric</dt><dd>${labelOf(FABRICS, o.fabric)}</dd></div>
          <div><dt>Colour</dt><dd>${safe(o.colorName)}</dd></div>
        </dl>
      </div>
      <div class="detail-section">
        <h4>Order</h4>
        <dl class="detail-spec">
          <div><dt>Style no.</dt><dd>${safe(o.styleNo)}</dd></div>
          <div><dt>Price</dt><dd>${taka(o.unitPrice)} / pc</dd></div>
          <div><dt>Total</dt><dd>${taka(o.total)}</dd></div>
        </dl>
      </div>
    </div>

    ${orderDesignHtml(o.id)}

    <div class="detail-section">
      <h4>Sizes <small>${o.quantity} pcs ordered · ${o.toMake} to make</small></h4>
      <div class="size-chips">${o.sizes.map((s) => `<span><strong>${safe(s.size)}</strong>${s.quantity}${s.extra ? ` <small>+${s.extra} spare</small>` : ""}</span>`).join("")}</div>
      ${o.extra ? `<p class="date-state">The factory makes ${o.extra} spare pieces (about 5% per size) in case some turn out faulty.
        The buyer gets and pays for ${o.quantity}; perfect spares are sold in the surplus shop.</p>` : ""}
    </div>

    <a class="btn btn-outline quote-link" href="inquiries.html#${o.inquiryId}">See the design &amp; printing (inquiry #${o.inquiryId})</a>`;
}

// ---------- Next step, delivery date, steps ----------
function deliveryState(o) {
  if (o.status === "Cancelled") return "Cancelled: no delivery.";
  if (o.status === "Closed") return "Delivered.";
  if (o.status === "Shipped") return "Shipped.";
  if (!o.deliveryDate) return "No date yet: agree one with the buyer.";
  const days = daysUntil(o.deliveryDate);
  if (days < 0) return `<b class="late">${-days} ${-days === 1 ? "day" : "days"} late</b>`;
  return days === 0 ? "Due today." : `${days} ${days === 1 ? "day" : "days"} left.`;
}

function todayText() {
  const d = new Date();
  return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0");
}

function drawActionPanel() {
  const o = current;
  const shipped = o.status === "Shipped" || o.status === "Closed" || o.status === "Cancelled";

  // Production needs a sample the buyer approved (the server checks this too)
  const needsSample = o.nextStatus === "In Production" && !o.samples.some((s) => s.status === "Approved");
  // "Inspected" needs every piece graded by the QC inspector (the server checks this too)
  const needsQc = o.nextStatus === "Inspected" && o.graded < o.toMake;
  const blocked = needsSample || needsQc;
  // Shipping and delivery are recorded on the Shipments page (cartons, carrier, dates)
  const viaShipments = o.nextStatus === "Shipped" || o.nextStatus === "Closed";
  const next = o.nextStatus
    ? `<div class="next-step">
         <span>Now: <strong>${stepLabel(o.status)}</strong></span>
         <p>Next: <strong>${stepLabel(o.nextStatus)}</strong>. ${STEP_MEANING[o.nextStatus]}
           ${needsSample ? `<b class="wait">Waiting for the buyer to approve a sample.</b>` : ""}
           ${needsQc ? `<b class="wait">Waiting for quality inspection: ${o.graded} of ${o.toMake} pieces graded.</b>` : ""}</p>
       </div>`
    : o.status === "Cancelled" ? cancelNoteHtml(o) : `<p class="order-note">This order is finished.</p>`;

  // The order's samples (made from Sampling until shipping)
  const canAddSample = ["Sampling", "In Production", "Inspected"].includes(o.status);
  const sampleLabels = { Pending: "Being made", Submitted: "With buyer", Approved: "Approved", Rejected: "Rejected" };
  const samples = o.samples.length || canAddSample ? `
    <p class="quote-sub">Samples</p>
    ${o.samples.length ? `<ul class="mini-samples">${o.samples.map((s) => `
      <li><a href="samples.html#${s.id}"><strong>${safe(s.type)}</strong>${badgeHtml(s.status, sampleLabels)}</a></li>`).join("")}</ul>`
      : `<p class="date-state">No samples yet.</p>`}
    ${canAddSample ? `<a class="add-link" href="samples.html#new-${o.id}">+ New sample</a>` : ""}` : "";

  // All six steps, top to bottom: done ones say when and who, the rest what they mean
  const reached = {};
  o.history.forEach((h) => (reached[h.status] = h));
  const now = o.status === "Cancelled"   // a cancelled order: the last step it reached
    ? Math.max(0, ...ORDER_STEPS.map((s, i) => (reached[s.status] ? i + 1 : 0)))
    : ORDER_STEPS.findIndex((s) => s.status === o.status);
  const steps = ORDER_STEPS.map((step, i) => {
    const h = reached[step.status];
    const state = i < now || o.status === "Closed" ? "done" : i === now && o.status !== "Cancelled" ? "current" : "";
    const note = h ? `${niceDate(h.changedAt)} ${safe(h.changedAt.slice(11))} · ${safe(h.changedBy)}` : step.note;
    return `<li class="${state}"><span class="dot"></span><div><strong>${step.label}</strong><small>${note}</small></div></li>`;
  }).join("");

  el("actionPanel").innerHTML = `
    <h3>Progress</h3>
    ${next}

    <p class="quote-sub">Delivery date</p>
    <div class="date-row">
      <input type="date" id="deliveryInput" value="${o.deliveryDate}" min="${todayText()}" ${shipped ? "disabled" : ""}>
      <button type="button" class="btn btn-outline" id="saveDateBtn" ${shipped ? "disabled" : ""}>Save</button>
    </div>
    <p class="date-state">${deliveryState(o)}</p>

    ${samples}

    ${qualityHtml(o)}

    <p class="quote-sub">Steps</p>
    <ol class="step-list">${steps}</ol>

    <div class="quote-actions">
      <p class="form-message" id="actionMessage" role="status"></p>
      ${viaShipments
        ? `<a class="btn btn-dark btn-wide" href="shipments.html#${o.id}">${o.nextStatus === "Shipped" ? "Pack and ship" : "Mark delivered"} on Shipments</a>`
        : o.nextStatus ? `<button type="button" class="btn btn-dark btn-wide" id="advanceBtn" ${blocked ? "disabled" : ""}>Move to ${stepLabel(o.nextStatus)}</button>` : ""}
      ${o.canCancel ? `<button type="button" class="link-btn danger" id="cancelOrderBtn">Cancel this order</button>` : ""}
    </div>`;

  if (el("advanceBtn")) el("advanceBtn").addEventListener("click", advance);
  if (el("cancelOrderBtn")) el("cancelOrderBtn").addEventListener("click", openCancelBox);
  el("saveDateBtn").addEventListener("click", saveDate);
}

// ---------- Cancel an order (before it ships) ----------
function openCancelBox() {
  el("cancelReason").value = "";
  el("cancelMessage").textContent = "";
  el("cancelTitle").textContent = `Cancel ${current.poNumber}?`;
  el("cancelBox").showModal();
}

el("cancelKeep").addEventListener("click", () => el("cancelBox").close());
el("cancelForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const reason = el("cancelReason").value.trim();
  if (reason.length < 5) {
    el("cancelMessage").className = "form-message fail";
    el("cancelMessage").textContent = "Say why the order is cancelled (the buyer sees it).";
    return;
  }
  el("cancelSend").disabled = true;
  try {
    const response = await fetch(`/api/merch/orders/${current.id}/cancel`, {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ reason }),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (!result.ok) {
      el("cancelMessage").className = "form-message fail";
      el("cancelMessage").textContent = result.message;
      return;
    }
    el("cancelBox").close();
    showToast(result.message);
    await loadOrders();
    await selectOrder(current.id);
  } catch (error) {
    el("cancelMessage").className = "form-message fail";
    el("cancelMessage").textContent = "Can't reach the server. Please try again.";
  } finally {
    el("cancelSend").disabled = false;
  }
});

// Quality: how far the QC inspector is, and the grades so far (A1 = export, the rest = local shop)
function qualityHtml(o) {
  if (o.graded === 0 && o.status !== "In Production") return "";
  const grades = ["A1", "A2", "B", "C"].filter((g) => o.gradeTotals[g]).map((g) =>
    `<span class="grade-chip grade-${g.toLowerCase()}">${g} <strong>${o.gradeTotals[g]}</strong></span>`).join("");
  const percent = Math.round((o.graded / o.toMake) * 100);
  return `
    <p class="quote-sub">Quality</p>
    <div class="qc-progress"><span style="width:${percent}%"></span></div>
    <p class="date-state">${o.graded} of ${o.toMake} pieces graded${o.graded ? ` · ${o.gradeTotals.A1 || 0} for export` : ""}</p>
    ${grades ? `<div class="grade-chips">${grades}</div>` : ""}`;
}

function showMessage(text) {
  el("actionMessage").className = "form-message fail";
  el("actionMessage").textContent = text;
}

// Sends a change; null = not logged in any more (the page is leaving)
async function sendChange(method, url, body) {
  const response = await fetch(url, {
    method,
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(body),
  });
  if (response.status === 401) { location.replace("/auth/login.html"); return null; }
  return response.json();
}

async function advance() {
  const o = current;
  if (!confirm(`Move ${o.poNumber} to "${stepLabel(o.nextStatus)}"? The buyer will see this step.`)) return;

  el("advanceBtn").disabled = true;
  try {
    // currentStatus tells the server which step we saw, so one click = one step
    const result = await sendChange("POST", `/api/merch/orders/${o.id}/advance`, { currentStatus: o.status });
    if (!result) return;
    if (result.ok) return reloadAfterChange(result.message);
    showMessage(result.message);
  } catch (error) {
    showMessage("Can't reach the server. Please try again.");
  }
  el("advanceBtn").disabled = false;
}

async function saveDate() {
  const date = el("deliveryInput").value;
  if (!date) return showMessage("Pick a date first.");
  if (date === current.deliveryDate) return showMessage("That is already the delivery date.");

  el("saveDateBtn").disabled = true;
  try {
    const result = await sendChange("PUT", `/api/merch/orders/${current.id}/delivery-date`, { deliveryDate: date });
    if (!result) return;
    if (result.ok) return reloadAfterChange(result.message);
    showMessage(result.message);
  } catch (error) {
    showMessage("Can't reach the server. Please try again.");
  }
  el("saveDateBtn").disabled = false;
}

// After a change: refresh the list counts and the open order
async function reloadAfterChange(text) {
  await loadOrders();
  await selectOrder(current.id);
  showToast(text);
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3000);
}

// ---------- Start ----------
async function loadOrders() {
  const response = await fetch("/api/merch/orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startMerchandiserPage("orders");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  // Open the one from the address, otherwise the newest active one
  const active = orders.find((o) => o.status !== "Closed");
  selectedId = orderFromAddress() || (active || orders[0] || {}).id || null;
  const chosen = orders.find((o) => o.id === selectedId);
  if (chosen && chosen.status === "Closed") { tab = "Closed"; drawTabs(); drawList(); }

  if (selectedId) selectOrder(selectedId);
  else {
    el("orderDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

startPage();
