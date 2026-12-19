// =========================================================
// GarmentsOMS: Buyer inquiries (Merchandiser)
//   GET  /api/merch/inquiries                 every buyer's inquiries
//   GET  /api/merch/inquiries/{id}            one inquiry + buyer + estimate + quotation
//   POST /api/merch/inquiries/{id}/quotation  send a quotation (cost sheet)
//   POST /api/merch/inquiries/{id}/close      decline the inquiry
// (backend/merchandiser/MerchandiserController.cpp)
//
// Three columns: inbox | design and buyer | costing and quotation.
// =========================================================

const el = (id) => document.getElementById(id);

// Status names on the staff side
const STATUS_LABELS = { Open: "Needs quote", Quoted: "Quoted", Converted: "Ordered", Closed: "Closed" };
const TABS = ["Open", "Quoted", "Converted", "Closed", "All"];
const COST_FIELDS = [
  { id: "fabricCost", label: "Fabric", note: "cloth, dyeing, more for big sizes" },
  { id: "trimsCost",  label: "Small parts & printing", note: "buttons, labels, the print" },
  { id: "cmCost",     label: "Sewing work", note: "wages for cutting and sewing" },
  { id: "overhead",   label: "Factory costs", note: "power, rent, rush fee" },
];

let inquiries = [];
let tab = "Open";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;      // the inquiry that is open (full details)

const badge = (status) => badgeHtml(status, STATUS_LABELS);

// ---------- Tabs, search and the inbox ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((name) => {
    const count = name === "All" ? inquiries.length : inquiries.filter((i) => i.status === name).length;
    return `<button type="button" class="status-tab ${name === tab ? "active" : ""}" data-tab="${name}">${name === "All" ? "All" : STATUS_LABELS[name]}<span>${count}</span></button>`;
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
    (!words || item.styleName.toLowerCase().includes(words) || item.buyerName.toLowerCase().includes(words) || String(item.id) === words));
}

function drawList() {
  const items = visibleInquiries();
  if (items.length === 0) {
    el("inqList").innerHTML = `<div class="empty"><p>${inquiries.length ? "No inquiries here." : "No inquiries from buyers yet."}</p></div>`;
    return;
  }
  el("inqList").innerHTML = items.map((item) => `
    <button type="button" class="inq-card ${item.id === selectedId ? "active" : ""}" data-id="${item.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[item.garment] ? GARMENTS[item.garment].photo : ""}" alt="" style="${photoFocus(item.garment)}">
        <span class="inq-color" style="background:${safe(item.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(item.styleName)}</strong><small>#${item.id}</small></span>
        <span class="inq-meta">${safe(item.buyerName)}</span>
        <span class="inq-meta">${garmentName(item.garment)} · ${item.quantity} pcs · ${niceDate(item.createdAt)}</span>
        ${tab === "All" ? badge(item.status) : ""}
      </span>
    </button>`).join("");
}

el("inqList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectInquiry(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId) selectInquiry(id);
});

// ---------- One inquiry ----------
async function selectInquiry(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("inqDetail").innerHTML = el("quotePanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/inquiries/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("inqDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("quotePanel").innerHTML = "";
      return;
    }
    current = result.inquiry;
    drawDetail();
    drawQuotePanel();
  } catch (error) {
    el("inqDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
  }
}

function drawDetail() {
  const buyer = current.buyer;
  const contact = [
    buyer.contactPerson && `<span>${safe(buyer.contactPerson)}</span>`,
    buyer.email && `<a href="mailto:${safe(buyer.email)}">${safe(buyer.email)}</a>`,
    buyer.phone && `<a href="${safe(telHref(buyer.phone))}">${safe(buyer.phone)}</a>`,
  ].filter(Boolean).join("");

  el("inqDetail").innerHTML =
    inquiryHeaderHtml(current, STATUS_LABELS) +
    `<div class="buyer-box">
       ${personAvatarHtml(buyer.companyName, buyer.photo, "mini")}
       <div class="buyer-box-text">
         <div><small>Buyer</small><strong>${safe(buyer.companyName)}</strong>${buyer.country ? `<em>${safe(buyer.country)}</em>` : ""}</div>
         <div class="buyer-contact">${contact || "<span>No contact details yet</span>"}</div>
       </div>
     </div>` +
    progressHtml(current.status) +
    inquiryBodyHtml(current) +
    lazyDesignFileHtml(current);
  if (el("viewDesignBtn")) el("viewDesignBtn").addEventListener("click", loadDesignFile);
}

// ---------- Design file (Proxy: loaded only when "View design" is clicked) ----------
function lazyDesignFileHtml(item) {
  if (!item.designFileName) return "";
  return `
    <div id="lazyDesignFile">
      <div class="detail-section">
        <h4>Full design <small>from the buyer</small></h4>
        <div class="design-file-view">
          <span class="design-file-icon">FILE</span>
          <span><strong>${safe(item.designFileName)}</strong><small>Click to load the design</small></span>
          <button type="button" class="btn-small" id="viewDesignBtn">View design</button>
        </div>
        <p class="muted" id="designLoadMessage" role="status"></p>
      </div>
    </div>`;
}

