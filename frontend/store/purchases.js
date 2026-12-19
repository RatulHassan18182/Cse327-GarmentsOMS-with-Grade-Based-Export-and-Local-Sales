// =========================================================
// GarmentsOMS: Purchases (Store Officer)
//   GET  /api/store/purchases               every purchase
//   GET  /api/store/purchases/{id}          one purchase with its lines
//   POST /api/store/purchases               place a new purchase
//   POST /api/store/purchases/{id}/receive  it arrived: every line goes into stock
//   POST /api/store/purchases/{id}/cancel   it won't come
//   GET  /api/store/materials               materials and suppliers for the form
// (backend/store/StoreController.cpp)
//
// Ordered -> Received (stock goes up) or Ordered -> Cancelled.
// Open "purchases.html#new-5" to start a purchase of material 5 (the Stock page's "Buy more"),
// or "#new-5-120-3" for 120 units of material 5 for order 3 (the Order materials page's "Buy").
// =========================================================

const el = (id) => document.getElementById(id);

const LABELS = { Ordered: "On the way", Received: "Received", Cancelled: "Cancelled" };
const TABS = [
  { name: "On the way", has: (p) => p.status === "Ordered" },
  { name: "Received",   has: (p) => p.status === "Received" },
  { name: "Cancelled",  has: (p) => p.status === "Cancelled" },
  { name: "All",        has: () => true },
];

let purchases = [];
let materials = [];
let suppliers = [];
let tab = "On the way";
let selectedId = null;
let current = null;
let lines = [];          // lines of the new purchase: { materialId, quantity, unitPrice }
let forPoId = 0;         // the garment order the new purchase is for (0 = general stock)

// "#new-5" or "#new-5-120-3" -> { materialId: 5, quantity: 120, poId: 3 }
function newLinkParts(hash) {
  const [materialId, quantity, poId] = hash.slice(4).split("-").map(Number);
  return { materialId: materialId || 0, quantity: quantity || 0, poId: poId || 0 };
}

function todayText() {
  const now = new Date();
  return new Date(now.getTime() - now.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
}

// Expected date that has passed while the purchase is still on the way
const isOverdue = (p) => p.status === "Ordered" && p.expectedDate && p.expectedDate < todayText();

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${purchases.filter(t.has).length}</span>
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

function visiblePurchases() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  return purchases.filter((p) => inTab(p) && (!words ||
    [p.number, p.supplierName, p.materialsText, p.poNumber].some((text) => text.toLowerCase().includes(words))));
}

function drawList() {
  const items = visiblePurchases();
  if (items.length === 0) {
    el("purchaseList").innerHTML = `<div class="empty"><p>${purchases.length ? "No purchases here." : "No purchases yet. Order materials with New purchase."}</p></div>`;
    return;
  }
  el("purchaseList").innerHTML = items.map((p) => {
    let when = `ordered ${niceDate(p.orderDate)}`;
    if (p.status === "Received") when = `received ${niceDate(p.receivedDate)}`;
    else if (isOverdue(p)) when = `<span class="late">expected ${niceDate(p.expectedDate)}</span>`;
    else if (p.status === "Ordered" && p.expectedDate) when = `expected ${niceDate(p.expectedDate)}`;
    return `
      <button type="button" class="inq-card buyer-card ${p.id === selectedId ? "active" : ""}" data-id="${p.id}">
        <span class="buyer-avatar">${safe(initials(p.supplierName))}</span>
        <span class="inq-main">
          <span class="inq-title"><strong>${safe(p.number)}</strong>${badgeHtml(p.status, LABELS)}</span>
          <span class="inq-meta">${safe(p.supplierName)} · ${taka(p.total)}${p.poNumber ? " · for " + safe(p.poNumber) : ""}</span>
          <span class="inq-meta one-line">${safe(p.materialsText)}</span>
          <span class="inq-meta">${when}</span>
        </span>
      </button>`;
  }).join("");
}

el("purchaseList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectPurchase(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const hash = location.hash.slice(1);
  if (hash.startsWith("new-")) return openPurchaseBox(newLinkParts(hash));
  const id = Number(hash);
  if (id && id !== selectedId && purchases.some((p) => p.id === id)) selectPurchase(id);
});

