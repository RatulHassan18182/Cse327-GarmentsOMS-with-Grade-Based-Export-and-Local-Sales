// =========================================================
// GarmentsOMS: Factory settings (Admin)
//   GET  /api/admin/settings               lines, defect types, grade prices
//   POST /api/admin/lines                  { name }
//   PUT  /api/admin/lines/{id}             { name, isActive }
//   POST /api/admin/defect-types           { name, severity, grade }
//   PUT  /api/admin/defect-types/{id}      { name, severity, grade, isActive }
//   PUT  /api/admin/grade-prices           { A2, B, C }
// (backend/admin/AdminController.cpp)
// =========================================================

const SEVERITIES = ["Minor", "Major", "Critical"];
const DEFECT_GRADES = ["A2", "B", "C"];
const EXAMPLE_PRICE = 300;   // ৳ per piece, for the "what it means" line under the grade prices

let settings = { lines: [], defectTypes: [], grades: [] };
let editing = null;          // { kind: "line" | "defect", item }

// ---------- 1. Sewing lines ----------
function drawLines() {
  const lines = settings.lines;
  const on = lines.filter((l) => l.isActive).length;
  el("linesPanel").innerHTML = `
    <div class="set-head"><h3>Sewing lines</h3><small class="admin-note">${on} of ${lines.length} on</small></div>
    <p class="admin-note">The production manager plans each order on one line. A line that is switched off
      isn't offered for new plans; orders already on it carry on.</p>
    <ul class="set-list">${lines.map((l) => `
      <li class="${l.isActive ? "" : "off"}">
        <span><strong>${safeText(l.name)}</strong>
          <small>${l.isActive ? "" : "Switched off · "}${l.plans ? `${l.plans} order${l.plans === 1 ? "" : "s"} planned now` : "free"}${l.allPlans ? ` · ${l.allPlans} plan${l.allPlans === 1 ? "" : "s"} in total` : ""}</small></span>
        <button type="button" class="mini-btn" data-edit-line="${l.id}">Change</button>
      </li>`).join("")}</ul>
    <form class="add-row" id="addLineForm">
      <input type="text" id="newLine" maxlength="40" placeholder="New line, e.g. Line ${lines.length + 1}" aria-label="New line name">
      <button type="submit" class="btn btn-dark">Add</button>
    </form>`;
  el("addLineForm").addEventListener("submit", async (event) => {
    event.preventDefault();
    const result = await sendJson("/api/admin/lines", "POST", { name: el("newLine").value });
    showToast(result.message);
    if (result.ok) load();
  });
}

// ---------- 2. Defect types ----------
function drawDefects() {
  const list = settings.defectTypes;
  el("defectsPanel").innerHTML = `
    <div class="set-head"><h3>Defect types</h3><small class="admin-note">${list.filter((d) => d.isActive).length} in use</small></div>
    <p class="admin-note">What the QC inspector can pick when a piece has a flaw, and the grade it usually gives.
      A type that was used on graded pieces can only be switched off, so old results still read right.</p>
    <ul class="set-list">${list.map((d) => `
      <li class="${d.isActive ? "" : "off"}">
        <span><strong>${safeText(d.name)}</strong>
          <small><b class="sev sev-${d.severity.toLowerCase()}">${d.severity}</b> · usually grade ${d.grade}${d.isActive ? "" : " · switched off"}${d.used ? ` · found on ${d.used} piece${d.used === 1 ? "" : "s"}` : ""}</small></span>
        <button type="button" class="mini-btn" data-edit-defect="${d.id}">Change</button>
      </li>`).join("")}</ul>
    <form class="add-row" id="addDefectForm">
      <input type="text" id="newDefect" maxlength="120" placeholder="New defect, e.g. Broken button" aria-label="New defect name">
      <select id="newSeverity" aria-label="How bad">${SEVERITIES.map((s) => `<option>${s}</option>`).join("")}</select>
      <select id="newGrade" aria-label="Usual grade">${DEFECT_GRADES.map((g) => `<option>${g}</option>`).join("")}</select>
      <button type="submit" class="btn btn-dark">Add</button>
    </form>`;
  el("addDefectForm").addEventListener("submit", async (event) => {
    event.preventDefault();
    const result = await sendJson("/api/admin/defect-types", "POST",
      { name: el("newDefect").value, severity: el("newSeverity").value, grade: el("newGrade").value });
    showToast(result.message);
    if (result.ok) load();
  });
}

// ---------- 3. Grade prices ----------
function drawGrades() {
  const byCode = Object.fromEntries(settings.grades.map((g) => [g.code, g]));
  const row = (code) => {
    const g = byCode[code] || { description: "", pricePercent: 100 };
    const input = code === "A1"
      ? `<span class="fixed">100%</span>`
      : `<label><input type="number" id="price${code}" min="1" max="99" step="0.5" value="${g.pricePercent}">%</label>`;
    return `<div class="grade-row"><b class="grade-pill g-${code.toLowerCase()}">${code}</b>
      <span>${safeText(g.description)}<small>${code === "A1" ? "export (and spare pieces in the shop)" : "surplus shop"}</small></span>${input}</div>`;
  };
  el("gradesPanel").innerHTML = `
    <div class="set-head"><h3>Grade prices</h3></div>
    <p class="admin-note">The price of a graded piece, as a share of the order's price per piece.
      A1 is always full price. New prices count for pieces graded from now on; pieces already graded keep theirs.</p>
    <form class="grade-form" id="gradeForm">
      ${["A1", "A2", "B", "C"].map(row).join("")}
      <p class="example" id="gradeExample"></p>
      <p class="form-message" id="gradeMessage" role="status"></p>
      <button type="submit" class="btn btn-dark">Save prices</button>
    </form>`;
  const example = () => {
    const parts = ["A2", "B", "C"].map((c) => `${c} ${taka((EXAMPLE_PRICE * (Number(el("price" + c).value) || 0)) / 100)}`);
    el("gradeExample").textContent = `Example: an order at ${taka(EXAMPLE_PRICE)} a piece → ${parts.join(" · ")} in the shop.`;
  };
  example();
  el("gradeForm").addEventListener("input", example);
  el("gradeForm").addEventListener("submit", async (event) => {
    event.preventDefault();
    const body = { A2: Number(el("priceA2").value), B: Number(el("priceB").value), C: Number(el("priceC").value) };
    const result = await sendJson("/api/admin/grade-prices", "PUT", body);
    el("gradeMessage").className = "form-message " + (result.ok ? "success" : "fail");
    el("gradeMessage").textContent = result.message;
    if (result.ok) { showToast(result.message); load(); }
  });
}

