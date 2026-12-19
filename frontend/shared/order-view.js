// =========================================================
// GarmentsOMS: how an order is shown (buyer and merchandiser pages)
//   ORDER_STEPS, ORDER_LABELS    the steps from Confirmed to Delivered
//   orderTrackHtml(order)        the 6-step tracker with the date of each step
//   daysUntil(date)              whole days from today ("YYYY-MM-DD")
// Needs shared/inquiry-view.js (niceDate).
// =========================================================

// The steps of an order, in order. "Closed" is shown as "Delivered".
const ORDER_STEPS = [
  { status: "Confirmed",     label: "Confirmed",     note: "Order placed" },
  { status: "Sampling",      label: "Sampling",      note: "Sample made" },
  { status: "In Production", label: "Production",    note: "Cutting & sewing" },
  { status: "Inspected",     label: "Inspection",    note: "Quality checked" },
  { status: "Shipped",       label: "Shipped",       note: "On its way" },
  { status: "Closed",        label: "Delivered",     note: "Order complete" },
];
const ORDER_LABELS = {
  Confirmed: "Confirmed", Sampling: "Sampling", "In Production": "In production",
  Inspected: "Quality checked", Shipped: "Shipped", Closed: "Delivered", Cancelled: "Cancelled",
};

function daysUntil(date) {
  const today = new Date(); today.setHours(12, 0, 0, 0);
  return Math.round((new Date(date + "T12:00") - today) / 86400000);
}

// The six steps; done ones show the date they happened
function orderTrackHtml(order) {
  const reached = {};   // status -> date it was reached
  order.history.forEach((change) => (reached[change.status] = change.changedAt));
  // A cancelled order shows the steps it reached, then why it stopped
  const cancelled = order.status === "Cancelled";
  const lastStep = cancelled
    ? Math.max(0, ...ORDER_STEPS.map((s, i) => (reached[s.status] ? i : 0)))
    : ORDER_STEPS.findIndex((s) => s.status === order.status);

  return `<ol class="progress-track order-track ${cancelled ? "stopped" : ""}">${ORDER_STEPS.map((step, i) => `
    <li class="${i < lastStep || order.status === "Closed" || (cancelled && i === lastStep) ? "done" : i === lastStep ? "current" : ""}">
      <span class="dot"></span>
      <strong>${step.label}</strong>
      <small>${reached[step.status] ? niceDate(reached[step.status]) : cancelled && i > lastStep ? "–" : step.note}</small>
    </li>`).join("")}</ol>${cancelled ? cancelNoteHtml(order) : ""}`;
}

// "Cancelled on 30 Nov 2026: the buyer closed their store."
function cancelNoteHtml(order) {
  return `<p class="cancel-note"><strong>Cancelled${order.cancelledAt ? " on " + niceDate(order.cancelledAt) : ""}.</strong>
    ${order.cancelReason ? "Reason: " + safe(order.cancelReason) : ""}</p>`;
}

// ---------- The buyer's design on an order ----------
// Put ${orderDesignHtml(order.id)} in an order's details: it fills itself from GET /api/orders/{id}/design
// with the printing (logo or text per position) and the buyer's own full design file.
// (Needs garments.js and inquiry-view.js on the page.)
function orderDesignHtml(poId) {
  return `<div class="detail-section order-design" data-order-design="${Number(poId)}">
    <h4>Design &amp; printing</h4><p class="muted">Loading…</p></div>`;
}

async function fillOrderDesign(box) {
  box.removeAttribute("data-order-design-wait");
  try {
    const response = await fetch(`/api/orders/${box.dataset.orderDesign}/design`);
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    const d = result.design;
    box.innerHTML = `
      <h4>Printing <small>${d.printMethod === "none" ? "" : labelOf(PRINT_METHODS, d.printMethod)}</small></h4>
      ${printListHtml(d.printMethod, d.prints)}
      ${d.designFile ? designFileHtml(d.designFile)
        : `<p class="muted order-design-none">The buyer didn't upload a full design file.</p>`}`;
  } catch (error) {
    box.innerHTML = `<h4>Design &amp; printing</h4><p class="muted">Can't load the design right now.</p>`;
  }
}

// Fill every design box as soon as a page draws one
new MutationObserver(() => {
  document.querySelectorAll("[data-order-design]:not([data-filled])").forEach((box) => {
    box.setAttribute("data-filled", "");
    fillOrderDesign(box);
  });
}).observe(document.documentElement, { childList: true, subtree: true });
