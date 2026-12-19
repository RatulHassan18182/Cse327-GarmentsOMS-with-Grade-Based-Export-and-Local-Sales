// =========================================================
// GarmentsOMS: Store stock (Store Officer)
//   GET  /api/store/materials             every material with its stock (+ suppliers, categories)
//   GET  /api/store/materials/{id}        one material with its latest stock moves
//   POST /api/store/materials             new material
//   PUT  /api/store/materials/{id}        change a material
//   POST /api/store/materials/{id}/moves  stock in / out by hand, with a reason
// "Buy more" opens purchases.html#new-{id}.
// (backend/store/StoreController.cpp)
//
// Stock only changes through moves, so the history always explains the number.
// =========================================================

const el = (id) => document.getElementById(id);

const MOVE_REASONS = {
  IN:  ["Opening stock", "Count correction", "Returned from the floor"],
  OUT: ["Count correction", "Damaged", "Used for samples"],
};

let materials = [];
let suppliers = [];
let categories = [];
let tabs = [];
let tab = "All";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;        // the open material (with its moves)
let moveType = "IN";
let editingId = 0;         // material in the dialog, 0 = new

// ---------- Tabs, search and the list ----------
function makeTabs() {
  tabs = [
    { name: "All",       has: (m) => m.isActive },
    { name: "Low stock", has: isLow },
    ...categories.map((c) => ({ name: c, has: (m) => m.isActive && m.category === c })),
    { name: "Switched off", has: (m) => !m.isActive },
  ];
}

function drawTabs() {
  el("statusTabs").innerHTML = tabs.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${materials.filter(t.has).length}</span>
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

function visibleMaterials() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = tabs.find((t) => t.name === tab).has;
  return materials.filter((m) => inTab(m) && (!words ||
    [m.name, m.supplierName, m.category].some((text) => text.toLowerCase().includes(words))));
}

function drawList() {
  const items = visibleMaterials();
  if (items.length === 0) {
    el("materialList").innerHTML = `<div class="empty"><p>${materials.length ? "No materials here." : "No materials yet. Add the first one with New material."}</p></div>`;
    return;
  }
  el("materialList").innerHTML = items.map((m) => `
    <button type="button" class="inq-card buyer-card ${m.id === selectedId ? "active" : ""}" data-id="${m.id}">
      <span class="buyer-avatar unit-avatar">${safe(m.unit)}</span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(m.name)}</strong></span>
        <span class="inq-meta">${safe(m.category)}${m.supplierName ? " · " + safe(m.supplierName) : ""}</span>
        <span class="inq-meta"><strong class="${isLow(m) ? "late" : ""}">${qty(m.onHand)} ${safe(m.unit)}</strong> in stock${m.onOrder ? ` · ${qty(m.onOrder)} on order` : ""}</span>
        ${isLow(m) ? `<span class="review-tag">Low stock</span>` : ""}
      </span>
    </button>`).join("");
}

el("materialList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectMaterial(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && materials.some((m) => m.id === id)) selectMaterial(id);
});

// ---------- One material ----------
async function selectMaterial(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("materialDetail").innerHTML = el("movePanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/store/materials/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("materialDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("movePanel").innerHTML = "";
      return;
    }
    current = result.material;
    drawDetail();
    drawMovePanel();
  } catch (error) {
    el("materialDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("movePanel").innerHTML = "";
  }
}

