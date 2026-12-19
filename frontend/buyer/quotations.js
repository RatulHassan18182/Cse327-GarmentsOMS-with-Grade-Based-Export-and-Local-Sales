// =========================================================
// GarmentsOMS: Quotations (Buyer)
//   GET  /api/buyer/quotations                prices sent by the factory
//   GET  /api/buyer/inquiries/{id}            the design behind a quotation
//   POST /api/buyer/quotations/{id}/accept    place the order
//   POST /api/buyer/quotations/{id}/reject    turn it down (the factory can send a new price)
// (backend/buyer/BuyerController.cpp)
//
// Opening quotations.html#12 selects quotation 12;
// quotations.html#inquiry-17 selects the newest quotation of inquiry 17.
// =========================================================

const el = (id) => document.getElementById(id);

const QUOTE_LABELS = { Sent: "Waiting for you", Accepted: "Accepted", Rejected: "Rejected", Expired: "Expired" };
const INQUIRY_LABELS = { Open: "Waiting for quote", Quoted: "Quote ready", Converted: "Order placed", Closed: "Closed" };
const TABS = ["Sent", "Accepted", "Rejected", "Expired", "All"];

let quotations = [];
let tab = "Sent";
let selectedId = null;
let current = null;   // the selected quotation

// ---------- Tabs, search, list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((name) => {
    const count = name === "All" ? quotations.length : quotations.filter((q) => q.status === name).length;
    return `<button type="button" class="status-tab ${name === tab ? "active" : ""}" data-tab="${name}">${name === "All" ? "All" : QUOTE_LABELS[name]}<span>${count}</span></button>`;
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

function visibleQuotations() {
  const words = el("searchInput").value.trim().toLowerCase().replace(/^#/, "");
  return quotations.filter((q) =>
    (tab === "All" || q.status === tab) &&
    (!words || q.styleName.toLowerCase().includes(words) || String(q.inquiryId) === words || String(q.id) === words));
}

function drawList() {
  if (quotations.length === 0) {
    el("quoteList").innerHTML = `
      <div class="empty">
        <svg viewBox="0 0 24 24"><path d="M12 3v18M16.5 7.5C16 6 14.3 5 12 5c-2.8 0-4.5 1.3-4.5 3.2 0 4.3 9 2.3 9 6.6 0 2-1.8 3.2-4.5 3.2-2.4 0-4.1-1-4.6-2.6"/></svg>
        <p><strong>No quotations yet.</strong> When our team prices one of your designs, it appears here.</p>
        <a href="inquiries.html" class="btn btn-camel">See my inquiries</a>
      </div>`;
    return;
  }
  const items = visibleQuotations();
  if (items.length === 0) {
    el("quoteList").innerHTML = `<div class="empty"><p>Nothing here.</p></div>`;
    return;
  }
  el("quoteList").innerHTML = items.map((q) => `
    <button type="button" class="inq-card ${q.id === selectedId ? "active" : ""}" data-id="${q.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[q.garment] ? GARMENTS[q.garment].photo : ""}" alt="" style="${photoFocus(q.garment)}">
        <span class="inq-color" style="background:${safe(q.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(q.styleName)}</strong><small>#${q.inquiryId} · ${niceDate(q.createdAt)}</small></span>
        <span class="inq-meta">${q.quantity} pcs · ${taka(q.price)} / pc</span>
      </span>
      <span class="inq-side">
        ${badgeHtml(q.status, QUOTE_LABELS)}
        <strong>${taka(q.price * q.quantity)}</strong>
      </span>
    </button>`).join("");
}

el("quoteList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectQuotation(Number(card.dataset.id));
});

