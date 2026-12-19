// =========================================================
// GarmentsOMS: My Orders (Buyer)
//   GET /api/buyer/orders        the buyer's purchase orders (newest first)
//   GET  /api/buyer/orders/{id}              one order with its sizes, status history and samples
//   POST /api/buyer/samples/{id}/approve     { remarks }  approve a sample
//   POST /api/buyer/samples/{id}/reject      { remarks }  ask for changes
//   POST /api/buyer/invoices/{id}/pay        a SIMULATED bank transfer { amount, method, bankName, fromAccount, lcNumber };
//                                            it waits until the factory confirms the money arrived
// (backend/buyer/BuyerController.cpp)
//
// An order is made when the buyer accepts a quotation. The factory moves it
// along the steps (shared/order-view.js); the buyer follows it here.
// During sampling the factory sends samples; the buyer approves them here
// (production starts only after an approved sample).
// Opening orders.html#5 selects order 5; orders.html#inquiry-17 the order made from inquiry 17.
// =========================================================

const el = (id) => document.getElementById(id);

// Sample status names on the buyer's side
const SAMPLE_LABELS = { Pending: "Being made", Submitted: "Waiting for you", Approved: "Approved", Rejected: "Changes requested" };

// Tabs group the steps: everything before shipping is "In progress"
const TABS = [
  { name: "All",         has: () => true },
  { name: "In progress", has: (o) => !["Shipped", "Closed", "Cancelled"].includes(o.status) },
  { name: "Shipped",     has: (o) => o.status === "Shipped" },
  { name: "Delivered",   has: (o) => o.status === "Closed" },
  { name: "Cancelled",   has: (o) => o.status === "Cancelled" },
];

let orders = [];
let tab = "All";
let selectedId = null;
let currentOrder = null;   // the open order (for paying its invoice)

// ---------- Tabs, search, list ----------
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
  const words = el("searchInput").value.trim().toLowerCase().replace(/^#/, "");
  const inTab = TABS.find((t) => t.name === tab).has;
  return orders.filter((o) => inTab(o) &&
    (!words || o.styleName.toLowerCase().includes(words) || o.poNumber.toLowerCase().includes(words)));
}

function drawList() {
  if (orders.length === 0) {
    el("orderList").innerHTML = `
      <div class="empty">
        <svg viewBox="0 0 24 24"><path d="M3 7h13v10H3zM16 10h3.5L21 13v4h-5M7 19.5a1.5 1.5 0 1 0 0-3 1.5 1.5 0 0 0 0 3zM17 19.5a1.5 1.5 0 1 0 0-3 1.5 1.5 0 0 0 0 3z"/></svg>
        <p><strong>No orders yet.</strong> Accept a quotation and your order appears here.</p>
        <a href="quotations.html" class="btn btn-camel">See my quotations</a>
      </div>`;
    return;
  }
  const items = visibleOrders();
  if (items.length === 0) {
    el("orderList").innerHTML = `<div class="empty"><p>No orders match.</p></div>`;
    return;
  }
  el("orderList").innerHTML = items.map((o) => `
    <button type="button" class="inq-card ${o.id === selectedId ? "active" : ""}" data-id="${o.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
        <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(o.styleName)}</strong><small>${safe(o.poNumber)} · ${niceDate(o.orderDate)}</small></span>
        <span class="inq-meta">${garmentName(o.garment)} · ${safe(o.colorName)} · ${o.quantity} pcs · ${deliveryText(o)}</span>
        ${o.samplesToReview ? `<span class="review-tag">${o.samplesToReview === 1 ? "Sample" : o.samplesToReview + " samples"} to review</span>` : ""}
      </span>
      <span class="inq-side">
        ${badgeHtml(o.status, ORDER_LABELS)}
        <strong>${taka(o.total)}</strong>
      </span>
    </button>`).join("");
}

el("orderList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectOrder(Number(card.dataset.id));
});

// ---------- Delivery date ----------
// Short text for the list, e.g. "due 20 Jan 2027"
function deliveryText(order) {
  if (order.status === "Closed") return "delivered";
  return order.deliveryDate ? "due " + niceDate(order.deliveryDate) : "date to be fixed";
}

