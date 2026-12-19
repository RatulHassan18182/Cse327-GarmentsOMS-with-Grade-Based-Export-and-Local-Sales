// =========================================================
// GarmentsOMS: Order materials / bill of materials (Merchandiser)
//   GET /api/merch/materials              every order with how far its materials are
//   GET /api/merch/orders/{id}/materials  the order's list + the store's materials to choose from
//   PUT /api/merch/orders/{id}/materials  save the list (replaces it)
// (backend/merchandiser/MerchandiserController.cpp, rules in backend/orders/OrderMaterialsService.cpp)
//
// The merchandiser writes what ONE piece needs (e.g. 0.22 kg jersey, 1 care label).
// Needed for the order = per piece x pieces x (1 + wastage %), rounded up.
// The store officer then issues it; production can only start cutting once all is issued.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "Needs a list",   has: (o) => o.canEdit && o.materials.lines === 0 },
  { name: "With the store", has: (o) => o.canEdit && o.materials.lines > 0 && !o.materials.complete },
  { name: "Given out",      has: (o) => o.materials.complete },
  { name: "All",            has: () => true },
];
// Same as the server: these units only come whole, so the total is rounded up to a whole number
const WHOLE_UNITS = ["pcs", "pc", "cone", "cones", "roll", "rolls", "set", "sets", "box", "boxes", "pair", "pairs", "dozen", "gross"];

let orders = [];
let tab = "Needs a list";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;     // the open order (from the list)
let catalog = [];       // the store's materials
let saved = [];         // the list as saved (with issued amounts)
let lines = [];         // the list being edited: { materialId, qtyPerPiece, wastagePct }
let dirty = false;      // unsaved changes?
let autoFilled = false; // the list was filled in automatically and is not saved yet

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
        <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)}</span>
        <span class="inq-meta">${o.toMake} pcs to make</span>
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

window.addEventListener("beforeunload", (event) => {
  if (dirty) event.preventDefault();
});

// ---------- One order ----------
async function selectOrder(id) {
  if (dirty && id !== selectedId && !confirm("The materials list has unsaved changes. Leave without saving?")) return;
  selectedId = id;
  current = orders.find((o) => o.id === id);
  history.replaceState(null, "", "#" + id);
  drawList();
  el("bomPanel").innerHTML = el("summaryPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch(`/api/merch/orders/${id}/materials`);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("bomPanel").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("summaryPanel").innerHTML = "";
      return;
    }
    catalog = result.catalog;
    saved = result.lines;
    current.materials = result.status;
    lines = saved.map((l) => ({ materialId: l.materialId, qtyPerPiece: l.qtyPerPiece, wastagePct: l.wastagePct }));
    dirty = false;
    // No list yet: start from the ready-made one for this garment (not saved until "Save")
    autoFilled = saved.length === 0 && result.suggested && result.suggested.length > 0 && current.canEdit;
    if (autoFilled) {
      lines = result.suggested.map((l) => ({ ...l }));   // not "dirty": just looking at it doesn't need a warning
    }
    drawBom();
    drawSummary();
  } catch (error) {
    el("bomPanel").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("summaryPanel").innerHTML = "";
  }
}

const materialOf = (id) => catalog.find((m) => m.id === id);
const savedLine = (id) => saved.find((l) => l.materialId === id);

// Needed for the whole order, rounded up like the server does
function neededFor(line) {
  const m = materialOf(line.materialId);
  if (!m) return 0;
  const raw = (line.qtyPerPiece || 0) * current.toMake * (1 + (line.wastagePct || 0) / 100);
  return WHOLE_UNITS.includes(m.unit) ? Math.ceil(raw - 1e-6) : Math.ceil(raw * 1000 - 1e-6) / 1000;
}

// ---------- The list of what one piece needs ----------
function materialOptions(selected) {
  // Switched-off materials only show when the order already uses them
  const usable = catalog.filter((m) => m.isActive || m.id === selected);
  const groups = ["Fabric", "Trim", "Packaging", "Other"].map((category) => {
    const items = usable.filter((m) => m.category === category);
    return items.length ? `<optgroup label="${category}">${items.map((m) =>
      `<option value="${m.id}" ${m.id === selected ? "selected" : ""}>${safe(m.name)} (${safe(m.unit)})</option>`).join("")}</optgroup>` : "";
  }).join("");
  return `<option value="0">Choose a material…</option>${groups}`;
}

