// =========================================================
// GarmentsOMS: Suppliers (Store Officer)
//   GET  /api/store/suppliers        every supplier
//   GET  /api/store/suppliers/{id}   one supplier with the materials we buy from them
//   POST /api/store/suppliers        new supplier
//   PUT  /api/store/suppliers/{id}   change a supplier (or switch it off)
// (backend/store/StoreController.cpp)
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "Active",       has: (s) => s.isActive },
  { name: "Switched off", has: (s) => !s.isActive },
  { name: "All",          has: () => true },
];

let suppliers = [];
let tab = "Active";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;
let editingId = 0;     // supplier in the dialog, 0 = new

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${suppliers.filter(t.has).length}</span>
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

function visibleSuppliers() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  return suppliers.filter((s) => inTab(s) && (!words ||
    [s.name, s.contact, s.phone, s.address].some((text) => text.toLowerCase().includes(words))));
}

function drawList() {
  const items = visibleSuppliers();
  if (items.length === 0) {
    el("supplierList").innerHTML = `<div class="empty"><p>${suppliers.length ? "No suppliers here." : "No suppliers yet. Add one with New supplier."}</p></div>`;
    return;
  }
  el("supplierList").innerHTML = items.map((s) => `
    <button type="button" class="inq-card buyer-card ${s.id === selectedId ? "active" : ""}" data-id="${s.id}">
      <span class="buyer-avatar">${safe(initials(s.name))}</span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(s.name)}</strong></span>
        <span class="inq-meta">${[s.contact, s.phone].filter(Boolean).map(safe).join(" · ") || "No contact details"}</span>
        <span class="inq-meta">${plural(s.materials, "material")}${s.isActive ? "" : " · switched off"}</span>
      </span>
    </button>`).join("");
}

el("supplierList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectSupplier(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && suppliers.some((s) => s.id === id)) selectSupplier(id);
});

// ---------- One supplier ----------
async function selectSupplier(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("supplierDetail").innerHTML = el("materialsPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/store/suppliers/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("supplierDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("materialsPanel").innerHTML = "";
      return;
    }
    current = result.supplier;
    drawDetail();
    drawMaterials();
  } catch (error) {
    el("supplierDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("materialsPanel").innerHTML = "";
  }
}

function drawDetail() {
  const s = current;
  const inUse = s.materialList.filter((m) => m.isActive);
  const low = inUse.filter(isLow).length;
  const value = inUse.reduce((sum, m) => sum + m.onHand * m.unitPrice, 0);

  const contact = [
    s.contact && `<div><dt>Contact</dt><dd>${safe(s.contact)}</dd></div>`,
    s.phone && `<div><dt>Phone</dt><dd><a href="${safe(telHref(s.phone))}">${safe(s.phone)}</a></dd></div>`,
    s.address && `<div><dt>Address</dt><dd class="address">${safe(s.address)}</dd></div>`,
  ].filter(Boolean).join("");

  el("supplierDetail").innerHTML = `
    <div class="detail-top">
      <span class="buyer-avatar big">${safe(initials(s.name))}</span>
      <div class="detail-head">
        ${s.isActive ? `<span class="badge badge-converted">Active</span>` : `<span class="badge badge-closed">Switched off</span>`}
        <h2>${safe(s.name)}</h2>
        <p>${s.isActive ? "We buy from this supplier." : "We no longer buy from this supplier; its history stays."}</p>
      </div>
    </div>

    <div class="stat-tiles">
      <div><span>Materials</span><strong>${inUse.length}</strong><small>supplied by them</small></div>
      <div><span>Low stock</span><strong class="${low ? "late" : ""}">${low}</strong><small>${low ? "need buying" : "all fine"}</small></div>
      <div class="wide"><span>Their materials in store</span><strong>${taka(value)}</strong><small>stock value at today's prices</small></div>
    </div>

    <div class="detail-section">
      <h4>Contact</h4>
      ${contact ? `<dl class="detail-spec contact-spec">${contact}</dl>` : `<p class="muted">No contact details yet. Add them with Edit supplier.</p>`}
    </div>`;
}

