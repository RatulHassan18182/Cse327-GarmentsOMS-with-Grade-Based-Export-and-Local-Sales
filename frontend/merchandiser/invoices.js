// =========================================================
// GarmentsOMS: Export invoices and payments (Merchandiser)
//   GET  /api/merch/invoices                 every export invoice
//   GET  /api/merch/invoices/{id}            one invoice with its lines and payments
//   POST /api/merch/invoices/{id}/payments   money received { amount, method, bankRef, receivedOn, note }
//   POST /api/merch/payments/{id}/confirm    a buyer's payment reached our bank
//   POST /api/merch/payments/{id}/reject     it didn't { reason }
// (backend/merchandiser/MerchandiserController.cpp, rules in backend/orders/InvoiceService.cpp)
//
// An invoice is issued when an order ships (shipped pieces x the order price, due in
// 30 days). The buyer pays at the bank (TT or LC); the merchandiser records each amount,
// or the buyer sends a (simulated) payment from their portal and the merchandiser confirms it.
// =========================================================

const el = (id) => document.getElementById(id);

const TABS = [
  { name: "To confirm", has: (v) => v.pending > 0 },
  { name: "Unpaid",  has: (v) => v.status === "Issued" && !v.overdue },
  { name: "Overdue", has: (v) => v.overdue },
  { name: "Paid",    has: (v) => v.status === "Paid" },
  { name: "All",     has: () => true },
];

let invoices = [];
let tab = "Unpaid";
let selectedId = Number(location.hash.slice(1)) || null;
let current = null;
let method = "TT";

function todayText() {
  const now = new Date();
  return new Date(now.getTime() - now.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
}

// ---------- Tabs, search, totals and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${invoices.filter(t.has).length}</span>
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

function visibleInvoices() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  return invoices.filter((v) => inTab(v) && (!words ||
    [v.invoiceNo, v.poNumber, v.buyerName, v.styleName].some((text) => text.toLowerCase().includes(words))));
}

function drawList() {
  const items = visibleInvoices();
  // What buyers still owe, across all invoices (BDT)
  const owed = invoices.filter((v) => v.status === "Issued").reduce((sum, v) => sum + v.balance, 0);
  const late = invoices.filter((v) => v.overdue).reduce((sum, v) => sum + v.balance, 0);
  const summary = invoices.length ? `
    <div class="owed-box">
      <div><span>Owed by buyers</span><strong>${taka(owed)}</strong></div>
      <div><span>Overdue</span><strong class="${late ? "late" : ""}">${taka(late)}</strong></div>
    </div>` : "";

  if (items.length === 0) {
    el("invoiceList").innerHTML = summary + `<div class="empty"><p>${invoices.length ? "No invoices here." : "No invoices yet. An invoice is issued when an order ships."}</p></div>`;
    return;
  }
  el("invoiceList").innerHTML = summary + items.map((v) => `
    <button type="button" class="inq-card ${v.id === selectedId ? "active" : ""}" data-id="${v.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[v.garment] ? GARMENTS[v.garment].photo : ""}" alt="" style="${photoFocus(v.garment)}">
        <span class="inq-color" style="background:${safe(v.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(v.invoiceNo)}</strong>${invoiceStateHtml(v)}</span>
        <span class="inq-meta">${safe(v.buyerName)} · ${safe(v.poNumber)}</span>
        <span class="inq-meta">${money(v.amount, v.currency)}${v.status === "Issued" ? ` · due ${niceDate(v.dueDate)}` : ""}</span>
        ${v.status === "Issued" && v.paid > 0 ? `<span class="inq-meta">${money(v.balance, v.currency)} still to pay</span>` : ""}
        ${v.pending > 0 ? `<span class="review-tag">Buyer payment to confirm</span>` : ""}
      </span>
    </button>`).join("");
}

el("invoiceList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectInvoice(Number(card.dataset.id));
});

window.addEventListener("hashchange", () => {
  const id = Number(location.hash.slice(1));
  if (id && id !== selectedId && invoices.some((v) => v.id === id)) selectInvoice(id);
});