async function loadDesignFile() {
  const inquiryId = current.id;
  const button = el("viewDesignBtn");
  const box = el("lazyDesignFile");
  button.disabled = true;
  button.textContent = "Loading…";
  el("designLoadMessage").textContent = "";
  // another inquiry was opened while this one was loading
  const stale = () => selectedId !== inquiryId || el("lazyDesignFile") !== box;
  try {
    const response = await fetch(`/api/merch/inquiries/${inquiryId}/design-file`);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (stale()) return;
    if (!response.ok || !result.ok) throw new Error(result.message || "Could not load the design file.");
    const html = designFileHtml(result.designFile);
    if (!html) throw new Error("The design file is not a PNG, JPG or PDF.");
    box.innerHTML = html;
  } catch (error) {
    if (stale()) return;
    el("designLoadMessage").textContent = error.message;
    button.disabled = false;
    button.textContent = "View design";
  }
}

// ---------- Costing and quotation ----------
const round2 = (value) => Math.round(value * 100) / 100;

function drawQuotePanel() {
  const panel = el("quotePanel");
  const quote = current.quotation;

  // Already quoted (and not sent back by the buyer): show what was sent
  if (quote && current.status !== "Open") {
    const cost = quote.cost;
    panel.innerHTML = `
      <h3>Quotation <small>#Q${quote.id}</small></h3>
      <div class="quote-price">
        <span>Quoted price</span>
        <strong>${taka(quote.price)} <em>/ pc</em></strong>
        <small>${taka(round2(quote.price * current.quantity))} for ${current.quantity} pcs</small>
      </div>
      <dl class="detail-spec">
        <div><dt>Status</dt><dd>${safe(quote.status)}</dd></div>
        <div><dt>Sent</dt><dd>${niceDate(quote.createdAt)}</dd></div>
        <div><dt>Valid until</dt><dd>${niceDateTime(quote.validUntil)}</dd></div>
      </dl>
      <h4 class="quote-sub">What the price is made of (per piece)</h4>
      <dl class="detail-spec">
        ${COST_FIELDS.map((f) => `<div><dt>${f.label}</dt><dd>${taka(cost[f.id])}</dd></div>`).join("")}
        <div><dt>Profit</dt><dd>${cost.marginPct}%</dd></div>
      </dl>
      ${current.status === "Converted" ? `<a class="btn btn-dark btn-wide" href="orders.html#inquiry-${current.id}">Open the order</a>` : ""}`;
    return;
  }

  if (current.status !== "Open") {
    panel.innerHTML = `<h3>Quotation</h3><p class="muted">This inquiry was closed without a quotation.</p>`;
    return;
  }

  // Waiting for a quote: the cost sheet.
  // If the buyer turned down an earlier price, say so.
  const start = current.suggestion;
  const earlier = quote
    ? `<p class="rejected-note">The buyer ${quote.status === "Expired" ? "asked for a new price after" : "rejected"}
         ${taka(quote.price)} / pc (sent ${niceDate(quote.createdAt)}). Send a new quotation.</p>`
    : "";
  panel.innerHTML = `
    <h3>Make a quotation <small>৳ per piece</small></h3>
    ${earlier}

    <div class="estimate-box">
      <div><span>System estimate</span><strong>${taka(current.estimate.unitPrice)}</strong></div>
      <div><span>Buyer's target</span><strong>${current.targetPrice ? taka(current.targetPrice) : "—"}</strong></div>
    </div>

    <form id="quoteForm" novalidate>
      <div class="cost-grid">
        ${COST_FIELDS.map((f) => `
          <label class="cost-field">
            <span>${f.label}<small>${f.note}</small></span>
            <input type="number" min="0" step="0.01" id="${f.id}" value="${start[f.id]}">
          </label>`).join("")}
        <label class="cost-field">
          <span>Profit (%)<small>a percent of the cost, added on top</small></span>
          <span class="pct-input"><input type="number" min="0" max="300" step="0.5" id="marginPct" value="${start.marginPct}"><em>%</em></span>
        </label>
      </div>
      <button type="button" class="link-btn" id="resetCosts">Start again from the estimate</button>

      <div class="quote-result">
        <div><span>Cost per piece</span><strong id="costTotal"></strong></div>
        <div><span>+ profit (<b id="marginPctShown"></b>% of the cost)</span><strong id="marginAmount"></strong></div>
        <div class="quote-final"><span>Quoted price</span><strong id="quotedPrice"></strong></div>
        <div><span>Order total (${current.quantity} pcs)</span><strong id="orderTotal"></strong></div>
        <p class="compare" id="compareNote"></p>
        <p class="compare">The buyer has 24 hours to accept this price. After that it runs out.</p>
      </div>

      <!-- Stays at the bottom of the column, so it is always visible -->
      <div class="quote-actions">
        <div class="pinned-price"><span>Quoted price</span><strong id="pinnedPrice"></strong></div>
        <p class="form-message" id="quoteMessage" role="status"></p>
        <button type="submit" class="btn btn-dark btn-wide" id="sendBtn">Send quotation to buyer</button>
        <button type="button" class="link-btn danger" id="closeBtn">Close inquiry (can't make it)</button>
      </div>
    </form>`;

  const form = el("quoteForm");
  form.addEventListener("input", updateQuoteResult);
  form.addEventListener("submit", (event) => { event.preventDefault(); sendQuotation(); });
  el("resetCosts").addEventListener("click", () => {
    COST_FIELDS.forEach((f) => (el(f.id).value = start[f.id]));
    el("marginPct").value = start.marginPct;
    updateQuoteResult();
  });
  el("closeBtn").addEventListener("click", closeInquiry);
  updateQuoteResult();
}