// The line under the price in the details
function deliveryNote(order) {
  if (order.status === "Cancelled") return "";   // the tracker above says why
  if (order.status === "Closed") return `<p class="valid-note">This order is complete.</p>`;
  if (order.status === "Shipped") return `<p class="valid-note">Your order is on its way.</p>`;
  if (!order.deliveryDate) return `<p class="valid-note">Our team will confirm the delivery date with you.</p>`;
  const days = daysUntil(order.deliveryDate);
  const left = days > 1 ? `${days} days left` : days === 1 ? "1 day left" : days === 0 ? "due today" : `${-days} days late`;
  return `<p class="valid-note ${days < 0 ? "expired" : ""}">Delivery by <strong>${niceDate(order.deliveryDate)}</strong> · ${left}</p>`;
}

// ---------- One order ----------
async function selectOrder(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);   // so a refresh keeps the same order open
  drawList();
  el("orderDetail").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/buyer/orders/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("orderDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      return;
    }
    currentOrder = result.order;
    drawDetail(result.order);
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
  }
}

function drawDetail(order) {
  const garment = GARMENTS[order.garment] || {};
  el("orderDetail").innerHTML = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(order.garment)}">
        <span class="chip-dot" style="background:${safe(order.colorHex)}" title="${safe(order.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badgeHtml(order.status, ORDER_LABELS)}
        <h2>${safe(order.styleName)}</h2>
        <p>${safe(order.poNumber)} · ordered ${niceDate(order.orderDate)}</p>
      </div>
    </div>

    ${orderTrackHtml(order)}

    <div class="price-card">
      <div><span>Price per piece</span><strong>${taka(order.unitPrice)}</strong></div>
      <div><span>Total for ${order.quantity} pcs</span><strong>${taka(order.total)}</strong></div>
    </div>
    ${deliveryNote(order)}

    ${shipmentHtml(order)}

    ${invoiceHtml(order)}

    ${samplesHtml(order)}

    <div class="detail-columns">
      <div class="detail-section">
        <h4>Garment</h4>
        <dl class="detail-spec">
          <div><dt>Garment</dt><dd>${garmentName(order.garment)}</dd></div>
          <div><dt>Fabric</dt><dd>${labelOf(FABRICS, order.fabric)}</dd></div>
          <div><dt>Colour</dt><dd>${safe(order.colorName)}</dd></div>
        </dl>
      </div>
      <div class="detail-section">
        <h4>Order</h4>
        <dl class="detail-spec">
          <div><dt>PO no.</dt><dd>${safe(order.poNumber)}</dd></div>
          <div><dt>Style no.</dt><dd>${safe(order.styleNo)}</dd></div>
          <div><dt>Ordered</dt><dd>${niceDate(order.orderDate)}</dd></div>
          <div><dt>Delivery</dt><dd>${order.deliveryDate ? niceDate(order.deliveryDate) : "To be fixed"}</dd></div>
        </dl>
      </div>
    </div>

    ${orderDesignHtml(order.id)}

    <div class="detail-section">
      <h4>Sizes <small>${order.quantity} pcs</small></h4>
      <div class="size-chips">${order.sizes.map((s) => `<span><strong>${safe(s.size)}</strong>${s.quantity}</span>`).join("")}</div>
    </div>

    <a class="btn btn-outline quote-link" href="inquiries.html#${order.inquiryId}">See the design &amp; printing</a>`;
}

// The shipment, once it has left the factory: carrier, BL/AWB, dates and the packing list
function shipmentHtml(order) {
  const s = order.shipment;
  if (!s || s.status === "Preparing") return "";
  const short = order.quantity - s.pieces;
  return `
    <div class="detail-section shipment-box">
      <h4>Shipment ${badgeHtml(s.status, SHIPMENT_LABELS)}</h4>
      ${shipmentFactsHtml(s)}
      <p class="shipment-note">${s.pieces} pcs in ${s.cartons.length} cartons · ${kg(s.grossWeight)} total weight${short > 0
        ? ` · ${short} pcs did not pass our export quality check and were not shipped` : ""}</p>
      <details class="packing-details">
        <summary>Packing list</summary>
        ${packingListHtml(s)}
      </details>
    </div>`;
}

// The invoice for what was shipped: amount, paid, balance, and the full invoice on click
function invoiceHtml(order) {
  const v = order.invoice;
  if (!v) return "";
  return `
    <div class="detail-section">
      <h4>Invoice ${invoiceStateHtml(v)}</h4>
      <dl class="detail-spec">
        <div><dt>Invoice no.</dt><dd>${safe(v.invoiceNo)}</dd></div>
        <div><dt>Amount</dt><dd>${money(v.amount, v.currency)}</dd></div>
        <div><dt>Paid</dt><dd>${money(v.paid, v.currency)}</dd></div>
        <div><dt>Balance due</dt><dd class="${v.overdue ? "late" : ""}">${money(v.balance, v.currency)}${v.status === "Issued" ? ` by ${niceDate(v.dueDate)}` : ""}</dd></div>
      </dl>
      ${v.pending > 0 ? `<p class="shipment-note">You sent ${money(v.pending, v.currency)}. It counts once the factory confirms it reached their bank.</p>` : ""}
      ${v.status === "Issued" && v.open > 0.005
        ? `<button type="button" class="btn btn-dark btn-wide pay-btn" id="payInvoiceBtn">Pay ${money(v.open, v.currency)}</button>` : ""}
      ${v.payments.length ? `<p class="detail-sub pay-title">Your payments</p>${paymentsHtml(v, false)}` : ""}
      <details class="packing-details">
        <summary>See the invoice</summary>
        ${invoiceDocumentHtml(v)}
      </details>
    </div>`;
}

// ---------- Pay an invoice (SIMULATED bank transfer: no real money moves) ----------
// Like online banking: 1. fill in  2. check and confirm  3. the bank sends it  4. receipt.
let payMethod = "TT";
let payTyped = {};   // what the buyer typed, kept when they switch method or go back

document.addEventListener("click", (event) => {
  if (event.target.closest("#payInvoiceBtn")) openPayBox();
});

function openPayBox() {
  payMethod = "TT";
  payTyped = { amount: currentOrder.invoice.open.toFixed(2), bank: "", account: "", lc: "" };
  drawPayForm();
  el("payBox").showModal();
}

// "1021004577883301" -> "1021 0045 7788 3301"; "•••• 3301" for the last 4 only
const groupDigits = (text) => text.replace(/\D/g, "").replace(/(\d{4})(?=\d)/g, "$1 ");
const lastFour = (text) => "•••• " + text.replace(/\D/g, "").slice(-4);

function payToHtml(to) {
  return `
    <div class="pay-to">
      <p class="pay-to-head">Pay into the factory's account</p>
      <dl>
        <div><dt>Account name</dt><dd>${safe(to.accountName)}</dd></div>
        <div><dt>Account number</dt><dd><strong>${safe(to.accountNo)}</strong></dd></div>
        <div><dt>Bank</dt><dd>${safe(to.bankName)}</dd></div>
        <div><dt>SWIFT code</dt><dd>${safe(to.swift)} <small>(for payments from abroad)</small></dd></div>
      </dl>
    </div>`;
}

function readPayForm() {
  if (!el("payForm")) return;
  payTyped = {
    amount: el("payAmount").value, bank: el("payBank").value, account: el("payAccount").value,
    lc: el("payLc") ? el("payLc").value : payTyped.lc,
  };
}

function drawPayForm(message) {
  const v = currentOrder.invoice;
  el("payBox").innerHTML = `
    <form id="payForm" novalidate>
      <p class="demo-tag">Practice payment · no real money moves</p>
      <h3 id="payTitle">Pay ${safe(v.invoiceNo)}</h3>
      <p>${money(v.open, v.currency)} still to pay</p>

      ${v.payTo ? payToHtml(v.payTo) : ""}

      <div class="pay-methods" role="group" aria-label="How you pay">
        <button type="button" class="${payMethod === "TT" ? "active" : ""}" data-pay-method="TT"><strong>Bank transfer</strong><small>send it from your bank account</small></button>
        <button type="button" class="${payMethod === "LC" ? "active" : ""}" data-pay-method="LC"><strong>Letter of credit</strong><small>your bank pays us for you (LC)</small></button>
      </div>

      <div class="field">
        <label for="payAmount">Amount (৳)</label>
        <input type="number" id="payAmount" min="0.01" step="0.01" max="${v.open}" value="${safe(payTyped.amount)}">
        <small class="error" data-for="amount"></small>
      </div>
      <div class="pay-two">
        <div class="field">
          <label for="payBank">Your bank</label>
          <input type="text" id="payBank" maxlength="120" placeholder="e.g. Hamburg Commerce Bank" value="${safe(payTyped.bank)}">
          <small class="error" data-for="bankName"></small>
        </div>
        <div class="field">
          <label for="payAccount">Your account number</label>
          <input type="text" id="payAccount" inputmode="numeric" maxlength="30" placeholder="e.g. 4400 1234 5678" value="${safe(payTyped.account)}">
          <small class="error" data-for="fromAccount"></small>
        </div>
      </div>
      ${payMethod === "LC" ? `
      <div class="field">
        <label for="payLc">LC number <small>(on the letter of credit from your bank)</small></label>
        <input type="text" id="payLc" maxlength="60" placeholder="e.g. LC-0526-114" value="${safe(payTyped.lc)}">
        <small class="error" data-for="lcNumber"></small>
      </div>` : ""}

      <p class="form-message ${message ? "fail" : ""}" id="payMessage" role="status">${message ? safe(message) : ""}</p>
      <div class="confirm-actions">
        <button type="button" class="btn btn-outline" id="payCancel">Cancel</button>
        <button type="submit" class="btn btn-dark" id="payNext">Continue</button>
      </div>
    </form>`;
  el("payCancel").addEventListener("click", () => el("payBox").close());
  el("payAccount").addEventListener("input", (event) => {   // 4-digit groups while typing
    event.target.value = groupDigits(event.target.value);
  });
  el("payForm").addEventListener("submit", checkPayForm);
}

el("payBox").addEventListener("click", (event) => {
  const button = event.target.closest("[data-pay-method]");
  if (!button || button.dataset.payMethod === payMethod) return;
  readPayForm();
  payMethod = button.dataset.payMethod;
  drawPayForm();
});

function payBody() {
  return {
    amount: Math.round(Number(payTyped.amount) * 100) / 100,
    method: payMethod,
    bankName: payTyped.bank.trim(),
    fromAccount: payTyped.account.replace(/\D/g, ""),
    lcNumber: payMethod === "LC" ? payTyped.lc.trim() : "",
  };
}

// Step 1 -> 2: check what was typed, then show it back for a last look
function checkPayForm(event) {
  event.preventDefault();
  readPayForm();
  const v = currentOrder.invoice;
  const body = payBody();
  const fieldError = (field, text) => (document.querySelector(`#payForm [data-for="${field}"]`).textContent = text);
  document.querySelectorAll("#payForm .error").forEach((e) => (e.textContent = ""));
  if (!(body.amount > 0)) return fieldError("amount", "Enter how much you are paying.");
  if (body.amount > v.open + 0.005) return fieldError("amount", `You can pay up to ${money(v.open, v.currency)}.`);
  if (body.bankName.length < 2) return fieldError("bankName", "Enter the name of your bank.");
  if (/[^\d\s-]/.test(payTyped.account)) return fieldError("fromAccount", "An account number has only digits.");
  if (body.fromAccount.length < 8 || body.fromAccount.length > 20) return fieldError("fromAccount", "Enter your account number (8 to 20 digits).");
  if (payMethod === "LC" && body.lcNumber.length < 3) return fieldError("lcNumber", "Enter the LC number from your bank.");
  drawPayReview();
}

