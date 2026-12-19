// =========================================================
// GarmentsOMS: Production floor (Production Manager)
//   GET  /api/production/orders              every order with its plan and stage totals
//   GET  /api/production/orders/{id}         sizes, daily work, sewing lines
//   PUT  /api/production/orders/{id}/plan    plan (or re-plan) the order on a line
//   POST /api/production/orders/{id}/records record pieces cut / sewn / finished on a day
// (backend/production/ProductionController.cpp)
//
// How it works: an order is planned on one sewing line with a start date and a
// deadline (a line works one order at a time). Once the merchandiser moves the
// order into production, the manager records each day's pieces per stage:
// Cutting -> Sewing -> Finishing. Finished pieces go to QC for grading.
// Cutting waits until the store has issued all the order's materials.
// =========================================================

const el = (id) => document.getElementById(id);

const PLANNING = ["Confirmed", "Sampling", "In Production"];
const TABS = [
  { name: "To plan",       has: (o) => PLANNING.includes(o.status) && !o.plan },
  { name: "Planned",       has: (o) => ["Confirmed", "Sampling"].includes(o.status) && o.plan },
  { name: "In production", has: (o) => o.status === "In Production" },
  { name: "Finished",      has: (o) => !PLANNING.includes(o.status) },
  { name: "All",           has: () => true },
];
const STAGES = [
  { name: "Cutting",   done: "cut",      before: null,  limitWord: "to make" },
  { name: "Sewing",    done: "sewn",     before: "cut", limitWord: "cut" },
  { name: "Finishing", done: "finished", before: "sewn", limitWord: "sewn" },
];

let orders = [];
let tab = "In production";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;          // the open order (full details)
let stage = "Cutting";       // the stage picked in the "Today's work" form

