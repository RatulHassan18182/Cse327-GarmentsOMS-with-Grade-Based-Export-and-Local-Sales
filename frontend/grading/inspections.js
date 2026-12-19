// =========================================================
// GarmentsOMS: Quality inspections (QC Inspector)
//   GET  /api/qc/orders                    orders in production (and ones already inspected)
//   GET  /api/qc/orders/{id}               sizes, grades so far, past batches, grades and defect lists
//   POST /api/qc/orders/{id}/inspections   grade a new batch
// (backend/grading/InspectionController.cpp)
//
// How grading works: the inspector checks a batch of finished pieces and only
// writes down the DEFECTS found (e.g. "Open seam, size M, 6 pieces"). Each defect
// suggests a grade (A2, B or C) the inspector can change. Every other piece in the
// batch is A1: export quality. A1 goes to the buyer; A2/B/C go to the local shop.
// Only pieces the production manager has recorded as finished can be graded.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "To inspect", has: (o) => o.status === "In Production" },
  { name: "Inspected",  has: (o) => o.status !== "In Production" },
  { name: "All",        has: () => true },
];
const GRADE_ORDER = ["A1", "A2", "B", "C"];

let orders = [];
let tab = "To inspect";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;      // the open order (full details)
let defectLines = [];    // the defect lines of the batch being graded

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
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No orders in production yet."}</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => {
    const percent = Math.round((o.graded / o.toMake) * 100);
    return `
      <button type="button" class="inq-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
        <span class="inq-thumb">
          <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
          <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
        </span>
        <span class="inq-main">
          <span class="inq-title"><strong>${safe(o.styleName)}</strong></span>
          <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)}</span>
          <span class="inq-meta">${o.graded} of ${o.toMake} pcs graded</span>
          <span class="qc-progress small"><span style="width:${percent}%"></span></span>
        </span>
      </button>`;
  }).join("");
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
  el("orderDetail").innerHTML = el("batchPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/qc/orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("orderDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("batchPanel").innerHTML = "";
      return;
    }
    current = result.order;
    defectLines = [];
    drawDetail();
    drawBatchPanel();
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("batchPanel").innerHTML = "";
  }
}

function gradeChips(counts) {
  return GRADE_ORDER.filter((g) => counts[g]).map((g) =>
    `<span class="grade-chip grade-${g.toLowerCase()}">${g} <strong>${counts[g]}</strong></span>`).join("");
}