function drawPayReview() {
  const v = currentOrder.invoice;
  const body = payBody();
  el("payBox").innerHTML = `
    <div class="pay-review">
      <p class="demo-tag">Practice payment · no real money moves</p>
      <h3 id="payTitle">Check and confirm</h3>
      <p class="pay-big">${money(body.amount, v.currency)}</p>
      <dl class="pay-route">
        <div><dt>From</dt><dd><strong>${safe(body.bankName)}</strong><span>Account ${lastFour(body.fromAccount)}</span></dd></div>
        <div class="arrow" aria-hidden="true">↓</div>
        <div><dt>To</dt><dd><strong>${safe(v.payTo ? v.payTo.accountName : "GarmentsOMS BD")}</strong>
          <span>${v.payTo ? safe(v.payTo.bankName) + " · " + safe(v.payTo.accountNo) : ""}</span></dd></div>
      </dl>
      <dl class="detail-spec">
        <div><dt>For</dt><dd>${safe(v.invoiceNo)} (${safe(currentOrder.poNumber)})</dd></div>
        <div><dt>How</dt><dd>${payMethod === "TT" ? "Bank transfer" : "Letter of credit " + safe(body.lcNumber)}</dd></div>
        <div><dt>Left to pay after this</dt><dd>${money(Math.max(0, v.open - body.amount), v.currency)}</dd></div>
      </dl>
      <div class="confirm-actions">
        <button type="button" class="btn btn-outline" id="payBack">Back</button>
        <button type="button" class="btn btn-dark" id="paySend">Confirm and send</button>
      </div>
    </div>`;
  el("payBack").addEventListener("click", () => drawPayForm());
  el("paySend").addEventListener("click", sendPayment);
}