// Today as "YYYY-MM-DD" (the computer's own date, not UTC)
function todayText() {
  const now = new Date();
  return new Date(now.getTime() - now.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
}
function addDays(date, days) {
  const d = new Date(date + "T00:00:00");
  d.setDate(d.getDate() + days);
  return new Date(d.getTime() - d.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
}

// Behind schedule: past the deadline and not all pieces finished
const isLate = (o) => o.plan && o.status === "In Production" && o.finished < o.toMake && todayText() > o.plan.deadline;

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
  if (!o.plan) return PLANNING.includes(o.status) ? "Not planned yet" : "No production plan";
  const where = `${safe(o.plan.lineName)} · due ${niceDate(o.plan.deadline)}`;
  return isLate(o) ? `${where} · <span class="late">Late</span>` : where;
}

function drawList() {
  const items = visibleOrders();
  if (items.length === 0) {
    el("orderList").innerHTML = `<div class="empty"><p>${orders.length ? "No orders here." : "No orders yet."}</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => {
    const percent = Math.round((o.finished / o.toMake) * 100);
    return `
      <button type="button" class="inq-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
        <span class="inq-thumb">
          <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
          <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
        </span>
        <span class="inq-main">
          <span class="inq-title"><strong>${safe(o.styleName)}</strong>${badgeHtml(o.status, ORDER_LABELS)}</span>
          <span class="inq-meta">${safe(o.poNumber)} · ${safe(o.buyerName)}</span>
          <span class="inq-meta">${listLine(o)}</span>
          ${o.status === "In Production" ? `
            <span class="inq-meta">${o.finished} of ${o.toMake} pcs finished</span>
            <span class="qc-progress small"><span style="width:${percent}%"></span></span>` : ""}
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
  el("orderDetail").innerHTML = el("workPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/production/orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("orderDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("workPanel").innerHTML = "";
      return;
    }
    current = result.order;
    stage = firstOpenStage();
    drawDetail();
    drawWorkPanel();
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("workPanel").innerHTML = "";
  }
}

// How many more pieces each stage can take: cut <= to make (ordered + spare), sewn <= cut, finished <= sewn
function roomFor(stageName) {
  const s = STAGES.find((x) => x.name === stageName);
  const limit = s.before ? current[s.before] : current.toMake;
  return Math.max(0, limit - current[s.done]);
}
const firstOpenStage = () => (STAGES.find((s) => roomFor(s.name) > 0) || STAGES[0]).name;

function stageBar(label, done, total, note) {
  const percent = total ? Math.min(100, Math.round((done / total) * 100)) : 0;
  return `
    <div class="stage-bar">
      <div class="stage-bar-head"><strong>${label}</strong><small>${done} / ${total} pcs${note ? " · " + note : ""}</small></div>
      <div class="qc-progress"><span style="width:${percent}%"></span></div>
    </div>`;
}

function drawDetail() {
  const o = current;
  const garment = GARMENTS[o.garment] || {};
  const ready = Math.max(0, o.finished - o.graded);

  let planText = `<p class="muted">Not planned yet.</p>`;
  if (o.plan) {
    const days = daysUntil(o.plan.deadline);
    let when = "";
    if (o.status === "In Production") {
      if (isLate(o)) when = ` · <span class="late">${-days} day${days === -1 ? "" : "s"} late</span>`;
      else if (o.finished < o.toMake) when = ` · ${days === 0 ? "due today" : days + " day" + (days === 1 ? "" : "s") + " left"}`;
    }
    planText = `<p><strong>${safe(o.plan.lineName)}</strong> · ${niceDate(o.plan.startDate)} to ${niceDate(o.plan.deadline)}${when}</p>`;
  }

  const sizes = o.sizes.map((s) => `<tr><td><strong>${safe(s.size)}</strong></td><td>${s.quantity}</td><td>${s.extra}</td><td><strong>${s.quantity + s.extra}</strong></td></tr>`).join("");

  const records = o.records.length ? o.records.map((r) => `
    <li>
      <div class="batch-head"><strong>${r.stage} · ${r.quantity} pcs</strong><small>${niceDate(r.recordDate)} · ${safe(r.recordedBy)}</small></div>
    </li>`).join("") : `<p class="muted">No work recorded yet.</p>`;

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
        <p><strong>${o.toMake} pcs to make</strong> (${o.quantity} ordered + ${o.extra} spare) · buyer delivery ${o.deliveryDate ? niceDate(o.deliveryDate) : "not fixed yet"}</p>
      </div>
    </div>

    ${orderDesignHtml(o.id)}

    <div class="detail-section">
      <h4>Plan</h4>
      ${planText}
    </div>

    <div class="detail-section">
      <h4>Materials ${materialsTagHtml(o.materials)}</h4>
      <p class="date-state">${o.materials.complete
        ? "The store has given out everything this order needs."
        : o.materials.lines === 0
          ? "The merchandiser hasn't listed this order's materials yet. Cutting can't start until the store gives them out."
          : `The store has given out ${o.materials.issuedLines} of ${o.materials.lines} materials. Cutting can start once all are given out.`}</p>
    </div>

    <div class="detail-section">
      <h4>Progress</h4>
      ${stageBar("Cut", o.cut, o.toMake)}
      ${stageBar("Sewn", o.sewn, o.toMake)}
      ${stageBar("Finished", o.finished, o.toMake, ready ? `${ready} waiting for QC` : "")}
      ${stageBar("Graded by QC", o.graded, o.toMake)}
    </div>

    <div class="detail-section">
      <h4>Sizes</h4>
      <p class="date-state">We make about 5% spare pieces per size (5 to 10), so faulty pieces don't leave the buyer short.
        The buyer gets only what they ordered; perfect spares are sold in the surplus shop.</p>
      <table class="size-table">
        <thead><tr><th>Size</th><th>Ordered</th><th>Spare</th><th>To make</th></tr></thead>
        <tbody>${sizes}</tbody>
      </table>
    </div>

    <div class="detail-section">
      <h4>Daily work <small>${o.records.length}</small></h4>
      <ul class="batch-list">${records}</ul>
    </div>`;
}

// ---------- The plan and today's work ----------
function drawWorkPanel() {
  const o = current;
  if (!o.canPlan) {
    el("workPanel").innerHTML = `
      <h3>Production</h3>
      <p class="order-note">This order is ${safe((ORDER_LABELS[o.status] || o.status).toLowerCase())}: production is complete.</p>`;
    return;
  }

  // A new plan starts today (or on the order date) and ends a week before the buyer's delivery
  const start = o.plan ? o.plan.startDate : (todayText() > o.orderDate ? todayText() : o.orderDate);
  let deadline = o.plan ? o.plan.deadline : addDays(start, 21);
  if (!o.plan && o.deliveryDate && addDays(o.deliveryDate, -7) > start) deadline = addDays(o.deliveryDate, -7);

  el("workPanel").innerHTML = `
    <h3>${o.plan ? "Plan" : "Plan this order"}</h3>
    <label class="cost-field"><span>Sewing line</span>
      <select id="lineSelect" class="field-select">
        ${o.plan ? "" : `<option value="">Choose a line</option>`}
        ${o.lines.map((l) => `<option value="${l.id}" ${o.plan && o.plan.lineId === l.id ? "selected" : ""}>${safe(l.name)}</option>`).join("")}
      </select>
    </label>
    <div class="plan-dates">
      <label class="cost-field"><span>Start</span><input type="date" id="startInput" min="${o.orderDate}" value="${start}"></label>
      <label class="cost-field"><span>Deadline</span><input type="date" id="deadlineInput" value="${deadline}"></label>
    </div>
    <p class="date-state" id="planHint"></p>
    <div class="quote-actions">
      <p class="form-message" id="planMessage" role="status"></p>
      <button type="button" class="btn ${o.plan ? "btn-outline" : "btn-dark"} btn-wide" id="savePlanBtn">${o.plan ? "Change plan" : "Save plan"}</button>
    </div>

    <h3 class="work-title">Today's work</h3>
    <div id="recordForm"></div>`;

  el("startInput").addEventListener("input", drawPlanHint);
  el("deadlineInput").addEventListener("input", drawPlanHint);
  el("savePlanBtn").addEventListener("click", savePlan);
  drawPlanHint();
  drawRecordForm();
}

// A warning when the deadline is after the buyer's delivery date
function drawPlanHint() {
  const deadline = el("deadlineInput").value;
  const hint = el("planHint");
  if (current.deliveryDate && current.deliveryDate < todayText()) {
    hint.innerHTML = `<span class="late">The buyer's delivery date (${niceDate(current.deliveryDate)}) has passed: finish as soon as you can.</span>`;
  } else if (current.deliveryDate && deadline > current.deliveryDate) {
    hint.innerHTML = `<span class="late">The deadline is after the buyer's delivery date (${niceDate(current.deliveryDate)}), so the plan can't be saved. Finish earlier, or ask the merchandiser to agree a later date.</span>`;
  } else if (current.deliveryDate && deadline) {
    const spare = Math.round((new Date(current.deliveryDate) - new Date(deadline)) / 86400000);
    hint.textContent = `${spare} day${spare === 1 ? "" : "s"} left after the deadline for inspection and shipping.`;
  } else {
    hint.textContent = "";
  }
}