// ---------- One purchase ----------
async function selectPurchase(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("purchaseDetail").innerHTML = el("actionPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/store/purchases/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("purchaseDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("actionPanel").innerHTML = "";
      return;
    }
    current = result.purchase;
    drawDetail();
    drawActions();
  } catch (error) {
    el("purchaseDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

function drawDetail() {
  const p = current;
  const rows = p.lines.map((l) => `
    <tr>
      <td class="left"><a href="stock.html#${l.materialId}">${safe(l.materialName)}</a></td>
      <td>${qty(l.quantity)} ${safe(l.unit)}</td>
      <td>${taka(l.unitPrice)}</td>
      <td><strong>${taka(l.quantity * l.unitPrice)}</strong></td>
    </tr>`).join("");

  const facts = [
    `<div><dt>Supplier</dt><dd><a href="suppliers.html#${p.supplierId}">${safe(p.supplierName)}</a></dd></div>`,
    p.poNumber && `<div><dt>For order</dt><dd><a href="issues.html#${p.poId}">${safe(p.poNumber)}</a></dd></div>`,
    `<div><dt>Ordered</dt><dd>${niceDate(p.orderDate)} · ${safe(p.createdBy)}</dd></div>`,
    p.expectedDate && `<div><dt>Expected</dt><dd class="${isOverdue(p) ? "late" : ""}">${niceDate(p.expectedDate)}</dd></div>`,
    p.receivedDate && `<div><dt>Received</dt><dd>${niceDate(p.receivedDate)} · ${safe(p.receivedBy)}</dd></div>`,
    p.note && `<div><dt>Note</dt><dd>${safe(p.note)}</dd></div>`,
  ].filter(Boolean).join("");

  el("purchaseDetail").innerHTML = `
    <div class="detail-top">
      <span class="buyer-avatar big">${safe(initials(p.supplierName))}</span>
      <div class="detail-head">
        ${badgeHtml(p.status, LABELS)}
        <h2>${safe(p.number)}</h2>
        <p>${plural(p.lines.length, "material")} from ${safe(p.supplierName)}</p>
      </div>
    </div>

    <div class="stat-tiles">
      <div class="wide"><span>Purchase total</span><strong>${taka(p.total)}</strong>
        <small>${p.status === "Received" ? "in stock since " + niceDate(p.receivedDate) : p.status === "Cancelled" ? "cancelled: nothing reached the store" : "not in stock yet"}</small></div>
    </div>

    <div class="detail-section">
      <h4>Materials</h4>
      <table class="size-table line-table">
        <thead><tr><th class="left">Material</th><th>Quantity</th><th>Price</th><th>Total</th></tr></thead>
        <tbody>${rows}</tbody>
        <tfoot><tr><td class="left" colspan="3">Total</td><td><strong>${taka(p.total)}</strong></td></tr></tfoot>
      </table>
    </div>

    <div class="detail-section">
      <h4>Details</h4>
      <dl class="detail-spec">${facts}</dl>
    </div>`;
}

function drawActions() {
  const p = current;
  if (p.status !== "Ordered") {
    el("actionPanel").innerHTML = `
      <h3>${p.status === "Received" ? "Received" : "Cancelled"}</h3>
      <p class="order-note">${p.status === "Received"
        ? `All ${plural(p.lines.length, "material")} went into stock on ${niceDate(p.receivedDate)}. Each one's stock history shows "Purchase ${safe(p.number)}".`
        : "This purchase was cancelled. Nothing was added to stock."}</p>`;
    return;
  }

  el("actionPanel").innerHTML = `
    <h3>Arrived?</h3>
    <p class="date-state">Check the goods against the list, then mark the purchase received. Every material goes into stock.</p>
    <div class="plan-dates one">
      <label class="cost-field"><span>Received on</span>
        <input type="date" id="receivedInput" min="${p.orderDate}" max="${todayText()}" value="${todayText()}"></label>
    </div>
    <div class="quote-actions">
      <p class="form-message" id="actionMessage" role="status"></p>
      <button type="button" class="btn btn-dark btn-wide" id="receiveBtn">Mark received</button>
    </div>
    <button type="button" class="btn btn-outline btn-wide edit-btn" id="cancelBtn">Cancel purchase</button>`;

  el("receiveBtn").addEventListener("click", receivePurchase);
  el("cancelBtn").addEventListener("click", cancelPurchase);
}

function showActionMessage(text) {
  el("actionMessage").className = "form-message fail";
  el("actionMessage").textContent = text;
}

async function doAction(url, body, button) {
  button.disabled = true;
  try {
    const result = await sendJson(url, "POST", body);
    if (!result) return;
    if (result.ok) {
      await reloadAfterChange(result.message, current.id);
      return;
    }
    showActionMessage(result.message);
  } catch (error) {
    showActionMessage("Can't reach the server. Please try again.");
  }
  button.disabled = false;
}

function receivePurchase() {
  const receivedDate = el("receivedInput").value;
  if (!receivedDate) return showActionMessage("Please pick the date it arrived.");
  if (!confirm(`Mark ${current.number} received? ${plural(current.lines.length, "material")} will be added to stock.`)) return;
  doAction(`/api/store/purchases/${current.id}/receive`, { receivedDate }, el("receiveBtn"));
}

function cancelPurchase() {
  if (!confirm(`Cancel ${current.number}? This can't be undone.`)) return;
  doAction(`/api/store/purchases/${current.id}/cancel`, {}, el("cancelBtn"));
}

// ---------- New purchase ----------
const materialOf = (id) => materials.find((m) => m.id === id);

// Enough to bring the stock to twice its alert level; if that is already
// covered, one alert level's worth (at least 1)
function suggestedQuantity(m) {
  const want = m.reorderLevel * 2 - m.onHand - m.onOrder;
  return want > 0 ? Math.ceil(want) : Math.max(1, Math.ceil(m.reorderLevel));
}

function openPurchaseBox({ materialId = 0, quantity = 0, poId = 0 }) {
  const usable = suppliers.filter((s) => s.isActive);
  const start = materialId ? materialOf(materialId) : null;
  forPoId = poId;
  el("pForOrder").hidden = !poId;
  if (poId) {
    el("pForOrder").textContent = "For a garment order. It will be linked to the order.";
    fetch("/api/store/orders/" + poId).then((r) => r.json()).then((r) => {
      if (r.ok) el("pForOrder").textContent = `For order ${r.order.poNumber} (${r.order.styleName}). The purchase is linked to it.`;
    }).catch(() => {});
  }
  const supplierId = start && usable.some((s) => s.id === start.supplierId) ? start.supplierId : 0;

  el("pSupplier").innerHTML = `<option value="0">Choose a supplier…</option>` +
    usable.map((s) => `<option value="${s.id}" ${s.id === supplierId ? "selected" : ""}>${safe(s.name)}</option>`).join("");
  el("pExpected").min = todayText();
  el("pExpected").value = "";
  el("pNote").value = "";
  lines = start && start.isActive ? [{ materialId: start.id, quantity: quantity || suggestedQuantity(start), unitPrice: start.unitPrice }] : [];
  clearFormErrors(el("purchaseForm"), el("purchaseMessage"));
  drawLines();
  el("purchaseBox").showModal();
  if (location.hash.startsWith("#new")) history.replaceState(null, "", selectedId ? "#" + selectedId : location.pathname);
}

// Materials for a line: the chosen supplier's first, then the rest
function materialOptions(selected) {
  const supplierId = Number(el("pSupplier").value);
  const active = materials.filter((m) => m.isActive);
  const option = (m) => `<option value="${m.id}" ${m.id === selected ? "selected" : ""}>${safe(m.name)} (${safe(m.unit)})</option>`;
  const theirs = active.filter((m) => m.supplierId === supplierId);
  const others = active.filter((m) => m.supplierId !== supplierId);
  return `<option value="0">Choose…</option>` +
    (theirs.length ? `<optgroup label="From this supplier">${theirs.map(option).join("")}</optgroup>` : "") +
    `<optgroup label="${theirs.length ? "Other materials" : "Materials"}">${others.map(option).join("")}</optgroup>`;
}

function drawLines() {
  el("lineRows").innerHTML = lines.length ? lines.map((line, i) => {
    const m = materialOf(line.materialId);
    return `
      <div class="line-row" data-line="${i}">
        <select data-field="materialId" aria-label="Material">${materialOptions(line.materialId)}</select>
        <label class="unit-input"><input type="number" min="0" step="any" data-field="quantity" value="${line.quantity || ""}" aria-label="Quantity"><span>${m ? safe(m.unit) : ""}</span></label>
        <input type="number" min="0" step="0.01" data-field="unitPrice" value="${line.unitPrice ?? ""}" aria-label="Price per unit">
        <strong class="line-total">${taka((line.quantity || 0) * (line.unitPrice || 0))}</strong>
        <button type="button" class="remove-row" data-remove="${i}" aria-label="Remove">×</button>
      </div>`;
  }).join("") : `<p class="date-state">No materials yet: add the first one.</p>`;
  drawTotal();
}

function drawTotal() {
  el("pTotal").textContent = taka(lines.reduce((sum, l) => sum + (l.quantity || 0) * (l.unitPrice || 0), 0));
  document.querySelectorAll("[data-line]").forEach((row) => {
    const l = lines[Number(row.dataset.line)];
    row.querySelector(".line-total").textContent = taka((l.quantity || 0) * (l.unitPrice || 0));
  });
}

el("addLineBtn").addEventListener("click", () => {
  lines.push({ materialId: 0, quantity: 0, unitPrice: 0 });
  drawLines();
});

// A new supplier re-orders each line's material list (the choices stay)
el("pSupplier").addEventListener("change", drawLines);

el("lineRows").addEventListener("input", (event) => {
  const row = event.target.closest("[data-line]");
  if (!row || event.target.tagName === "SELECT") return;
  lines[Number(row.dataset.line)][event.target.dataset.field] = Number(event.target.value) || 0;
  drawTotal();
});

el("lineRows").addEventListener("change", (event) => {
  const row = event.target.closest("[data-line]");
  if (!row || event.target.dataset.field !== "materialId") return;
  const line = lines[Number(row.dataset.line)];
  const m = materialOf(Number(event.target.value));
  line.materialId = m ? m.id : 0;
  line.unitPrice = m ? m.unitPrice : 0;   // start from the material's usual price
  if (m && !line.quantity) line.quantity = suggestedQuantity(m);
  drawLines();
});

el("lineRows").addEventListener("click", (event) => {
  const remove = event.target.closest("[data-remove]");
  if (!remove) return;
  lines.splice(Number(remove.dataset.remove), 1);
  drawLines();
});

el("newPurchaseBtn").addEventListener("click", () => openPurchaseBox({}));
el("purchaseCancel").addEventListener("click", () => el("purchaseBox").close());

el("purchaseForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = el("purchaseForm");
  clearFormErrors(form, el("purchaseMessage"));
  const body = {
    supplierId: Number(el("pSupplier").value),
    poId: forPoId,
    expectedDate: el("pExpected").value,
    note: el("pNote").value.trim(),
    lines: lines.map((l) => ({ materialId: l.materialId, quantity: l.quantity, unitPrice: l.unitPrice })),
  };
  const fail = (field, message) => showFormError(form, el("purchaseMessage"), { field, message });
  if (!body.supplierId) return fail("supplierId", "Please choose a supplier.");
  if (body.lines.length === 0) return fail("lines", "Add at least one material.");
  if (body.lines.some((l) => !l.materialId)) return fail("lines", "Please choose a material on every line.");
  if (body.lines.some((l) => !(l.quantity > 0))) return fail("lines", "Every line needs a quantity above 0.");
  if (new Set(body.lines.map((l) => l.materialId)).size !== body.lines.length) return fail("lines", "A material is on two lines. Put it on one.");

  el("purchaseSave").disabled = true;
  try {
    const result = await sendJson("/api/store/purchases", "POST", body);
    if (!result) return;
    if (result.ok) {
      el("purchaseBox").close();
      tab = "On the way";
      await reloadAfterChange(result.message, result.id);
    } else {
      showFormError(form, el("purchaseMessage"), result);
    }
  } catch (error) {
    fail("", "Can't reach the server. Please try again.");
  }
  el("purchaseSave").disabled = false;
});

// ---------- Loading ----------
async function loadAll() {
  const [purchaseAnswer, materialAnswer] = await Promise.all([fetch("/api/store/purchases"), fetch("/api/store/materials")]);
  if (purchaseAnswer.status === 401 || materialAnswer.status === 401) return location.replace("/auth/login.html");
  const p = await purchaseAnswer.json();
  const m = await materialAnswer.json();
  if (!p.ok || !m.ok) throw new Error(p.message || m.message);
  purchases = p.purchases;
  materials = m.materials;
  suppliers = m.suppliers;
  drawTabs();
  drawList();
}

async function reloadAfterChange(text, id) {
  await loadAll();
  const p = purchases.find((x) => x.id === id);
  if (p && !TABS.find((t) => t.name === tab).has(p)) { tab = TABS.find((t) => t.name !== "All" && t.has(p)).name; drawTabs(); drawList(); }
  await selectPurchase(id);
  showToast(text);
}

async function startPage() {
  await startStorePage("purchases");
  try {
    await loadAll();
  } catch (error) {
    el("purchaseList").innerHTML = `<div class="empty"><p>Could not load purchases. Please refresh the page.</p></div>`;
    return;
  }

  const hash = location.hash.slice(1);
  const wanted = Number(hash);
  const chosen = purchases.find((p) => p.id === wanted) || purchases.find((p) => p.status === "Ordered") || purchases[0];
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) { tab = "All"; drawTabs(); drawList(); }
    selectPurchase(chosen.id);
  } else {
    el("purchaseDetail").innerHTML = `<div class="empty"><p>No purchases yet. Order materials from a supplier with New purchase.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
  if (hash.startsWith("new-")) openPurchaseBox(newLinkParts(hash));
}

startPage();