// Step 3: the "bank" works through its steps, like a real one
async function sendPayment() {
  const v = currentOrder.invoice;
  const body = payBody();
  const steps = ["Checking your account", `Sending ${money(body.amount, v.currency)}`, "Getting the bank reference"];
  el("payBox").innerHTML = `
    <div class="pay-wait">
      <span class="spinner" aria-hidden="true"></span>
      <h3 id="payTitle">${safe(body.bankName)} is sending your payment…</h3>
      <ol class="pay-steps">${steps.map((t, i) => `<li data-step="${i}">${t}</li>`).join("")}</ol>
    </div>`;
  const mark = (i) => {
    const li = document.querySelector(`.pay-steps [data-step="${i}"]`);
    if (li) li.classList.add("done");
  };
  setTimeout(() => mark(0), 700);
  setTimeout(() => mark(1), 1400);
  const pause = new Promise((resolve) => setTimeout(resolve, 2100));
  let result;
  try {
    const response = await fetch(`/api/buyer/invoices/${v.id}/pay`, {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    result = await response.json();
  } catch (error) {
    result = { ok: false, message: "Can't reach the server. Please try again." };
  }
  await pause;
  mark(2);

  if (!result.ok) {
    drawPayForm(result.message);
    return;
  }
  // Step 4: the receipt
  el("payBox").innerHTML = `
    <div class="pay-done">
      <span class="pay-tick" aria-hidden="true">✓</span>
      <h3 id="payTitle">Payment sent</h3>
      <dl class="detail-spec pay-receipt">
        <div><dt>Amount</dt><dd>${money(body.amount, v.currency)}</dd></div>
        <div><dt>From</dt><dd>${safe(body.bankName)}, account ${lastFour(body.fromAccount)}</dd></div>
        <div><dt>To</dt><dd>${v.payTo ? safe(v.payTo.accountName) + ", " + safe(v.payTo.accountNo) : "GarmentsOMS BD"}</dd></div>
        <div><dt>For</dt><dd>${safe(v.invoiceNo)}</dd></div>
        <div><dt>Bank reference</dt><dd><strong>${safe(result.reference)}</strong></dd></div>
      </dl>
      <p>The factory checks that the money reached their account, then confirms it.
        Until then the payment shows as “Waiting for confirmation”.</p>
      <div class="confirm-actions"><button type="button" class="btn btn-dark" id="payDone">Done</button></div>
    </div>`;
  el("payDone").addEventListener("click", async () => {
    el("payBox").close();
    await selectOrder(currentOrder.id);
    showToast(result.message);
  });
}

// "#5" = order 5, "#inquiry-17" = the order made from inquiry 17 (null if there is none)
function orderFromAddress() {
  const hash = location.hash.slice(1);
  const found = hash.startsWith("inquiry-")
    ? orders.find((o) => o.inquiryId === Number(hash.slice(8)))
    : orders.find((o) => o.id === Number(hash));
  return found ? found.id : null;
}

// ---------- Samples ----------
// Who decided: the buyer in this portal, or our team from the buyer's email
function decidedText(s) {
  const date = niceDate(s.approvedOn || s.rejectedOn);
  if (!s.decidedBy) return date;
  return s.decidedByBuyer ? `${date} by ${safe(s.decidedBy)}` : `${date} · recorded by our team from your email`;
}

function samplesHtml(order) {
  if (order.samples.length === 0) {
    return order.status === "Sampling"
      ? `<div class="detail-section"><h4>Samples</h4><p class="muted small-note">We are making your first sample. It will appear here when we send it.</p></div>`
      : "";
  }

  const cards = order.samples.slice().reverse().map((s) => {   // newest first
    let body = "";
    if (s.status === "Pending") {
      body = `<p class="sample-line">Being made · started ${niceDate(s.createdAt)}</p>`;
    } else if (s.status === "Submitted") {
      // The buyer's turn: approve, or say what to change
      body = `
        <p class="sample-line">Sent ${niceDate(s.submittedOn)}${s.trackingNo ? ` · tracking <strong>${safe(s.trackingNo)}</strong>` : ""}</p>
        <p class="sample-ask">When it arrives, check the fit, fabric, colour and print, then tell us:</p>
        <textarea id="remarks-${s.id}" rows="2" maxlength="255" placeholder="Your comments (needed if you want changes)"></textarea>
        <p class="form-message" id="sampleMessage-${s.id}" role="status"></p>
        <div class="sample-buttons">
          <button type="button" class="btn btn-outline" data-reject="${s.id}">Request changes</button>
          <button type="button" class="btn btn-dark" data-approve="${s.id}">Approve sample</button>
        </div>`;
    } else {
      body = `
        <p class="sample-line">${s.status === "Approved" ? "Approved" : "Changes requested"} ${decidedText(s)}</p>
        ${s.remarks ? `<p class="remarks ${s.status === "Rejected" ? "rejected" : ""}">${safe(s.remarks)}</p>` : ""}`;
    }
    return `
      <li class="sample-card ${s.status === "Submitted" ? "to-review" : ""}">
        <div class="sample-head"><strong>${safe(s.type)}</strong>${badgeHtml(s.status, SAMPLE_LABELS)}</div>
        ${s.note ? `<p class="sample-note">Note from us: ${safe(s.note)}</p>` : ""}
        ${body}
      </li>`;
  }).join("");

  return `
    <div class="detail-section">
      <h4>Samples <small>${order.samples.length}</small></h4>
      <ul class="sample-cards">${cards}</ul>
    </div>`;
}

// Approve / request changes (the buttons are drawn inside the details panel)
el("orderDetail").addEventListener("click", (event) => {
  const approve = event.target.closest("[data-approve]");
  const reject = event.target.closest("[data-reject]");
  if (approve) decideSample(Number(approve.dataset.approve), true);
  if (reject) decideSample(Number(reject.dataset.reject), false);
});

async function decideSample(sampleId, approve) {
  const remarks = el("remarks-" + sampleId).value.trim();
  const message = el("sampleMessage-" + sampleId);
  if (!approve && !remarks) {
    message.className = "form-message fail";
    message.textContent = "Please write what you would like changed.";
    el("remarks-" + sampleId).focus();
    return;
  }
  const question = approve
    ? "Approve this sample? Production of your order can then start."
    : "Send your comments? We will make a new sample with the changes.";
  if (!confirm(question)) return;

  const buttons = document.querySelectorAll(`[data-approve="${sampleId}"], [data-reject="${sampleId}"]`);
  buttons.forEach((b) => (b.disabled = true));
  try {
    const response = await fetch(`/api/buyer/samples/${sampleId}/${approve ? "approve" : "reject"}`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ remarks }),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadOrders();   // the "to review" marks change
      await selectOrder(selectedId);
      showToast(approve ? "Sample approved. Thank you!" : "Thanks, we'll make a new sample with your changes.");
      return;
    }
    message.className = "form-message fail";
    message.textContent = result.message;
  } catch (error) {
    message.className = "form-message fail";
    message.textContent = "Can't reach the server. Please try again.";
  }
  buttons.forEach((b) => (b.disabled = false));
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}

// The address changed (e.g. a link to orders.html#5): open that order
window.addEventListener("hashchange", () => {
  const id = orderFromAddress();
  if (id && id !== selectedId) selectOrder(id);
});

// ---------- Start ----------
async function loadOrders() {
  const response = await fetch("/api/buyer/orders");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawTabs();
  drawList();
}

async function startPage() {
  await startBuyerPage("orders");

  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="empty"><p>Could not load your orders. Please refresh the page.</p></div>`;
    return;
  }

  drawTabs();
  // Open the one from the address, otherwise the newest
  selectedId = orderFromAddress() || (orders.length ? orders[0].id : null);
  drawList();
  if (selectedId) selectOrder(selectedId);
  else el("orderDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
}

startPage();
