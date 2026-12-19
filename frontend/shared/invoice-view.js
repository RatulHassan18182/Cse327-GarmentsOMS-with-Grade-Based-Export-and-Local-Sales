// =========================================================
// GarmentsOMS: showing an export invoice (merchandiser Invoices page, buyer My Orders)
//   INVOICE_LABELS               Issued -> "Unpaid", Paid, Void
//   invoiceStateHtml(invoice)    a badge: Unpaid / Part paid / Overdue / Paid
//   money(amount, currency)      ৳1,23,456.00 for BDT, US$ for USD
//   invoiceDocumentHtml(invoice) the invoice itself: parties, shipment, lines, totals
//   paymentsHtml(invoice, staff) the payments: confirmed, waiting (with Confirm / Reject for staff), rejected
// Needs shared/inquiry-view.js (safe, niceDate, garmentName) and shared/garments.js (taka).
// =========================================================

const INVOICE_LABELS = { Issued: "Unpaid", Paid: "Paid", Void: "Void" };

function money(amount, currency) {
  if (currency === "USD") return "US$" + Number(amount).toLocaleString("en-US", { minimumFractionDigits: 2, maximumFractionDigits: 2 });
  return taka(amount);
}

function invoiceStateHtml(v) {
  if (v.status === "Paid") return `<span class="badge badge-paid">Paid</span>`;
  if (v.status === "Void") return `<span class="badge badge-closed">Void</span>`;
  if (v.overdue) return `<span class="badge badge-overdue">Overdue</span>`;
  if (v.paid > 0) return `<span class="badge badge-partpaid">Part paid</span>`;
  return `<span class="badge badge-unpaid">Unpaid</span>`;
}

function invoiceDocumentHtml(v) {
  const lines = v.lines.map((l) => `
    <tr>
      <td class="left">${safe(v.styleName)} · ${garmentName(v.garment)}, ${safe(v.colorName)}<small>Size ${safe(l.size)}</small></td>
      <td>${l.pieces}</td>
      <td>${money(l.unitPrice, v.currency)}</td>
      <td>${money(l.pieces * l.unitPrice, v.currency)}</td>
    </tr>`).join("");
  const pieces = v.lines.reduce((sum, l) => sum + l.pieces, 0);

  return `
    <article class="invoice-doc">
      <header class="invoice-head">
        <div>
          <p class="invoice-brand">Garments<span>OMS</span> BD</p>
          <p class="invoice-from">Garment manufacturer &amp; exporter<br>Dhaka, Bangladesh</p>
        </div>
        <div class="invoice-title">
          <h2>Commercial invoice</h2>
          <p><strong>${safe(v.invoiceNo)}</strong></p>
          ${invoiceStateHtml(v)}
        </div>
      </header>

      <div class="invoice-parties">
        <div>
          <small>Bill to</small>
          <strong>${safe(v.buyerName)}</strong>
          ${v.buyerAddress ? `<span class="address">${safe(v.buyerAddress)}</span>` : ""}
          ${v.buyerCountry ? `<span>${safe(v.buyerCountry)}</span>` : ""}
        </div>
        <dl class="detail-spec">
          <div><dt>Invoice date</dt><dd>${niceDate(v.issuedOn)}</dd></div>
          <div><dt>Due date</dt><dd class="${v.overdue ? "late" : ""}">${v.dueDate ? niceDate(v.dueDate) : "–"}</dd></div>
          <div><dt>PO no.</dt><dd>${safe(v.poNumber)}</dd></div>
          <div><dt>Style no.</dt><dd>${safe(v.styleNo)}</dd></div>
        </dl>
      </div>

      <dl class="detail-spec invoice-ship">
        <div><dt>Shipped</dt><dd>${niceDate(v.shipDate)} · by ${safe(v.mode).toLowerCase()} · ${safe(v.carrier)}</dd></div>
        ${v.trackingNo ? `<div><dt>Shipping document no.</dt><dd>${safe(v.trackingNo)}</dd></div>` : ""}
        <div><dt>Destination</dt><dd>${safe(v.destination)} · ${v.cartons} cartons</dd></div>
      </dl>

      <table class="size-table line-table invoice-lines">
        <thead><tr><th class="left">Description</th><th>Pcs</th><th>Unit price</th><th>Amount</th></tr></thead>
        <tbody>${lines}</tbody>
        <tfoot>
          <tr><td class="left">Total</td><td>${pieces}</td><td></td><td>${money(v.amount, v.currency)}</td></tr>
          <tr class="sub"><td class="left" colspan="3">Received</td><td>${money(v.paid, v.currency)}</td></tr>
          <tr class="due"><td class="left" colspan="3">Balance due</td><td>${money(v.balance, v.currency)}</td></tr>
        </tfoot>
      </table>
      <p class="invoice-terms">Payment by bank transfer or letter of credit within ${v.dueDate ? "30 days of shipment" : "the agreed terms"}.
        Please quote ${safe(v.invoiceNo)} with your payment.</p>
    </article>`;
}

const PAYMENT_LABELS = { Pending: "Waiting for confirmation", Confirmed: "Confirmed", Rejected: "Rejected" };

// staff = true on the merchandiser's page: waiting payments get Confirm / Reject buttons
function paymentsHtml(v, staff) {
  if (!v.payments.length) return `<p class="date-state">No payment yet.</p>`;
  return `<ul class="batch-list pay-list">${v.payments.map((p) => {
    const how = p.method === "TT" ? "Bank transfer (TT)" : "Letter of credit";
    const sender = staff ? "sent by the buyer" : "sent by you";
    const who = p.source === "Buyer" ? `${sender}${p.bankName ? " from " + safe(p.bankName) : ""}${p.fromAccount ? ", account " + safe(p.fromAccount) : ""}`
                                     : staff ? `recorded by ${safe(p.recordedBy)}` : "recorded by GarmentsOMS";
    const decided = p.decidedBy && p.status !== "Pending"
      ? ` · ${p.status === "Confirmed" ? "confirmed" : "rejected"} by ${safe(p.decidedBy)}` : "";
    return `
    <li class="pay-${p.status.toLowerCase()}">
      <div class="batch-head">
        <strong class="${p.status === "Confirmed" ? "move-in" : ""}">${money(p.amount, v.currency)}</strong>
        <span class="badge badge-pay-${p.status.toLowerCase()}">${PAYMENT_LABELS[p.status]}</span>
      </div>
      <p class="batch-defects">${niceDate(p.receivedOn)} · ${how} · ref ${safe(p.bankRef)}</p>
      <p class="batch-defects">${who}${decided}${p.note && p.source !== "Buyer" ? " · " + safe(p.note) : ""}</p>
      ${p.status === "Rejected" && p.rejectReason ? `<p class="batch-defects late">Reason: ${safe(p.rejectReason)}</p>` : ""}
      ${staff && p.status === "Pending" ? `
        <div class="pay-actions">
          <button type="button" class="btn btn-dark" data-confirm-pay="${p.id}">Confirm: money arrived</button>
          <button type="button" class="btn btn-outline" data-reject-pay="${p.id}">Reject</button>
        </div>` : ""}
    </li>`;
  }).join("")}</ul>`;
}