// ---------- One quotation ----------
async function selectQuotation(id) {
  selectedId = id;
  current = quotations.find((q) => q.id === id);
  history.replaceState(null, "", "#" + id);
  drawList();
  if (!current) return;

  el("quoteDetail").innerHTML = `<div class="empty"><p>Loading…</p></div>`;
  try {
    const response = await fetch("/api/buyer/inquiries/" + current.inquiryId);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;
    drawDetail(result.ok ? result.inquiry : null);
  } catch (error) {
    el("quoteDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
  }
}

function drawDetail(inquiry) {
  const q = current;
  const total = q.price * q.quantity;

  // How the price compares with what the buyer hoped for / our first estimate
  const target = Number(q.targetPrice);
  const compareTo = target > 0 ? { name: "your target", value: target } : { name: "the first estimate", value: q.estUnitPrice };
  const diff = Math.round((q.price - compareTo.value) * 100) / 100;
  const compare = diff <= 0
    ? `<p class="compare good">${taka(-diff)} / pc below ${compareTo.name} (${taka(compareTo.value)}).</p>`
    : `<p class="compare warn">${taka(diff)} / pc above ${compareTo.name} (${taka(compareTo.value)}).</p>`;

  // What can be done now
  let state = "", actions = "";
  if (q.status === "Sent") {
    const left = timeLeft(q.validUntil);
    state = `<p class="valid-note">This price is valid for 24 hours: until <strong>${niceDateTime(q.validUntil)}</strong>${left ? " · " + left : ""}</p>`;
    actions = `
      <div class="decision">
        <p class="form-message" id="decisionMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="acceptBtn">Accept &amp; place order</button>
        <button type="button" class="link-btn danger" id="rejectBtn">Reject this price</button>
      </div>`;
  } else if (q.status === "Accepted") {
    state = `<p class="order-note">Order <strong>${safe(q.poNumber)}</strong> placed. We'll keep you posted as it moves to sampling and production.</p>
      <a class="btn btn-dark quote-link" href="orders.html#inquiry-${q.inquiryId}">Track this order</a>`;
  } else if (q.status === "Expired") {
    state = `<p class="valid-note expired">This price ran out on ${niceDateTime(q.validUntil)} (a price is valid for 24 hours).</p>`;
    actions = q.inquiryStatus === "Quoted" ? `
      <div class="decision">
        <p class="form-message" id="decisionMessage" role="status"></p>
        <button type="button" class="btn btn-dark btn-wide" id="rejectBtn">Ask for a new price</button>
      </div>` : "";
  } else {
    state = `<p class="valid-note">You rejected this price${q.inquiryStatus === "Open" ? ". Our team is preparing a new one." : "."}</p>`;
  }

  el("quoteDetail").innerHTML = `
    ${inquiry ? inquiryHeaderHtml(inquiry, INQUIRY_LABELS) : ""}

    <div class="price-card">
      <div>
        <span>Price per piece</span>
        <strong>${taka(q.price)}</strong>
      </div>
      <div>
        <span>Total for ${q.quantity} pcs</span>
        <strong>${taka(total)}</strong>
      </div>
    </div>
    ${compare}
    ${state}
    ${actions}
    ${inquiry ? inquiryBodyHtml(inquiry) : ""}`;

  if (el("acceptBtn")) el("acceptBtn").addEventListener("click", askToAccept);
  if (el("rejectBtn")) el("rejectBtn").addEventListener("click", reject);
}

// ---------- Accept / reject ----------
function askToAccept() {
  const q = current;
  el("confirmText").textContent =
    `${q.styleName}: ${q.quantity} pcs × ${taka(q.price)} = ${taka(q.price * q.quantity)}. ` +
    "This becomes a purchase order and our factory starts work.";
  el("confirmBox").showModal();
}
el("confirmNo").addEventListener("click", () => el("confirmBox").close());
el("confirmYes").addEventListener("click", () => {
  el("confirmBox").close();
  decide("accept");
});

function reject() {
  const expired = current.status === "Expired";
  if (!expired && !confirm("Reject this price? Our team can then send you a new one.")) return;
  decide("reject");
}

async function decide(action) {
  const message = el("decisionMessage");
  document.querySelectorAll(".decision button").forEach((b) => (b.disabled = true));
  try {
    const response = await fetch(`/api/buyer/quotations/${current.id}/${action}`, { method: "POST" });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadQuotations();
      tab = action === "accept" ? "Accepted" : "All";
      drawTabs();
      await selectQuotation(current.id);
      showToast(result.message);
      return;
    }
    message.className = "form-message fail";
    message.textContent = result.message;
  } catch (error) {
    message.className = "form-message fail";
    message.textContent = "Can't reach the server. Please try again.";
  }
  document.querySelectorAll(".decision button").forEach((b) => (b.disabled = false));
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}

// ---------- Start ----------
async function loadQuotations() {
  const response = await fetch("/api/buyer/quotations");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  quotations = result.quotations;
}

// "#12" = quotation 12, "#inquiry-17" = the newest quotation of inquiry 17
function quotationFromAddress() {
  const hash = location.hash.slice(1);
  if (hash.startsWith("inquiry-")) {
    const found = quotations.find((q) => q.inquiryId === Number(hash.slice(8)));   // newest first
    return found ? found.id : null;
  }
  return quotations.some((q) => q.id === Number(hash)) ? Number(hash) : null;
}

window.addEventListener("hashchange", () => {
  const id = quotationFromAddress();
  if (id && id !== selectedId) selectQuotation(id);
});

async function startPage() {
  await startBuyerPage("quotations");
  try {
    await loadQuotations();
  } catch (error) {
    el("quoteList").innerHTML = `<div class="empty"><p>Could not load your quotations. Please refresh the page.</p></div>`;
    return;
  }

  selectedId = quotationFromAddress();
  if (!selectedId) {
    const waiting = quotations.find((q) => q.status === "Sent");
    selectedId = waiting ? waiting.id : (quotations[0] || {}).id || null;
  }
  const chosen = quotations.find((q) => q.id === selectedId);
  tab = chosen ? chosen.status : (quotations.some((q) => q.status === "Sent") ? "Sent" : "All");
  drawTabs();
  drawList();
  if (selectedId) selectQuotation(selectedId);
  else el("quoteDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
}

startPage();
