// =========================================================
// GarmentsOMS: Buyers (Merchandiser)
//   GET /api/merch/buyers        every buyer company with its numbers
//   GET /api/merch/buyers/{id}   one buyer with all their inquiries and orders
// (backend/merchandiser/MerchandiserController.cpp)
//
// Read only: buyers keep their company details up to date themselves
// (Buyer Portal -> My Company).
// Three columns: buyers | company, contact and numbers | their orders and inquiries.
// =========================================================

const el = (id) => document.getElementById(id);

const INQUIRY_LABELS = { Open: "Needs quote", Quoted: "Quoted", Converted: "Ordered", Closed: "Closed" };

// "Needs attention" = something is going on: an inquiry or an order not finished
const hasWork = (b) => b.openInquiries > 0 || b.activeOrders > 0;
const TABS = [
  { name: "All",       has: () => true },
  { name: "Active",    has: hasWork },
  { name: "No orders", has: (b) => b.orders === 0 },
];

let buyers = [];
let tab = "All";
let selectedId = Number(location.hash.slice(1)) || null;


const plural = (count, word) => `${count} ${word}${count === 1 ? "" : "s"}`;

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${buyers.filter(t.has).length}</span>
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

function visibleBuyers() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  return buyers.filter((b) => inTab(b) && (!words ||
    [b.companyName, b.contactPerson, b.email, b.phone, b.country].some((text) => text.toLowerCase().includes(words))));
}

function drawList() {
  const items = visibleBuyers();
  if (items.length === 0) {
    el("buyerList").innerHTML = `<div class="empty"><p>${buyers.length ? "No buyers match." : "No buyers yet. They appear when a buyer signs up."}</p></div>`;
    return;
  }
  el("buyerList").innerHTML = items.map((b) => `
    <button type="button" class="inq-card buyer-card ${b.id === selectedId ? "active" : ""}" data-id="${b.id}">
      ${personAvatarHtml(b.companyName, b.photo)}
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(b.companyName)}</strong></span>
        <span class="inq-meta">${[b.contactPerson || b.email, b.country].filter(Boolean).map(safe).join(" · ") || "No contact details"}</span>
        <span class="inq-meta">${plural(b.orders, "order")} · ${taka(b.orderValue)}</span>
        ${b.openInquiries ? `<span class="review-tag">${plural(b.openInquiries, "open inquiry").replace("inquirys", "inquiries")}</span>` : ""}
      </span>
    </button>`).join("");
}

el("buyerList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectBuyer(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && buyers.some((b) => b.id === id)) selectBuyer(id);
});

// ---------- One buyer ----------
async function selectBuyer(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("buyerDetail").innerHTML = el("activityPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/buyers/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("buyerDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("activityPanel").innerHTML = "";
      return;
    }
    drawDetail(result.buyer);
    drawActivity(result.buyer);
  } catch (error) {
    el("buyerDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("activityPanel").innerHTML = "";
  }
}

function drawDetail(b) {
  // Only the details the buyer has filled in
  const contact = [
    b.contactPerson && `<div><dt>Contact</dt><dd>${safe(b.contactPerson)}</dd></div>`,
    b.email && `<div><dt>Email</dt><dd><a href="mailto:${safe(b.email)}">${safe(b.email)}</a></dd></div>`,
    b.phone && `<div><dt>Phone</dt><dd><a href="${safe(telHref(b.phone))}">${safe(b.phone)}</a></dd></div>`,
    b.country && `<div><dt>Country</dt><dd>${safe(b.country)}</dd></div>`,
    b.address && `<div><dt>Address</dt><dd class="address">${safe(b.address)}</dd></div>`,
  ].filter(Boolean).join("");

  const missing = ["contactPerson", "email", "phone", "country", "address"].filter((field) => !b[field]).length;

  el("buyerDetail").innerHTML = `
    <div class="detail-top">
      ${personAvatarHtml(b.companyName, b.photo, "big")}
      <div class="detail-head">
        ${hasWork(b) ? `<span class="badge badge-converted">Active</span>` : `<span class="badge badge-closed">Quiet</span>`}
        <h2>${safe(b.companyName)}</h2>
        <p>${b.joinedOn ? "Buyer since " + niceDate(b.joinedOn) : "No portal account"}${b.username ? ` · login <strong>${safe(b.username)}</strong>` : ""}</p>
      </div>
    </div>

    <div class="stat-tiles">
      <div><span>Inquiries</span><strong>${b.inquiries}</strong><small>${b.openInquiries} open</small></div>
      <div><span>Orders</span><strong>${b.orders}</strong><small>${b.activeOrders} in progress</small></div>
      <div class="wide"><span>Order value</span><strong>${taka(b.orderValue)}</strong>
        <small>${b.lastActivity ? "last activity " + niceDate(b.lastActivity) : "no activity yet"}</small></div>
    </div>
    ${b.samplesToReview ? `<p class="rejected-note waiting-note">${plural(b.samplesToReview, "sample")} waiting for this buyer's answer.</p>` : ""}

    <div class="detail-section">
      <h4>Contact</h4>
      ${contact ? `<dl class="detail-spec contact-spec">${contact}</dl>` : `<p class="muted">No contact details yet.</p>`}
      ${missing ? `<p class="hint-line">${plural(missing, "detail")} not filled in. The buyer adds them under My Company.</p>` : ""}
    </div>`;
}

function drawActivity(b) {
  const orders = b.orderList.length
    ? `<ul class="mini-list">${b.orderList.map((o) => `
        <li><a href="orders.html#${o.id}">
          <span><strong>${safe(o.styleName)}</strong><small>${safe(o.poNumber)} · ${o.quantity} pcs · ${taka(o.total)}</small></span>
          ${badgeHtml(o.status, ORDER_LABELS)}
        </a></li>`).join("")}</ul>`
    : `<p class="date-state">No orders yet.</p>`;

  const inquiries = b.inquiryList.length
    ? `<ul class="mini-list">${b.inquiryList.map((i) => `
        <li><a href="inquiries.html#${i.id}">
          <span><strong>${safe(i.styleName)}</strong><small>#${i.id} · ${garmentName(i.garment)} · ${i.quantity} pcs · ${niceDate(i.createdAt)}</small></span>
          ${badgeHtml(i.status, INQUIRY_LABELS)}
        </a></li>`).join("")}</ul>`
    : `<p class="date-state">No inquiries yet.</p>`;

  el("activityPanel").innerHTML = `
    <h3>Orders <small>${b.orders}</small></h3>
    ${orders}
    <h3 class="second">Inquiries <small>${b.inquiries}</small></h3>
    ${inquiries}`;
}

// ---------- Start ----------
async function startPage() {
  await startMerchandiserPage("buyers");
  try {
    const response = await fetch("/api/merch/buyers");
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    buyers = result.buyers;
  } catch (error) {
    el("buyerList").innerHTML = `<div class="empty"><p>Could not load buyers. Please refresh the page.</p></div>`;
    return;
  }

  drawTabs();
  // The one from the address (#18), otherwise the first in the list
  if (!buyers.some((b) => b.id === selectedId)) selectedId = buyers.length ? buyers[0].id : null;
  drawList();
  if (selectedId) selectBuyer(selectedId);
  else {
    el("buyerDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
    el("activityPanel").innerHTML = "";
  }
}

startPage();