// ---------- One invoice ----------
async function selectInvoice(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("invoiceDetail").innerHTML = el("paymentPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/invoices/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("invoiceDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("paymentPanel").innerHTML = "";
      return;
    }
    current = result.invoice;
    el("invoiceDetail").innerHTML = invoiceDocumentHtml(current) + `
      <div class="invoice-buttons">
        <button type="button" class="btn btn-dark" id="downloadBtn">Download PDF</button>
        <button type="button" class="btn btn-outline" id="printBtn">Print</button>
      </div>`;
    el("downloadBtn").addEventListener("click", () => downloadInvoicePdf(current));
    el("printBtn").addEventListener("click", () => window.print());
    drawPaymentPanel();
  } catch (error) {
    el("invoiceDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("paymentPanel").innerHTML = "";
  }
}

// ---------- Payments ----------
function drawPaymentPanel() {
  const v = current;
  const percent = v.amount ? Math.min(100, Math.round((v.paid / v.amount) * 100)) : 0;
  const head = `
    <h3>Payments ${invoiceStateHtml(v)}</h3>
    <div class="quote-price">
      <span>Balance due</span>
      <strong>${money(v.balance, v.currency)}</strong>
      <span>${money(v.paid, v.currency)} of ${money(v.amount, v.currency)} received</span>
    </div>
    <div class="qc-progress"><span style="width:${percent}%"></span></div>
    ${v.overdue ? `<p class="rejected-note waiting-note">Overdue since ${niceDate(v.dueDate)}. Remind ${safe(v.buyerName)}.</p>` : ""}
    ${v.pending > 0 ? `<p class="order-note waiting-note">${safe(v.buyerName)} sent ${money(v.pending, v.currency)}. Check your bank, then confirm or reject it below.</p>` : ""}
    <p class="quote-sub">Payments</p>
    ${paymentsHtml(v, true)}`;

  if (v.status !== "Issued") {
    el("paymentPanel").innerHTML = head + (v.status === "Paid" ? `<p class="order-note">Paid in full. Nothing more to collect.</p>` : "");
    return;
  }
  if (v.open <= 0.005) {
    el("paymentPanel").innerHTML = head + `<p class="date-state">The buyer's waiting payment covers the rest of the balance.</p>`;
    return;
  }

  el("paymentPanel").innerHTML = head + `
    <h3 class="work-title">Record a payment</h3>
    <div class="stage-pick two" role="group" aria-label="Method">
      <button type="button" class="${method === "TT" ? "active" : ""}" data-method="TT">Bank transfer<small>money sent bank to bank (TT)</small></button>
      <button type="button" class="${method === "LC" ? "active" : ""}" data-method="LC">Letter of credit<small>the buyer's bank pays (LC)</small></button>
    </div>
    <div class="plan-dates">
      <label class="cost-field"><span>Amount (৳)<small>up to ${money(v.open, v.currency)}</small></span>
        <input type="number" id="amountInput" min="0.01" step="0.01" max="${v.open}" value="${v.open.toFixed(2)}"></label>
      <label class="cost-field"><span>Received on<small>&nbsp;</small></span>
        <input type="date" id="receivedInput" min="${v.issuedOn}" max="${todayText()}" value="${todayText()}"></label>
    </div>
    <label class="cost-field ship-field"><span>Bank reference</span>
      <input type="text" id="bankRefInput" maxlength="100" placeholder="${method === "TT" ? "e.g. SWIFT / TT ref no." : "e.g. LC no. and bank advice ref"}"></label>
    <label class="cost-field ship-field"><span>Note <small>optional</small></span>
      <input type="text" id="noteInput" maxlength="255" placeholder="e.g. bank charges deducted"></label>
    <div class="quote-actions">
      <p class="form-message" id="paymentMessage" role="status"></p>
      <button type="button" class="btn btn-dark btn-wide" id="paymentBtn">Record payment</button>
    </div>`;
  el("paymentBtn").addEventListener("click", recordPayment);
}