function readCosts() {
  const costs = {};
  [...COST_FIELDS.map((f) => f.id), "marginPct"].forEach((id) => (costs[id] = Number(el(id).value) || 0));
  return costs;
}

// The same sum MySQL does in cost_sheets.quoted_price
function updateQuoteResult() {
  const c = readCosts();
  const cost = c.fabricCost + c.trimsCost + c.cmCost + c.overhead;
  const price = round2(cost * (1 + c.marginPct / 100));
  el("costTotal").textContent = taka(cost);
  el("marginAmount").textContent = taka(price - cost);
  el("marginPctShown").textContent = c.marginPct;   // the same % as the box above, so 15% and ৳98 read as one thing
  el("quotedPrice").textContent = taka(price);
  el("pinnedPrice").textContent = taka(price) + " / pc";
  el("orderTotal").textContent = taka(round2(price * current.quantity));

  // Compare with what the buyer hoped for
  const note = el("compareNote");
  const target = Number(current.targetPrice);
  if (target > 0) {
    const diff = round2(price - target);
    note.className = "compare " + (diff <= 0 ? "good" : "warn");
    note.textContent = diff <= 0
      ? `${taka(-diff)} under the buyer's target.`
      : `${taka(diff)} over the buyer's target.`;
  } else {
    const diff = round2(price - current.estimate.unitPrice);
    note.className = "compare";
    note.textContent = `${taka(Math.abs(diff))} ${diff >= 0 ? "above" : "below"} the system estimate.`;
  }
}

async function postAction(path, body) {
  const response = await fetch(path, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(body || {}),
  });
  if (response.status === 401) { location.replace("/auth/login.html"); return null; }
  return response.json();
}

async function sendQuotation() {
  const costs = readCosts();
  const message = el("quoteMessage");
  if (costs.fabricCost + costs.trimsCost + costs.cmCost + costs.overhead <= 0) {
    message.className = "form-message fail";
    message.textContent = "Fill in the costs.";
    return;
  }

  el("sendBtn").disabled = true;
  el("sendBtn").textContent = "Sending…";
  try {
    const result = await postAction(`/api/merch/inquiries/${current.id}/quotation`, costs);
    if (!result) return;
    if (result.ok) {
      await reloadAfterChange(result.message);
      return;
    }
    message.className = "form-message fail";
    message.textContent = result.message;
  } catch (error) {
    message.className = "form-message fail";
    message.textContent = "Can't reach the server. Please try again.";
  }
  el("sendBtn").disabled = false;
  el("sendBtn").textContent = "Send quotation to buyer";
}

async function closeInquiry() {
  if (!confirm(`Close inquiry #${current.id}? The buyer will see it as closed.`)) return;
  try {
    const result = await postAction(`/api/merch/inquiries/${current.id}/close`);
    if (!result) return;
    if (result.ok) await reloadAfterChange(result.message);
    else { el("quoteMessage").className = "form-message fail"; el("quoteMessage").textContent = result.message; }
  } catch (error) {
    el("quoteMessage").className = "form-message fail";
    el("quoteMessage").textContent = "Can't reach the server. Please try again.";
  }
}

// After sending or closing: refresh the inbox counts and the open inquiry
async function reloadAfterChange(text) {
  await loadInquiries();
  await selectInquiry(current.id);
  showToast(text);
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3000);
}

// ---------- Start ----------
async function loadInquiries() {
  const response = await fetch("/api/merch/inquiries");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  inquiries = result.inquiries;
  drawTabs();
  drawList();
}

async function startPage() {
  await startMerchandiserPage("inquiries");
  try {
    await loadInquiries();
  } catch (error) {
    el("inqList").innerHTML = `<div class="empty"><p>Could not load inquiries. Please refresh the page.</p></div>`;
    return;
  }

  // Open the one from the address (#12), otherwise the oldest one that needs a quote
  if (!inquiries.some((i) => i.id === selectedId)) {
    const waiting = inquiries.filter((i) => i.status === "Open");
    selectedId = waiting.length ? waiting[waiting.length - 1].id : (inquiries[0] || {}).id || null;
  }
  const chosen = inquiries.find((i) => i.id === selectedId);
  if (chosen && chosen.status !== tab) { tab = chosen.status; drawTabs(); drawList(); }

  if (selectedId) selectInquiry(selectedId);
  else {
    el("inqDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
    el("quotePanel").innerHTML = "";
  }
}

startPage();
