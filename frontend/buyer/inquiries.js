// =========================================================
// GarmentsOMS: My Inquiries (Buyer)
//   GET /api/buyer/inquiries        the list (newest first)
//   GET /api/buyer/inquiries/{id}   one inquiry with its prints and sizes
// (backend/buyer/BuyerController.cpp)
//
// Opening inquiries.html#12 selects inquiry 12 straight away.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = ["All", "Open", "Quoted", "Converted", "Closed"];

let inquiries = [];     // the list from the server
let tab = "All";
let selectedId = Number(location.hash.slice(1)) || null;

// Status names on the buyer's side
const STATUS_LABELS = { Open: "Waiting for quote", Quoted: "Quote ready", Converted: "Order placed", Closed: "Closed" };
const badge = (status) => badgeHtml(status, STATUS_LABELS);

// ---------- Tabs and search ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((name) => {
    const count = name === "All" ? inquiries.length : inquiries.filter((i) => i.status === name).length;
    const label = name === "All" ? "All" : STATUS_LABELS[name];
    return `<button type="button" class="status-tab ${name === tab ? "active" : ""}" data-tab="${name}">${label}<span>${count}</span></button>`;
  }).join("");
}

el("statusTabs").addEventListener("click", (event) => {
  const button = event.target.closest("[data-tab]");
  if (!button) return;
  tab = button.dataset.tab;
  drawTabs();
  drawList();
});

el("searchInput").addEventListener("input", drawList);

function visibleInquiries() {
  const words = el("searchInput").value.trim().toLowerCase().replace(/^#/, "");
  return inquiries.filter((item) =>
    (tab === "All" || item.status === tab) &&
    (!words || item.styleName.toLowerCase().includes(words) || String(item.id) === words));
}

// ---------- The list ----------
function drawList() {
  const list = el("inqList");

  if (inquiries.length === 0) {
    list.innerHTML = `
      <div class="empty">
        <svg viewBox="0 0 24 24"><path d="M5 4h14v16H5zM9 9h6M9 13h6M9 17h3"/></svg>
        <p><strong>No inquiries yet.</strong> Design a garment and request a quote to see it here.</p>
        <a href="studio.html" class="btn btn-camel">Open Design Studio</a>
      </div>`;
    return;
  }

  const items = visibleInquiries();
  if (items.length === 0) {
    list.innerHTML = `<div class="empty"><p>No inquiries match.</p></div>`;
    return;
  }

  list.innerHTML = items.map((item) => `
    <button type="button" class="inq-card ${item.id === selectedId ? "active" : ""}" data-id="${item.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[item.garment] ? GARMENTS[item.garment].photo : ""}" alt="" style="${photoFocus(item.garment)}">
        <span class="inq-color" style="background:${safe(item.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(item.styleName)}</strong><small>#${item.id} · ${niceDate(item.createdAt)}</small></span>
        <span class="inq-meta">${garmentName(item.garment)} · ${labelOf(FABRICS, item.fabric)} · ${safe(item.colorName)} · ${item.quantity} pcs</span>
      </span>
      <span class="inq-side">
        ${badge(item.status)}
        <strong>${taka(item.estTotal)}</strong>
      </span>
    </button>`).join("");
}

el("inqList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectInquiry(Number(card.dataset.id));
});

// ---------- The details ----------
function drawNothingSelected() {
  el("inqDetail").innerHTML = `<div class="empty"><p>Select an inquiry to see its details.</p></div>`;
}

async function selectInquiry(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);   // so a refresh keeps the same inquiry open
  drawList();
  el("inqDetail").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/buyer/inquiries/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("inqDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      return;
    }
    drawDetail(result.inquiry);
  } catch (error) {
    el("inqDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
  }
}

function drawDetail(item) {
  // The view itself is shared with the staff pages (shared/inquiry-view.js)
  el("inqDetail").innerHTML =
    inquiryHeaderHtml(item, STATUS_LABELS) +
    progressHtml(item.status) +
    (item.status === "Quoted"
      ? `<a class="btn btn-dark quote-link" href="quotations.html#inquiry-${item.id}">See the quotation &amp; decide</a>`
      : item.status === "Converted"
      ? `<a class="btn btn-dark quote-link" href="orders.html#inquiry-${item.id}">Track the order</a>`
      : "") +
    inquiryBodyHtml(item) +
    `<p class="muted small">The estimate was worked out when you sent the design. The quotation from our team is the final price.</p>`;
}

// The #number in the address changed (e.g. a link to inquiries.html#12): open that inquiry
window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && inquiries.some((i) => i.id === id)) selectInquiry(id);
});

// ---------- Start ----------
async function startPage() {
  await startBuyerPage("inquiries");

  try {
    const response = await fetch("/api/buyer/inquiries");
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    inquiries = result.inquiries;
  } catch (error) {
    el("inqList").innerHTML = `<div class="empty"><p>Could not load your inquiries. Please refresh the page.</p></div>`;
    return;
  }

  drawTabs();
  // Open the one from the address (#12), otherwise the newest
  if (!inquiries.some((i) => i.id === selectedId)) selectedId = inquiries.length ? inquiries[0].id : null;
  drawList();
  if (selectedId) selectInquiry(selectedId); else drawNothingSelected();
}

startPage();