function drawMaterials() {
  const s = current;
  const list = s.materialList.length
    ? `<ul class="mini-list">${s.materialList.map((m) => `
        <li><a href="stock.html#${m.id}">
          <span><strong>${safe(m.name)}</strong><small>${taka(m.unitPrice)} per ${safe(m.unit)}${m.isActive ? "" : " · switched off"}</small></span>
          <span class="mini-qty ${isLow(m) ? "late" : ""}">${qty(m.onHand)} ${safe(m.unit)}${isLow(m) ? "<small>low</small>" : ""}</span>
        </a></li>`).join("")}</ul>`
    : `<p class="date-state">No materials list this supplier yet. Choose them as the usual supplier on the Stock page.</p>`;

  el("materialsPanel").innerHTML = `
    <h3>Materials <small>${s.materialList.length}</small></h3>
    ${list}
    <button type="button" class="btn btn-outline btn-wide edit-btn" id="editSupplierBtn">Edit supplier</button>`;
  el("editSupplierBtn").addEventListener("click", () => openSupplierBox(s));
}

// ---------- New / edit supplier ----------
function openSupplierBox(s) {
  editingId = s ? s.id : 0;
  el("supplierBoxTitle").textContent = s ? "Edit supplier" : "New supplier";
  el("sName").value = s ? s.name : "";
  el("sContact").value = s ? s.contact : "";
  el("sPhone").value = s ? s.phone : "";
  el("sAddress").value = s ? s.address : "";
  el("sActive").checked = s ? s.isActive : true;
  el("sActiveLine").hidden = !s;
  clearFormErrors(el("supplierForm"), el("supplierMessage"));
  el("supplierBox").showModal();
  el("sName").focus();
}

el("newSupplierBtn").addEventListener("click", () => openSupplierBox(null));
el("supplierCancel").addEventListener("click", () => el("supplierBox").close());

el("supplierForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = el("supplierForm");
  clearFormErrors(form, el("supplierMessage"));
  const body = {
    name: el("sName").value.trim(),
    contact: el("sContact").value.trim(),
    phone: el("sPhone").value.trim(),
    address: el("sAddress").value.trim(),
    isActive: el("sActive").checked,
  };
  if (body.name.length < 2) return showFormError(form, el("supplierMessage"), { field: "name", message: "Please enter the supplier's name." });

  el("supplierSave").disabled = true;
  try {
    const result = editingId
      ? await sendJson("/api/store/suppliers/" + editingId, "PUT", body)
      : await sendJson("/api/store/suppliers", "POST", body);
    if (!result) return;
    if (result.ok) {
      el("supplierBox").close();
      await loadSuppliers();
      const saved = suppliers.find((x) => x.id === result.id);
      if (saved && !TABS.find((t) => t.name === tab).has(saved)) { tab = "All"; drawTabs(); drawList(); }
      await selectSupplier(result.id);
      showToast(result.message);
    } else {
      showFormError(form, el("supplierMessage"), result);
    }
  } catch (error) {
    showFormError(form, el("supplierMessage"), { message: "Can't reach the server. Please try again." });
  }
  el("supplierSave").disabled = false;
});

// ---------- Loading ----------
async function loadSuppliers() {
  const response = await fetch("/api/store/suppliers");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  suppliers = result.suppliers;
  drawTabs();
  drawList();
}

async function startPage() {
  await startStorePage("suppliers");
  try {
    await loadSuppliers();
  } catch (error) {
    el("supplierList").innerHTML = `<div class="empty"><p>Could not load suppliers. Please refresh the page.</p></div>`;
    return;
  }

  const chosen = suppliers.find((s) => s.id === selectedId) || suppliers.find((s) => s.isActive) || suppliers[0];
  if (chosen) {
    if (!TABS.find((t) => t.name === tab).has(chosen)) { tab = "All"; drawTabs(); drawList(); }
    selectSupplier(chosen.id);
  } else {
    el("supplierDetail").innerHTML = `<div class="empty"><p>No suppliers yet. Add one with New supplier.</p></div>`;
    el("materialsPanel").innerHTML = "";
  }
}

startPage();