function drawDetail() {
  const o = current;
  const garment = GARMENTS[o.garment] || {};
  const percent = Math.round((o.graded / o.toMake) * 100);
  const exportPieces = o.gradeTotals.A1 || 0;

  const sizes = o.sizes.map((s) => `
    <tr><td><strong>${safe(s.size)}</strong></td><td>${s.ordered}</td><td>${s.graded}</td>
        <td class="${s.ordered - s.graded ? "" : "done"}">${s.ordered - s.graded || "✓"}</td></tr>`).join("");

  const batches = o.inspections.length ? o.inspections.map((b) => {
    const defects = Object.entries(b.defects).map(([name, count]) => `${safe(name)} × ${count}`).join(", ");
    return `
      <li>
        <div class="batch-head"><strong>Batch ${safe(b.batchNo)}</strong><small>${niceDate(b.inspectedOn)} · ${safe(b.inspector)} · ${b.pieces} pcs</small></div>
        <div class="grade-chips">${gradeChips(b.grades)}</div>
        ${defects ? `<p class="batch-defects">${defects}</p>` : ""}
      </li>`;
  }).join("") : `<p class="muted">No batches checked yet.</p>`;

  // Grade legend: where each grade goes and its price share
  const legend = o.grades.map((g) => `
    <span><span class="grade-chip grade-${g.code.toLowerCase()}">${g.code}</span>
      ${safe(g.description)} · ${g.destination === "EXPORT" ? "export" : "local shop"} ${g.pricePercent}%</span>`).join("");

  el("orderDetail").innerHTML = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="chip-dot" style="background:${safe(o.colorHex)}" title="${safe(o.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badgeHtml(o.status, ORDER_LABELS)}
        <h2>${safe(o.styleName)}</h2>
        <p>${safe(o.poNumber)} · ${safe(o.buyerName)} · ${garmentName(o.garment)}, ${labelOf(FABRICS, o.fabric)}, ${safe(o.colorName)}</p>
      </div>
    </div>

    <div class="detail-section">
      <h4>Progress <small>${o.graded} of ${o.toMake} pcs graded · ${o.finished} finished by production</small></h4>
      <div class="qc-progress"><span style="width:${percent}%"></span></div>
      <div class="grade-chips">${gradeChips(o.gradeTotals)}</div>
      <p class="date-state">${o.toMake} pieces to grade: ${o.quantity} ordered + ${o.extra} spare (made in case some are faulty).</p>
      ${o.graded ? `<p class="date-state">${exportPieces} for export (${Math.round((exportPieces / o.graded) * 100)}% of graded) · ${o.graded - exportPieces} to the local shop</p>` : ""}
    </div>

    ${orderDesignHtml(o.id)}

    <div class="detail-section">
      <h4>Sizes</h4>
      <table class="size-table">
        <thead><tr><th>Size</th><th>To grade</th><th>Graded</th><th>Left</th></tr></thead>
        <tbody>${sizes}</tbody>
      </table>
    </div>

    <div class="detail-section">
      <h4>Batches <small>${o.inspections.length}</small></h4>
      <ul class="batch-list">${batches}</ul>
    </div>

    <div class="detail-section">
      <h4>Grades</h4>
      <div class="grade-legend">${legend}</div>
    </div>`;
}

// ---------- Grade a new batch ----------
const left = (s) => s.ordered - s.graded;

function drawBatchPanel() {
  const o = current;
  const remaining = o.sizes.reduce((sum, s) => sum + left(s), 0);
  const ready = Math.max(0, o.finished - o.graded);   // finished by production, not graded yet

  if (o.canInspect && remaining > 0 && ready === 0) {
    el("batchPanel").innerHTML = `
      <h3>New batch <small>${remaining} pcs left</small></h3>
      <p class="order-note">No finished pieces are waiting. Batches can be graded once the production manager records finished pieces (${o.finished} of ${o.toMake} finished so far).</p>`;
    return;
  }
  if (!o.canInspect || remaining === 0) {
    el("batchPanel").innerHTML = `
      <h3>New batch</h3>
      ${remaining === 0
        ? `<p class="order-note">All ${o.toMake} pieces are graded. The merchandiser can now mark the order as inspected.</p>`
        : `<p class="muted">This order is ${safe((ORDER_LABELS[o.status] || o.status).toLowerCase())}; inspection is closed.</p>`}`;
    return;
  }

  el("batchPanel").innerHTML = `
    <h3>New batch <small>${ready} finished pcs waiting</small></h3>

    <p class="quote-sub">Pieces in this batch ${ready >= remaining ? `<button type="button" class="mini-link" id="fillAllBtn">all that's left</button>` : ""}</p>
    <div class="batch-sizes">
      ${o.sizes.filter((s) => left(s) > 0).map((s) => `
        <label class="cost-field">
          <span>${safe(s.size)}<small>${left(s)} left</small></span>
          <input type="number" min="0" max="${left(s)}" step="1" data-size="${s.poItemId}" value="">
        </label>`).join("")}
    </div>

    <p class="quote-sub">Defects found <button type="button" class="mini-link" id="addDefectBtn">+ add defect</button></p>
    <div id="defectRows"></div>

    <div class="batch-result" id="batchResult"></div>

    <div class="quote-actions">
      <p class="form-message" id="batchMessage" role="status"></p>
      <button type="button" class="btn btn-dark btn-wide" id="saveBatchBtn">Save inspection</button>
    </div>`;

  if (el("fillAllBtn")) el("fillAllBtn").addEventListener("click", () => {
    document.querySelectorAll("[data-size]").forEach((input) => {
      input.value = left(o.sizes.find((s) => s.poItemId === Number(input.dataset.size)));
    });
    drawDefectRows();
    drawResult();
  });
  el("addDefectBtn").addEventListener("click", addDefect);
  el("saveBatchBtn").addEventListener("click", saveBatch);
  document.querySelectorAll("[data-size]").forEach((input) => input.addEventListener("input", () => { drawDefectRows(); drawResult(); }));
  drawDefectRows();
  drawResult();
}

// Pieces per size typed into the batch boxes (only sizes with pieces)
function batchSizes() {
  return [...document.querySelectorAll("[data-size]")]
    .map((input) => ({ poItemId: Number(input.dataset.size), quantity: Math.max(0, Math.floor(Number(input.value) || 0)) }))
    .filter((s) => s.quantity > 0);
}

const sizeName = (poItemId) => (current.sizes.find((s) => s.poItemId === poItemId) || {}).size || "";

function addDefect() {
  const sizes = batchSizes();
  if (sizes.length === 0) return showBatchMessage("First enter how many pieces of each size are in the batch.");
  const first = current.defectTypes[0];
  defectLines.push({ defectTypeId: first.id, poItemId: sizes[0].poItemId, pieces: 1, grade: first.suggestedGrade, remarks: "" });
  drawDefectRows();
  drawResult();
}

function drawDefectRows() {
  const sizes = batchSizes();
  // A size taken out of the batch takes its defect lines with it
  defectLines = defectLines.filter((line) => sizes.some((s) => s.poItemId === line.poItemId));

  const severities = ["Minor", "Major", "Critical"];
  const typeOptions = (selected) => severities.map((severity) => `
    <optgroup label="${severity}">
      ${current.defectTypes.filter((t) => t.severity === severity).map((t) =>
        `<option value="${t.id}" ${t.id === selected ? "selected" : ""}>${safe(t.name)}</option>`).join("")}
    </optgroup>`).join("");
  const gradeOptions = (selected) => current.grades.filter((g) => g.destination === "SURPLUS").map((g) =>
    `<option ${g.code === selected ? "selected" : ""}>${g.code}</option>`).join("");

  el("defectRows").innerHTML = defectLines.length ? defectLines.map((line, i) => `
    <div class="defect-row" data-row="${i}">
      <select data-field="defectTypeId" aria-label="Defect">${typeOptions(line.defectTypeId)}</select>
      <select data-field="poItemId" aria-label="Size">${sizes.map((s) =>
        `<option value="${s.poItemId}" ${s.poItemId === line.poItemId ? "selected" : ""}>${safe(sizeName(s.poItemId))}</option>`).join("")}</select>
      <input type="number" min="1" step="1" data-field="pieces" value="${line.pieces}" aria-label="Pieces">
      <select data-field="grade" aria-label="Grade">${gradeOptions(line.grade)}</select>
      <button type="button" class="remove-row" data-remove="${i}" aria-label="Remove">×</button>
      <input type="text" maxlength="255" data-field="remarks" value="${safe(line.remarks)}" placeholder="Remark (optional)" class="defect-remark">
    </div>`).join("")
    : `<p class="date-state">No defects: every piece in the batch will be A1.</p>`;
}

// Keep defectLines in step with what is typed
el("batchPanel").addEventListener("input", (event) => onDefectChange(event, false));
el("batchPanel").addEventListener("change", (event) => onDefectChange(event, true));
el("batchPanel").addEventListener("click", (event) => {
  const remove = event.target.closest("[data-remove]");
  if (!remove) return;
  defectLines.splice(Number(remove.dataset.remove), 1);
  drawDefectRows();
  drawResult();
});

function onDefectChange(event, finished) {
  const row = event.target.closest("[data-row]");
  if (!row) return;
  const line = defectLines[Number(row.dataset.row)];
  const field = event.target.dataset.field;
  if (field === "remarks") line.remarks = event.target.value;
  else if (field === "grade") line.grade = event.target.value;
  else line[field] = Math.max(field === "pieces" ? 0 : 1, Math.floor(Number(event.target.value) || 0));

  // A new defect type: use its suggested grade
  if (field === "defectTypeId" && finished) {
    line.grade = current.defectTypes.find((t) => t.id === line.defectTypeId).suggestedGrade;
    drawDefectRows();
  }
  drawResult();
}

// The live result: how many pieces get each grade
function drawResult() {
  const sizes = batchSizes();
  const total = sizes.reduce((sum, s) => sum + s.quantity, 0);
  const counts = { A1: 0, A2: 0, B: 0, C: 0 };
  let problem = "";
  for (const s of sizes) {
    const defective = defectLines.filter((l) => l.poItemId === s.poItemId).reduce((sum, l) => sum + l.pieces, 0);
    if (defective > s.quantity) problem = `Size ${sizeName(s.poItemId)} has more defective pieces than pieces in the batch.`;
    counts.A1 += Math.max(0, s.quantity - defective);
  }
  defectLines.forEach((l) => (counts[l.grade] += l.pieces));

  el("batchResult").innerHTML = total ? `
    <div><span>Batch</span><strong>${total} pcs</strong></div>
    <div class="grade-chips">${gradeChips(counts)}</div>
    ${problem ? `<p class="compare warn">${problem}</p>` : ""}` : "";
}

function showBatchMessage(text) {
  el("batchMessage").className = "form-message fail";
  el("batchMessage").textContent = text;
}

async function saveBatch() {
  const sizes = batchSizes();
  const total = sizes.reduce((sum, s) => sum + s.quantity, 0);
  if (total === 0) return showBatchMessage("Enter how many pieces of each size are in this batch.");
  const ready = current.finished - current.graded;
  if (total > ready) return showBatchMessage(`Only ${ready} finished pieces are waiting for inspection.`);
  const defective = defectLines.reduce((sum, l) => sum + l.pieces, 0);
  if (!confirm(`Save batch: ${total} pieces, ${defective} with defects, ${total - defective} graded A1?`)) return;

  el("saveBatchBtn").disabled = true;
  try {
    const response = await fetch(`/api/qc/orders/${current.id}/inspections`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ sizes, defects: defectLines }),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadOrders();
      await selectOrder(current.id);
      showToast(result.message);
      return;
    }
    showBatchMessage(result.message);
  } catch (error) {
    showBatchMessage("Can't reach the server. Please try again.");
  }
  el("saveBatchBtn").disabled = false;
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
  const response = await fetch("/api/qc/orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startQcPage("inspections");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  // The one from the address (#5), otherwise the first order waiting for inspection
  const chosen = orders.find((o) => o.id === selectedId) || orders.find((o) => o.status === "In Production") || orders[0];
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) { tab = "All"; drawTabs(); }
    selectOrder(chosen.id);
  } else {
    el("orderDetail").innerHTML = `<div class="empty"><p>Nothing to inspect yet. Orders appear here once they are in production.</p></div>`;
    el("batchPanel").innerHTML = "";
  }
}

startPage();