// A buyer's payment: confirm (money arrived) or reject (with a reason the buyer sees)
el("paymentPanel").addEventListener("click", async (event) => {
  const confirmBtn = event.target.closest("[data-confirm-pay]");
  const rejectBtn = event.target.closest("[data-reject-pay]");
  if (!confirmBtn && !rejectBtn) return;
  const id = Number((confirmBtn || rejectBtn).dataset[confirmBtn ? "confirmPay" : "rejectPay"]);
  const payment = current.payments.find((p) => p.id === id);
  let body = {};
  if (confirmBtn) {
    if (!confirm(`Confirm that ${money(payment.amount, current.currency)} (ref ${payment.bankRef}) reached our bank?`)) return;
  } else {
    const reason = prompt("Why are you rejecting this payment? The buyer sees this.", "Not received at our bank");
    if (reason === null) return;
    if (reason.trim().length < 3) return showToast("Please give a short reason.");
    body = { reason: reason.trim() };
  }
  (confirmBtn || rejectBtn).disabled = true;
  try {
    const response = await fetch(`/api/merch/payments/${id}/${confirmBtn ? "confirm" : "reject"}`, {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (!result.ok) {
      showToast(result.message);
      (confirmBtn || rejectBtn).disabled = false;
      return;
    }
    await loadInvoices();
    const v = invoices.find((x) => x.id === current.id);
    if (v && !TABS.find((t) => t.name === tab).has(v)) { tab = TABS.find((t) => t.name !== "All" && t.has(v)).name; drawTabs(); drawList(); }
    await selectInvoice(current.id);
    showToast(result.message);
  } catch (error) {
    showToast("Can't reach the server. Please try again.");
    (confirmBtn || rejectBtn).disabled = false;
  }
});

el("paymentPanel").addEventListener("click", (event) => {
  const button = event.target.closest("[data-method]");
  if (!button || button.dataset.method === method) return;
  const typed = { amount: el("amountInput").value, date: el("receivedInput").value, ref: el("bankRefInput").value, note: el("noteInput").value };
  method = button.dataset.method;
  drawPaymentPanel();
  el("amountInput").value = typed.amount;
  el("receivedInput").value = typed.date;
  el("bankRefInput").value = typed.ref;
  el("noteInput").value = typed.note;
});

function showPaymentMessage(text) {
  el("paymentMessage").className = "form-message fail";
  el("paymentMessage").textContent = text;
}

async function recordPayment() {
  const body = {
    amount: Math.round(Number(el("amountInput").value) * 100) / 100,
    method,
    bankRef: el("bankRefInput").value.trim(),
    receivedOn: el("receivedInput").value,
    note: el("noteInput").value.trim(),
  };
  if (!(body.amount > 0)) return showPaymentMessage("Enter the amount received.");
  if (body.amount > current.open + 0.005) return showPaymentMessage(`That is more than the open balance of ${money(current.open, current.currency)}.`);
  if (body.bankRef.length < 3) return showPaymentMessage("Enter the bank's reference for this payment.");
  if (!body.receivedOn) return showPaymentMessage("Pick the date the money arrived.");
  if (!confirm(`Record ${money(body.amount, current.currency)} received by ${method} on ${current.invoiceNo}?`)) return;

  el("paymentBtn").disabled = true;
  try {
    const response = await fetch(`/api/merch/invoices/${current.id}/payments`, {
      method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (result.ok) {
      await loadInvoices();
      const v = invoices.find((x) => x.id === current.id);
      if (v && !TABS.find((t) => t.name === tab).has(v)) { tab = TABS.find((t) => t.name !== "All" && t.has(v)).name; drawTabs(); drawList(); }
      await selectInvoice(current.id);
      showToast(result.message);
      return;
    }
    showPaymentMessage(result.message);
  } catch (error) {
    showPaymentMessage("Can't reach the server. Please try again.");
  }
  el("paymentBtn").disabled = false;
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}

// ---------- Start ----------
async function loadInvoices() {
  const response = await fetch("/api/merch/invoices");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  invoices = result.invoices;
  drawTabs();
  drawList();
}

async function startPage() {
  await startMerchandiserPage("invoices");
  try {
    await loadInvoices();
  } catch (error) {
    el("invoiceList").innerHTML = `<div class="empty"><p>Could not load invoices. Please refresh the page.</p></div>`;
    return;
  }

  const chosen = invoices.find((v) => v.id === selectedId) || invoices.find(TABS[0].has) || invoices.find(TABS[2].has) ||
                 invoices.find(TABS[1].has) || invoices[0];
  if (chosen) {
    tab = TABS.find((t) => t.name !== "All" && t.has(chosen)).name;
    drawTabs();
    drawList();
    selectInvoice(chosen.id);
  } else {
    el("invoiceDetail").innerHTML = `<div class="empty"><p>No invoices yet. An invoice is issued automatically when an order ships.</p></div>`;
    el("paymentPanel").innerHTML = "";
  }
}

startPage();
