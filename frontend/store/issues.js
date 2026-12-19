// =========================================================
// GarmentsOMS: Order materials (Store Officer)
//   GET  /api/store/orders                 every order with how far its materials are
//   GET  /api/store/orders/{id}            each material: needed, issued, in stock, on order
//   POST /api/store/orders/{id}/issue      issue one material { materialId, quantity }
//   POST /api/store/orders/{id}/issue-all  issue everything still needed, as far as the stock goes
// (backend/store/StoreController.cpp, rules in backend/orders/OrderMaterialsService.cpp)
//
// The merchandiser writes the list; the store gives the materials out (stock goes down,
// recorded against the order). Production can only start cutting once everything is issued.
// Short of something? "Buy" opens a purchase for the missing amount, linked to the order.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "To give out",  has: (o) => o.canIssue && o.materials.lines > 0 && !o.materials.complete },
  { name: "Waiting for list", has: (o) => o.canIssue && o.materials.lines === 0 },
  { name: "Given out",    has: (o) => o.materials.complete },
  { name: "All",          has: () => true },
];
const WHOLE_UNITS = ["pcs", "pc", "cone", "cones", "roll", "rolls", "set", "sets", "box", "boxes", "pair", "pairs", "dozen", "gross"];

let orders = [];
let tab = "To give out";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;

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