// ---------- 4. Exchange rate (used by the Adapter for buyer prices in dollars) ----------
function drawExchangeRate() {
  el("exchangeRatePanel").innerHTML = `
    <div class="set-head"><h3>Exchange rate</h3></div>
    <p class="admin-note">How many taka one US dollar is worth. Buyer price estimates show dollar prices with this rate;
      official prices stay in taka.</p>
    <form class="grade-form" id="exchangeRateForm">
      <div class="field">
        <label for="exchangeRate">1 USD = BDT</label>
        <input type="number" id="exchangeRate" min="0.01" max="99999999.99" step="0.01" required
               value="${Number(settings.exchangeRate).toFixed(2)}">
      </div>
      <p class="example" id="rateExample"></p>
      <p class="form-message" id="rateMessage" role="status"></p>
      <button type="submit" class="btn btn-dark">Save exchange rate</button>
    </form>`;
  const example = () => {
    const rate = Number(el("exchangeRate").value);
    el("rateExample").textContent = Number.isFinite(rate) && rate > 0
      ? `Example: ${taka(1000)} = $${(1000 / rate).toFixed(2)}`
      : "Enter a valid exchange rate.";
  };
  example();
  el("exchangeRate").addEventListener("input", example);
  el("exchangeRateForm").addEventListener("submit", async (event) => {
    event.preventDefault();
    const result = await sendJson("/api/admin/exchange-rate", "PUT", { rate: Number(el("exchangeRate").value) });
    el("rateMessage").className = "form-message " + (result.ok ? "success" : "fail");
    el("rateMessage").textContent = result.message;
    if (result.ok) { showToast(result.message); load(); }
  });
}

// ---------- Change dialog (a line or a defect type) ----------
document.addEventListener("click", (event) => {
  const line = event.target.closest("[data-edit-line]");
  const defect = event.target.closest("[data-edit-defect]");
  if (line) openEdit("line", settings.lines.find((l) => l.id === Number(line.dataset.editLine)));
  if (defect) openEdit("defect", settings.defectTypes.find((d) => d.id === Number(defect.dataset.editDefect)));
});

function openEdit(kind, item) {
  if (!item) return;
  editing = { kind, item };
  const isLine = kind === "line";
  el("editForm").innerHTML = `
    <h3>${isLine ? "Change sewing line" : "Change defect type"}</h3>
    <div class="field">
      <label for="editName">Name</label>
      <input type="text" id="editName" maxlength="${isLine ? 40 : 120}" value="${safeText(item.name)}">
      <small class="error" data-for="name"></small>
    </div>
    ${isLine ? "" : `
    <div class="dialog-row">
      <div class="field"><label for="editSeverity">How bad</label>
        <select id="editSeverity">${SEVERITIES.map((s) => `<option ${s === item.severity ? "selected" : ""}>${s}</option>`).join("")}</select></div>
      <div class="field"><label for="editGrade">Usual grade</label>
        <select id="editGrade">${DEFECT_GRADES.map((g) => `<option ${g === item.grade ? "selected" : ""}>${g}</option>`).join("")}</select></div>
    </div>`}
    <label class="check-line" style="margin-top:0.8rem">
      <input type="checkbox" id="editActive" ${item.isActive ? "checked" : ""}>
      ${isLine ? "In use for new plans" : "QC inspectors can pick it"} <span class="muted">(untick to switch off)</span>
    </label>
    <p class="form-message" id="editMessage" role="status"></p>
    <div class="confirm-actions">
      <button type="button" class="btn btn-outline" id="editCancel">Cancel</button>
      <button type="submit" class="btn btn-dark">Save</button>
    </div>`;
  el("editCancel").addEventListener("click", () => el("editBox").close());
  el("editBox").showModal();
}

el("editForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const { kind, item } = editing;
  const body = { name: el("editName").value, isActive: el("editActive").checked };
  if (kind === "defect") Object.assign(body, { severity: el("editSeverity").value, grade: el("editGrade").value });
  const url = kind === "line" ? `/api/admin/lines/${item.id}` : `/api/admin/defect-types/${item.id}`;
  const result = await sendJson(url, "PUT", body);
  if (!result.ok) {
    el("editMessage").className = "form-message fail";
    el("editMessage").textContent = result.message;
    return;
  }
  el("editBox").close();
  showToast(result.message);
  load();
});

// ---------- Start ----------
async function load() {
  try {
    const result = await getJson("/api/admin/settings");
    if (!result.ok) throw new Error(result.message);
    settings = result;
  } catch (error) {
    el("linesPanel").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    return;
  }
  drawLines();
  drawDefects();
  drawGrades();
  drawExchangeRate();
}

async function startPage() {
  await startAdminPage("settings");
  load();
}

startPage();