function drawBom() {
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
        <p>${safe(o.poNumber)} · ${safe(o.buyerName)} · ${garmentName(o.garment)}, ${labelOf(FABRICS, o.fabric)}, ${safe(o.colorName)}</p>
        <p><strong>${o.toMake} pieces to make</strong> (${o.quantity} ordered + ${o.extra} spare)</p>
      </div>
    </div>`;

  // Past production: show the list, no editing
  if (!o.canEdit) {
    const rows = saved.map((l) => `
      <tr><td class="left">${safe(l.name)}</td><td>${qty(l.qtyPerPiece)} ${safe(l.unit)}</td><td>${qty(l.wastagePct)}%</td>
          <td>${qty(l.needed)} ${safe(l.unit)}</td><td>${qty(l.issued)} ${safe(l.unit)}</td></tr>`).join("");
    el("bomPanel").innerHTML = `${head}
      <div class="detail-section">
        <h4>Materials</h4>
        ${saved.length ? `<table class="size-table line-table">
          <thead><tr><th class="left">Material</th><th>Per piece</th><th>Extra for waste</th><th>Needed</th><th>Given out</th></tr></thead>
          <tbody>${rows}</tbody></table>` : `<p class="muted">No materials were listed for this order.</p>`}
        <p class="date-state">This order is past production, so its materials list is closed.</p>
      </div>`;
    return;
  }

  el("bomPanel").innerHTML = `${head}
    <div class="detail-section">
      <h4>What one piece needs <small>${lines.length}</small></h4>
      ${autoFilled ? `<p class="order-note">Filled in automatically for a ${garmentName(o.garment).toLowerCase()} in ${labelOf(FABRICS, o.fabric)}.
        Check the amounts, change anything you need, then press <strong>Save materials list</strong>.</p>` : ""}
      <div class="line-head bom"><span>Per piece</span><span>Extra for waste</span><span>For the order</span><span></span></div>
      <div id="bomRows"></div>
      <button type="button" class="mini-link" id="addBomBtn">+ add material</button>
      <p class="date-state">"Extra for waste" covers cloth lost when cutting and pieces spoiled in sewing: usually 3–8% for fabric, 2–3% for small parts.
        Totals in pcs, cones and rolls are rounded up to whole units.</p>
      <div class="quote-actions">
        <p class="form-message" id="bomMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="saveBomBtn">Save materials list</button>
      </div>
    </div>`;

  el("addBomBtn").addEventListener("click", () => {
    lines.push({ materialId: 0, qtyPerPiece: 0, wastagePct: 0 });
    dirty = true;
    drawRows();
  });
  el("saveBomBtn").addEventListener("click", saveBom);
  drawRows();
}

function drawRows() {
  el("bomRows").innerHTML = lines.length ? lines.map((line, i) => {
    const m = materialOf(line.materialId);
    const was = savedLine(line.materialId);
    const issued = was && was.issued > 0 ? `<small class="issued-note">${qty(was.issued)} given out</small>` : "";
    return `
      <div class="line-row bom" data-line="${i}">
        <select data-field="materialId" aria-label="Material">${materialOptions(line.materialId)}</select>
        <label class="unit-input"><input type="number" min="0" step="any" data-field="qtyPerPiece" value="${line.qtyPerPiece || ""}" aria-label="Per piece"><span>${m ? safe(m.unit) : ""}</span></label>
        <label class="unit-input"><input type="number" min="0" max="50" step="0.5" data-field="wastagePct" value="${line.wastagePct || ""}" placeholder="0" aria-label="Extra for waste"><span>%</span></label>
        <span class="line-total"><strong data-needed>${m ? qty(neededFor(line)) + " " + safe(m.unit) : "–"}</strong>${issued}</span>
        <button type="button" class="remove-row" data-remove="${i}" aria-label="Remove">×</button>
      </div>`;
  }).join("") : `<p class="date-state">No materials yet. Add the fabric first, then thread, labels and packing.</p>`;
  drawSummary();
}

el("bomPanel").addEventListener("input", (event) => {
  const row = event.target.closest("[data-line]");
  if (!row || event.target.tagName === "SELECT") return;
  const line = lines[Number(row.dataset.line)];
  line[event.target.dataset.field] = Number(event.target.value) || 0;
  dirty = true;
  const m = materialOf(line.materialId);
  row.querySelector("[data-needed]").textContent = m ? `${qty(neededFor(line))} ${m.unit}` : "–";
  drawSummary();
});

el("bomPanel").addEventListener("change", (event) => {
  const row = event.target.closest("[data-line]");
  if (!row || event.target.dataset.field !== "materialId") return;
  lines[Number(row.dataset.line)].materialId = Number(event.target.value);
  dirty = true;
  drawRows();
});

el("bomPanel").addEventListener("click", (event) => {
  const remove = event.target.closest("[data-remove]");
  if (!remove) return;
  const line = lines[Number(remove.dataset.remove)];
  const was = savedLine(line.materialId);
  if (was && was.issued > 0) {
    showBomMessage(`${was.name} was already given out for this order, so it must stay on the list.`);
    return;
  }
  lines.splice(Number(remove.dataset.remove), 1);
  dirty = true;
  drawRows();
});

function showBomMessage(text) {
  el("bomMessage").className = "form-message fail";
  el("bomMessage").textContent = text;
}

async function saveBom() {
  if (lines.length === 0) return showBomMessage("Add at least one material.");
  if (lines.some((l) => !l.materialId)) return showBomMessage("Please choose a material on every line.");
  if (lines.some((l) => !(l.qtyPerPiece > 0))) return showBomMessage("Every material needs an amount per piece above 0.");
  if (lines.some((l) => l.wastagePct < 0 || l.wastagePct > 50)) return showBomMessage("Extra for waste must be from 0 to 50%.");
  if (new Set(lines.map((l) => l.materialId)).size !== lines.length) return showBomMessage("A material is on two lines. Put it on one.");

  el("saveBomBtn").disabled = true;
  try {
    const response = await fetch(`/api/merch/orders/${current.id}/materials`, {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ lines }),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      dirty = false;
      await loadOrders();
      await selectOrder(current.id);
      showToast(result.message);
      return;
    }
    showBomMessage(result.message);
  } catch (error) {
    showBomMessage("Can't reach the server. Please try again.");
  }
  el("saveBomBtn").disabled = false;
}

// ---------- Totals, cost and the store's progress ----------
function drawSummary() {
  const o = current;
  const chosen = lines.filter((l) => materialOf(l.materialId));
  const cost = chosen.reduce((sum, l) => sum + neededFor(l) * materialOf(l.materialId).unitPrice, 0);
  const s = o.materials;

  const progress = saved.length ? saved.map((l) => {
    const percent = l.needed ? Math.min(100, Math.round((l.issued / l.needed) * 100)) : 0;
    return `
      <div class="stage-bar">
        <div class="stage-bar-head"><strong>${safe(l.name)}</strong><small>${qty(l.issued)} / ${qty(l.needed)} ${safe(l.unit)}</small></div>
        <div class="qc-progress"><span style="width:${percent}%"></span></div>
      </div>`;
  }).join("") : `<p class="date-state">Nothing saved yet. The store sees the list once you save it.</p>`;

  el("summaryPanel").innerHTML = `
    <h3>Material cost <small>at store prices</small></h3>
    <div class="quote-price">
      <span>For ${o.toMake} pieces</span>
      <strong>${taka(cost)}</strong>
      <span>${taka(o.toMake ? cost / o.toMake : 0)} per piece${dirty ? " · not saved yet" : ""}</span>
    </div>

    <h3 class="second">Store progress ${materialsTagHtml(s)}</h3>
    ${progress}
    <p class="date-state">${s.complete
      ? "Everything is given out. The production manager can start cutting."
      : "Production can start cutting once the store has given out every material in full."}</p>`;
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
  const response = await fetch("/api/merch/materials");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startMerchandiserPage("materials");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  const chosen = orders.find((o) => o.id === selectedId) || orders.find(TABS[0].has) || orders.find(TABS[1].has) || orders[0];
  if (!orders.some(TABS[0].has)) tab = orders.some(TABS[1].has) ? "With the store" : "All";
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) tab = "All";
    drawTabs();
    drawList();
    selectOrder(chosen.id);
  } else {
    el("bomPanel").innerHTML = `<div class="empty"><p>No orders yet. Orders appear here once a buyer accepts a quotation.</p></div>`;
    el("summaryPanel").innerHTML = "";
  }
}

startPage();