function drawList() {
  const items = visibleOrders();
  if (items.length === 0) {
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No orders yet."}</p></div>`;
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
        <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)} · ${o.toMake} pcs to make</span>
        ${materialsTagHtml(o.materials)}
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
  el("issuePanel").innerHTML = el("actionPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/store/orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("issuePanel").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("actionPanel").innerHTML = "";
      return;
    }
    current = result.order;
    drawIssuePanel();
    drawActionPanel();
  } catch (error) {
    el("issuePanel").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

// What can be issued right now: what is still needed, as far as the stock goes
function canGive(l) {
  let give = Math.min(l.remaining, l.onHand);
  if (WHOLE_UNITS.includes(l.unit)) give = Math.floor(give + 1e-6);
  return Math.max(0, Math.round(give * 1000) / 1000);
}
// Missing even after the purchases on the way arrive
const shortfall = (l) => Math.max(0, Math.ceil((l.remaining - l.onHand - l.onOrder) * 1000) / 1000);

function materialCard(l) {
  const o = current;
  const percent = l.needed ? Math.min(100, Math.round((l.issued / l.needed) * 100)) : 0;
  const done = l.remaining <= 0;
  const give = canGive(l);
  const short = shortfall(l);
  const buyQty = WHOLE_UNITS.includes(l.unit) ? Math.ceil(short) : short;

  let action = "";
  if (done) {
    action = `<p class="mat-done">✓ All given out</p>`;
  } else if (o.canIssue) {
    action = `
      <div class="issue-row">
        <label class="unit-input"><input type="number" min="0" step="any" max="${give}" value="${give || ""}" data-qty="${l.materialId}" ${give ? "" : "disabled"} aria-label="Quantity to issue"><span>${safe(l.unit)}</span></label>
        <button type="button" class="btn btn-dark" data-issue="${l.materialId}" ${give ? "" : "disabled"}>Give out</button>
        ${short > 0 ? `<a class="btn btn-outline" href="purchases.html#new-${l.materialId}-${buyQty}-${o.id}">Buy ${qty(buyQty)}</a>` : ""}
      </div>
      ${give === 0 ? `<p class="date-state">${l.onOrder > 0 ? "None in stock; " + qty(l.onOrder) + " " + safe(l.unit) + " is on order." : "None in stock. Buy it first."}</p>` : ""}`;
  }

  return `
    <li class="mat-card ${done ? "done" : ""}">
      <div class="stage-bar-head"><strong>${safe(l.name)}</strong><small>${qty(l.issued)} / ${qty(l.needed)} ${safe(l.unit)} given out</small></div>
      <div class="qc-progress"><span style="width:${percent}%"></span></div>
      <div class="mat-facts">
        <span>Per piece <strong>${qty(l.qtyPerPiece)} ${safe(l.unit)}</strong>${l.wastagePct ? ` + ${qty(l.wastagePct)}%` : ""}</span>
        <span>Still to give out <strong>${qty(l.remaining)}</strong></span>
        <span>In stock <strong class="${!done && l.onHand < l.remaining ? "late" : ""}">${qty(l.onHand)}</strong></span>
        ${l.onOrder ? `<span>On order <strong>${qty(l.onOrder)}</strong></span>` : ""}
      </div>
      ${action}
    </li>`;
}

function drawIssuePanel() {
  const o = current;
  const garment = GARMENTS[o.garment] || {};
  const head = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="chip-dot" style="background:${safe(o.colorHex)}" title="${safe(o.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badgeHtml(o.status, ORDER_LABELS)}
        <h2>${safe(o.styleName)}</h2>
        <p>${safe(o.poNumber)} · ${safe(o.buyerName)} · ${o.toMake} pcs to make</p>
        <p>${materialsTagHtml(o.materials)}</p>
      </div>
    </div>`;

  if (o.lines.length === 0) {
    el("issuePanel").innerHTML = `${head}
      <div class="detail-section"><p class="order-note">The merchandiser hasn't listed this order's materials yet. They appear here once the list is saved.</p></div>`;
    return;
  }

  const offList = o.offList.length ? `
    <div class="detail-section">
      <h4>Given out but no longer on the list</h4>
      <ul class="mini-list">${o.offList.map((x) => `<li><a href="stock.html#${x.materialId}"><span><strong>${safe(x.name)}</strong></span><span class="mini-qty">${qty(x.issued)} ${safe(x.unit)}</span></a></li>`).join("")}</ul>
    </div>` : "";

  el("issuePanel").innerHTML = `${head}
    <div class="detail-section">
      <h4>Materials <small>${o.materials.issuedLines} of ${o.materials.lines} given out</small></h4>
      ${o.canIssue ? "" : `<p class="date-state">This order is past production; nothing more can be given out.</p>`}
      <ul class="mat-list">${o.lines.map(materialCard).join("")}</ul>
    </div>
    ${offList}`;
}

el("issuePanel").addEventListener("click", (event) => {
  const button = event.target.closest("[data-issue]");
  if (!button) return;
  const materialId = Number(button.dataset.issue);
  const line = current.lines.find((l) => l.materialId === materialId);
  const quantity = Number(document.querySelector(`[data-qty="${materialId}"]`).value);
  if (!(quantity > 0)) return showToast("Enter how much to give out.");
  if (quantity > line.remaining + 1e-6) return showToast(`Only ${qty(line.remaining)} ${line.unit} is still needed.`);
  if (quantity > line.onHand + 1e-6) return showToast(`Only ${qty(line.onHand)} ${line.unit} in stock.`);
  if (!confirm(`Give ${qty(quantity)} ${line.unit} of ${line.name} to production for ${current.poNumber}? It leaves the store.`)) return;
  doIssue(`/api/store/orders/${current.id}/issue`, { materialId, quantity }, button);
});

function drawActionPanel() {
  const o = current;
  const s = o.materials;
  if (o.lines.length === 0) {
    el("actionPanel").innerHTML = `<h3>Give materials to production</h3><p class="date-state">Waiting for the merchandiser's list.</p>`;
    return;
  }
  const open = o.lines.filter((l) => l.remaining > 0);
  const ready = open.filter((l) => canGive(l) > 0);
  const short = open.filter((l) => shortfall(l) > 0);

  el("actionPanel").innerHTML = `
    <h3>Give materials to production ${materialsTagHtml(s)}</h3>
    ${s.complete
      ? `<p class="order-note">Everything is given out. The production manager can start cutting.</p>`
      : !o.canIssue
        ? `<p class="date-state">This order is past production.</p>`
        : `
      <p class="date-state">${ready.length
        ? `${ready.length} of ${open.length} open materials can be issued from stock now.`
        : "None of the open materials is in stock."}</p>
      <div class="quote-actions">
        <p class="form-message" id="actionMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="issueAllBtn" ${ready.length ? "" : "disabled"}>Give out everything in stock</button>
      </div>
      ${short.length ? `
        <h3 class="second">To buy <small>${short.length}</small></h3>
        <ul class="mini-list">${short.map((l) => {
          const buyQty = WHOLE_UNITS.includes(l.unit) ? Math.ceil(shortfall(l)) : shortfall(l);
          return `<li><a href="purchases.html#new-${l.materialId}-${buyQty}-${o.id}">
            <span><strong>${safe(l.name)}</strong><small>missing after purchases on the way</small></span>
            <span class="mini-qty late">${qty(buyQty)} ${safe(l.unit)}</span></a></li>`;
        }).join("")}</ul>
        <p class="date-state">A purchase made from here is linked to ${safe(o.poNumber)}.</p>` : ""}`}`;

  if (el("issueAllBtn")) el("issueAllBtn").addEventListener("click", () => {
    if (!confirm(`Issue everything ${current.poNumber} still needs, as far as the stock goes?`)) return;
    doIssue(`/api/store/orders/${current.id}/issue-all`, {}, el("issueAllBtn"));
  });
}

async function doIssue(url, body, button) {
  button.disabled = true;
  try {
    const result = await sendJson(url, "POST", body);
    if (!result) return;
    if (result.ok) {
      await loadOrders();
      await selectOrder(current.id);
      showToast(result.message);
      return;
    }
    showToast(result.message);
  } catch (error) {
    showToast("Can't reach the server. Please try again.");
  }
  button.disabled = false;
}

// ---------- Start ----------
async function loadOrders() {
  const response = await fetch("/api/store/orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startStorePage("issues");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  const chosen = orders.find((o) => o.id === selectedId) || orders.find(TABS[0].has) || orders.find(TABS[1].has) || orders[0];
  if (!orders.some(TABS[0].has)) tab = orders.some(TABS[1].has) ? "Waiting for list" : "All";
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) tab = "All";
    drawTabs();
    drawList();
    selectOrder(chosen.id);
  } else {
    el("issuePanel").innerHTML = `<div class="empty"><p>No orders yet. Orders appear here once a buyer accepts a quotation.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

startPage();