function drawDetail() {
  const m = current;
  const moves = m.moves.length ? m.moves.map((t) => `
    <li>
      <div class="batch-head">
        <strong class="move-${t.type.toLowerCase()}">${t.type === "IN" ? "+" : "−"}${qty(t.quantity)} ${safe(m.unit)}</strong>
        <small>${niceDate(t.movedAt.slice(0, 10))} ${t.movedAt.slice(11)} · ${safe(t.movedBy)}</small>
      </div>
      <p class="batch-defects">${safe(t.note || (t.type === "IN" ? "Stock in" : "Stock out"))}${t.poNumber ? " · " + safe(t.poNumber) : ""}</p>
    </li>`).join("") : `<p class="muted">No stock moves yet.</p>`;

  el("materialDetail").innerHTML = `
    <div class="detail-top">
      <span class="buyer-avatar big unit-avatar">${safe(m.unit)}</span>
      <div class="detail-head">
        ${m.isActive ? `<span class="badge badge-converted">${safe(m.category)}</span>` : `<span class="badge badge-closed">Switched off</span>`}
        <h2>${safe(m.name)}</h2>
        <p>${taka(m.unitPrice)} per ${safe(m.unit)}${m.supplierName ? ` · from <a href="suppliers.html#${m.supplierId}">${safe(m.supplierName)}</a>` : " · no usual supplier"}</p>
      </div>
    </div>

    <div class="stat-tiles">
      <div><span>In stock</span><strong class="${isLow(m) ? "late" : ""}">${qty(m.onHand)}</strong><small>${safe(m.unit)}</small></div>
      <div><span>Low-stock alert</span><strong>${m.reorderLevel ? qty(m.reorderLevel) : "Off"}</strong><small>${m.reorderLevel ? "below this, " + safe(m.unit) : "no alert"}</small></div>
      <div class="wide"><span>Stock value</span><strong>${taka(m.onHand * m.unitPrice)}</strong>
        <small>${qty(m.onHand)} ${safe(m.unit)} × ${taka(m.unitPrice)}</small></div>
    </div>
    ${m.onOrder ? `<p class="order-note waiting-note">${qty(m.onOrder)} ${safe(m.unit)} on order: see <a href="purchases.html">Purchases</a>. It is added to stock when received.</p>` : ""}
    ${isLow(m) ? `<p class="rejected-note waiting-note">Stock is low: ${qty(m.reorderLevel - m.onHand)} ${safe(m.unit)} below the alert level.
      <a href="purchases.html#new-${m.id}">Buy more</a></p>` : ""}

    <div class="detail-section">
      <h4>Stock moves <small>${m.moves.length >= 100 ? "latest 100" : m.moves.length}</small></h4>
      <ul class="batch-list">${moves}</ul>
    </div>`;
}

// ---------- Stock in / out ----------
function drawMovePanel() {
  const m = current;
  const editButton = `<button type="button" class="btn btn-outline btn-wide edit-btn" id="editMaterialBtn">Edit material</button>`;
  if (!m.isActive) {
    el("movePanel").innerHTML = `
      <h3>Stock in / out</h3>
      <p class="order-note">This material is switched off. Edit it and tick "In use" to move stock again.</p>
      ${editButton}`;
    el("editMaterialBtn").addEventListener("click", () => openMaterialBox(m));
    return;
  }

  el("movePanel").innerHTML = `
    <h3>Stock in / out <small>${qty(m.onHand)} ${safe(m.unit)} now</small></h3>
    <div class="stage-pick two" role="group" aria-label="Direction">
      <button type="button" class="${moveType === "IN" ? "active" : ""}" data-move="IN">Stock in<small>add to the store</small></button>
      <button type="button" class="${moveType === "OUT" ? "active" : ""}" data-move="OUT">Stock out<small>take from the store</small></button>
    </div>
    <div class="plan-dates one">
      <label class="cost-field"><span>Quantity (${safe(m.unit)})${moveType === "OUT" ? `<small>up to ${qty(m.onHand)}</small>` : ""}</span>
        <input type="number" id="moveQty" min="0" step="any" ${moveType === "OUT" ? `max="${m.onHand}"` : ""}></label>
      <label class="cost-field"><span>Why</span>
        <input type="text" id="moveNote" maxlength="255" list="reasonList" placeholder="${MOVE_REASONS[moveType][0]}">
        <datalist id="reasonList">${MOVE_REASONS[moveType].map((r) => `<option>${r}</option>`).join("")}</datalist></label>
    </div>
    <p class="date-state">Received purchases add stock on their own. Use this for opening stock and corrections.</p>
    <div class="quote-actions">
      <p class="form-message" id="moveMessage" role="status"></p>
      <button type="button" class="btn btn-dark btn-wide" id="saveMoveBtn">${moveType === "IN" ? "Add to stock" : "Take out of stock"}</button>
    </div>
    <a class="btn btn-outline btn-wide edit-btn" href="purchases.html#new-${m.id}">Buy more</a>
    ${editButton}`;

  el("saveMoveBtn").addEventListener("click", saveMove);
  el("editMaterialBtn").addEventListener("click", () => openMaterialBox(m));
}

el("movePanel").addEventListener("click", (event) => {
  const button = event.target.closest("[data-move]");
  if (!button || button.dataset.move === moveType) return;
  moveType = button.dataset.move;
  drawMovePanel();
});

function showMoveMessage(text) {
  el("moveMessage").className = "form-message fail";
  el("moveMessage").textContent = text;
}

async function saveMove() {
  const quantity = Number(el("moveQty").value);
  const note = el("moveNote").value.trim();
  if (!(quantity > 0)) return showMoveMessage("Enter a quantity above 0.");
  if (moveType === "OUT" && quantity > current.onHand) return showMoveMessage(`Only ${qty(current.onHand)} ${current.unit} in stock.`);
  if (note.length < 3) return showMoveMessage("Write why the stock moved, e.g. \"Opening stock\".");

  el("saveMoveBtn").disabled = true;
  try {
    const result = await sendJson(`/api/store/materials/${current.id}/moves`, "POST", { type: moveType, quantity, note });
    if (!result) return;
    if (result.ok) {
      await reloadAfterChange(result.message, current.id);
      return;
    }
    showMoveMessage(result.message);
  } catch (error) {
    showMoveMessage("Can't reach the server. Please try again.");
  }
  el("saveMoveBtn").disabled = false;
}