function drawRecordForm() {
  const o = current;
  if (!o.plan) {
    el("recordForm").innerHTML = `<p class="muted">Save a plan first.</p>`;
    return;
  }
  if (o.status !== "In Production") {
    el("recordForm").innerHTML = `<p class="muted">Work can be recorded once the merchandiser moves the order into production (after the buyer approves a sample).</p>`;
    return;
  }
  if (o.finished >= o.toMake) {
    el("recordForm").innerHTML = `<p class="order-note">All ${o.toMake} pieces are finished. QC grades them next.</p>`;
    return;
  }

  // Cutting needs every material from the store first
  const waitingForStore = stage === "Cutting" && !o.materials.complete;
  const room = waitingForStore ? 0 : roomFor(stage);
  const s = STAGES.find((x) => x.name === stage);
  el("recordForm").innerHTML = `
    <div class="stage-pick" role="group" aria-label="Stage">
      ${STAGES.map((x) => `
        <button type="button" class="${x.name === stage ? "active" : ""}" data-stage="${x.name}">
          ${x.name}<small>${roomFor(x.name)} open</small>
        </button>`).join("")}
    </div>
    <div class="plan-dates">
      <label class="cost-field"><span>Pieces<small>${room ? "up to " + room : "none waiting"}</small></span>
        <input type="number" id="qtyInput" min="1" max="${room}" step="1" ${room ? "" : "disabled"}></label>
      <label class="cost-field"><span>Date<small>&nbsp;</small></span>
        <input type="date" id="dateInput" min="${o.plan.startDate}" max="${todayText()}" value="${todayText()}"></label>
    </div>
    ${room ? "" : waitingForStore
      ? `<p class="date-state late">Cutting can't start yet: the store has given out ${o.materials.issuedLines} of ${o.materials.lines || "the"} materials.</p>`
      : `<p class="date-state">No pieces are waiting for ${stage.toLowerCase()}: first record more pieces ${s.limitWord}.</p>`}
    <div class="quote-actions">
      <p class="form-message" id="recordMessage" role="status"></p>
      <button type="button" class="btn btn-dark btn-wide" id="saveRecordBtn" ${room ? "" : "disabled"}>Save ${stage.toLowerCase()}</button>
    </div>`;

  el("saveRecordBtn").addEventListener("click", saveRecord);
}

el("workPanel").addEventListener("click", (event) => {
  const button = event.target.closest("[data-stage]");
  if (!button) return;
  stage = button.dataset.stage;
  drawRecordForm();
});

function showMessage(id, text) {
  el(id).className = "form-message fail";
  el(id).textContent = text;
}

async function send(url, method, body, messageId, button) {
  button.disabled = true;
  try {
    const response = await fetch(url, { method, headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadOrders();
      await selectOrder(current.id);
      showToast(result.message);
      return;
    }
    showMessage(messageId, result.message);
  } catch (error) {
    showMessage(messageId, "Can't reach the server. Please try again.");
  }
  button.disabled = false;
}

function savePlan() {
  const lineId = Number(el("lineSelect").value);
  const startDate = el("startInput").value;
  const deadline = el("deadlineInput").value;
  if (!lineId) return showMessage("planMessage", "Please choose a sewing line.");
  if (!startDate || !deadline) return showMessage("planMessage", "Please pick a start date and a deadline.");
  if (deadline < startDate) return showMessage("planMessage", "The deadline can't be before the start date.");
  send(`/api/production/orders/${current.id}/plan`, "PUT", { lineId, startDate, deadline }, "planMessage", el("savePlanBtn"));
}

function saveRecord() {
  const quantity = Math.floor(Number(el("qtyInput").value) || 0);
  const recordDate = el("dateInput").value;
  if (quantity <= 0) return showMessage("recordMessage", "Enter how many pieces.");
  if (quantity > roomFor(stage)) return showMessage("recordMessage", `Only ${roomFor(stage)} more pieces can be recorded for ${stage.toLowerCase()}.`);
  if (!recordDate) return showMessage("recordMessage", "Please pick a date.");
  send(`/api/production/orders/${current.id}/records`, "POST", { stage, quantity, recordDate }, "recordMessage", el("saveRecordBtn"));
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
  const response = await fetch("/api/production/orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startProductionPage("orders");
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load orders. Please refresh the page.</p></div>`;
    return;
  }

  // The one from the address (#5), otherwise the first order in production, then one to plan
  const chosen = orders.find((o) => o.id === selectedId) || orders.find((o) => o.status === "In Production") ||
                 orders.find(TABS[0].has) || orders[0];
  if (!orders.some(TABS.find((t) => t.name === tab).has)) tab = orders.some(TABS[0].has) ? "To plan" : "All";
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) tab = "All";
    drawTabs();
    drawList();
    selectOrder(chosen.id);
  } else {
    el("orderDetail").innerHTML = `<div class="empty"><p>No orders yet. Orders appear here once a buyer accepts a quotation.</p></div>`;
    el("workPanel").innerHTML = "";
  }
}

startPage();