// ---------- New / edit material ----------
function openMaterialBox(m) {
  editingId = m ? m.id : 0;
  el("materialBoxTitle").textContent = m ? "Edit material" : "New material";
  el("materialBoxText").textContent = m ? "Changes apply from now on; past moves stay as they are." : "Fabric, trims or packaging the store keeps. It starts with 0 in stock.";
  el("mName").value = m ? m.name : "";
  el("mCategory").innerHTML = categories.map((c) => `<option ${m && m.category === c ? "selected" : ""}>${c}</option>`).join("");
  el("mUnit").value = m ? m.unit : "";
  el("mPrice").value = m ? m.unitPrice : "";
  el("mReorder").value = m ? m.reorderLevel : "";
  // Switched-off suppliers are only offered when the material already uses one
  el("mSupplier").innerHTML = `<option value="0">None</option>` + suppliers
    .filter((s) => s.isActive || (m && m.supplierId === s.id))
    .map((s) => `<option value="${s.id}" ${m && m.supplierId === s.id ? "selected" : ""}>${safe(s.name)}${s.isActive ? "" : " (switched off)"}</option>`).join("");
  el("mActive").checked = m ? m.isActive : true;
  el("mActiveLine").hidden = !m;
  clearFormErrors(el("materialForm"), el("materialMessage"));
  el("materialBox").showModal();
  el("mName").focus();
}

el("newMaterialBtn").addEventListener("click", () => openMaterialBox(null));
el("materialCancel").addEventListener("click", () => el("materialBox").close());

el("materialForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = el("materialForm");
  clearFormErrors(form, el("materialMessage"));
  const body = {
    name: el("mName").value.trim(),
    category: el("mCategory").value,
    unit: el("mUnit").value.trim(),
    unitPrice: Number(el("mPrice").value || 0),
    supplierId: Number(el("mSupplier").value),
    reorderLevel: Number(el("mReorder").value || 0),
    isActive: el("mActive").checked,
  };
  if (body.name.length < 2) return showFormError(form, el("materialMessage"), { field: "name", message: "Please enter the material's name." });
  if (!body.unit) return showFormError(form, el("materialMessage"), { field: "unit", message: "Please enter the unit, e.g. kg, m or pcs." });

  el("materialSave").disabled = true;
  try {
    const result = editingId
      ? await sendJson("/api/store/materials/" + editingId, "PUT", body)
      : await sendJson("/api/store/materials", "POST", body);
    if (!result) return;
    if (result.ok) {
      el("materialBox").close();
      await reloadAfterChange(result.message, result.id);
    } else {
      showFormError(form, el("materialMessage"), result);
    }
  } catch (error) {
    showFormError(form, el("materialMessage"), { message: "Can't reach the server. Please try again." });
  }
  el("materialSave").disabled = false;
});

// ---------- Loading ----------
async function loadMaterials() {
  const response = await fetch("/api/store/materials");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  materials = result.materials;
  suppliers = result.suppliers;
  categories = result.categories;
  makeTabs();
  drawTabs();
  drawList();
}

// After a save: reload, make sure the material is visible in the current tab, open it
async function reloadAfterChange(text, id) {
  await loadMaterials();
  const m = materials.find((x) => x.id === id);
  if (m && !tabs.find((t) => t.name === tab).has(m)) { tab = m.isActive ? "All" : "Switched off"; drawTabs(); drawList(); }
  await selectMaterial(id);
  showToast(text);
}

async function startPage() {
  await startStorePage("stock");
  try {
    await loadMaterials();
  } catch (error) {
    el("materialList").innerHTML = `<div class="empty"><p>Could not load the stock. Please refresh the page.</p></div>`;
    return;
  }

  // The one from the address (#5), otherwise the first low one, otherwise the first
  const chosen = materials.find((m) => m.id === selectedId) || materials.find(isLow) || materials.find((m) => m.isActive) || materials[0];
  if (chosen) {
    if (!tabs.find((t) => t.name === tab).has(chosen)) { tab = chosen.isActive ? "All" : "Switched off"; drawTabs(); drawList(); }
    selectMaterial(chosen.id);
  } else {
    el("materialDetail").innerHTML = `<div class="empty"><p>No materials yet. Add fabric, trims and packaging with New material.</p></div>`;
    el("movePanel").innerHTML = "";
  }
}

startPage();
