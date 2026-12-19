// =========================================================
// GarmentsOMS Surplus Shop: My orders (Customer login)
//   GET  /api/shop/orders              my orders, newest first
//   GET  /api/shop/orders/{id}         one order: pieces, totals, payments, invoice (once paid)
//   POST /api/shop/orders/{id}/cancel  cancel an unpaid order before it is dispatched
// (backend/shop/ShopController.cpp)
// orders.html#5 opens order 5.
// =========================================================

const el = (id) => document.getElementById(id);

const STATUS_TEXT = {
  Pending: "Waiting for payment", Paid: "Paid", Completed: "Delivered", Cancelled: "Cancelled",
};

let orders = [];
let selectedId = Number(location.hash.slice(1)) || null;

// What the customer should know first
function stateOf(o) {
  if (o.status === "Cancelled") return { text: "Cancelled", cls: "cancelled" };
  if (o.deliveryStatus === "Delivered" || o.status === "Completed") return { text: "Delivered", cls: "done" };
  if (o.deliveryStatus === "Dispatched" || o.deliveryStatus === "In Transit") return { text: "On the way", cls: "moving" };
  if (o.status === "Paid") return { text: "Paid · being packed", cls: "paid" };
  if (o.paymentMethod === "COD") return { text: "Cash on delivery · being packed", cls: "paid" };
  return { text: "Waiting for payment", cls: "waiting" };
}

function drawList() {
  if (!orders.length) {
    el("orderList").innerHTML = `<div class="shop-empty"><h3>No orders yet</h3><p><a href="index.html">Browse the surplus shop</a></p></div>`;
    el("orderDetail").innerHTML = "";
    return;
  }
  el("orderList").innerHTML = orders.map((o) => {
    const s = stateOf(o);
    return `
      <button type="button" class="order-card ${o.id === selectedId ? "active" : ""}" data-order="${o.id}">
        <span class="order-top"><strong>${safe(o.number)}</strong><span class="state ${s.cls}">${s.text}</span></span>
        <span class="order-meta">${niceDate(o.orderedAt.slice(0, 10))} · ${o.pieces} ${o.pieces === 1 ? "piece" : "pieces"} · ${taka(o.total)}</span>
      </button>`;
  }).join("");
}

el("orderList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-order]");
  if (card) selectOrder(Number(card.dataset.order));
});

async function selectOrder(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("orderDetail").innerHTML = `<div class="shop-empty"><p>Loading…</p></div>`;
  try {
    const response = await fetch("/api/shop/orders/" + id);
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    drawDetail(result.order);
  } catch (error) {
    el("orderDetail").innerHTML = `<div class="shop-empty"><p>Can't load this order.</p></div>`;
  }
}

function drawDetail(o) {
  const s = stateOf(o);
  const steps = [
    { label: "Placed", done: true },
    { label: o.paymentMethod === "COD" ? "Cash on delivery" : "Paid", done: o.status === "Paid" || o.status === "Completed" || o.paymentMethod === "COD" },
    { label: "Sent out", done: ["Dispatched", "In Transit", "Delivered"].includes(o.deliveryStatus) },
    { label: "Delivered", done: o.deliveryStatus === "Delivered" },
  ];
  const lines = o.lines.map((l) => {
    const garment = GARMENTS[l.garment] || {};
    return `
      <li class="${l.active ? "" : "gone"}">
        <span class="mini-photo"><img src="${garment.photo || ""}" alt="" style="${photoFocus(l.garment)}"></span>
        <span class="mini-info"><strong>${safe(productName(l))}</strong><small>Size ${safe(l.size)} · grade ${l.grade} (${gradeInfo(l.grade).label})</small></span>
        <b>${taka(l.price)}</b>
      </li>`;
  }).join("");
  const payments = o.payments.map((p) => `
    <li><span>${safe(p.method === "COD" ? "Cash on delivery" : p.method)}${p.accountHint ? " · " + safe(p.accountHint) : ""}
      <small>${niceDate(p.createdAt.slice(0, 10))} ${p.createdAt.slice(11)}${p.txnRef ? " · ID " + safe(p.txnRef) : ""}${p.failureReason ? " · " + safe(p.failureReason) : ""}</small></span>
      <span class="state ${p.status === "Success" ? "done" : p.status === "Failed" ? "cancelled" : "waiting"}">${p.status === "Success" ? "Paid" : p.status === "Failed" ? "Failed" : "At delivery"}</span></li>`).join("");

  const canPay = o.status === "Pending" && o.paymentMethod !== "COD";
  const canCancel = o.status === "Pending" && o.deliveryStatus === "Pending";

  el("orderDetail").innerHTML = `
    <div class="od-head">
      <div><p class="detail-kicker">Order</p><h2>${safe(o.number)}</h2><p class="order-meta">Placed ${niceDate(o.orderedAt.slice(0, 10))} at ${o.orderedAt.slice(11)}</p></div>
      <span class="state big ${s.cls}">${s.text}</span>
    </div>
    ${o.status === "Cancelled" ? `<p class="cart-notice">This order was cancelled${o.cancelReason ? ": " + safe(o.cancelReason) : ""}.</p>` : `
    <ol class="od-track">${steps.map((t) => `<li class="${t.done ? "done" : ""}"><span></span>${t.label}</li>`).join("")}</ol>`}
    ${o.trackingCode ? `<p class="od-courier">Sent with <b>${safe(o.courier)}</b> · tracking code <b>${safe(o.trackingCode)}</b>${o.deliveryStatus === "In Transit" ? " · in transit" : ""}${o.deliveredAt ? " · delivered " + niceDate(o.deliveredAt.slice(0, 10)) : ""}</p>` : ""}

    ${canPay && o.orderedAt ? `<p class="cart-notice">Not paid yet. Pay by <b>${payDeadline(o.orderedAt)}</b>, or the order is cancelled and its pieces go back to the shop.</p>` : ""}
    ${canPay || canCancel ? `<div class="od-actions">
      ${canPay ? `<a class="btn btn-dark" href="pay.html#${o.id}">Pay ${taka(o.total)}</a>` : ""}
      ${canCancel ? `<button type="button" class="btn btn-outline" id="cancelBtn">Cancel order</button>` : ""}
    </div>` : ""}

    <h3 class="od-title">Pieces</h3>
    <ul class="od-lines">${lines}</ul>

    <dl class="od-totals">
      <div><dt>Items</dt><dd>${taka(o.subtotal)}</dd></div>
      <div><dt>VAT</dt><dd>${taka(o.vat)}</dd></div>
      <div><dt>Delivery (${o.deliveryType})</dt><dd>${taka(o.deliveryCharge + o.expressFee)}</dd></div>
      <div class="grand"><dt>Total</dt><dd>${taka(o.total)}</dd></div>
    </dl>

    <div class="od-two">
      <div><h3 class="od-title">Deliver to</h3>
        <p class="od-address"><b>${safe(o.recipientName)}</b><br>${safe(o.phone)}<br>${safe(o.address)}<br>${safe(o.district)}</p></div>
      <div><h3 class="od-title">Payment</h3>
        ${payments ? `<ul class="od-pay">${payments}</ul>` : `<p class="order-meta">Not paid yet.</p>`}</div>
    </div>

    ${o.status === "Cancelled" ? "" : `<div class="od-invoice">
      <div><h3 class="od-title">Invoice</h3>
        <p class="order-meta">${o.invoice
          ? `${safe(o.invoice.invoiceNo)} · issued ${niceDate(o.invoice.issuedAt)}`
          : o.paymentMethod === "COD" ? "Your invoice is ready once the order is delivered and paid." : "Your invoice is ready once the order is paid."}</p></div>
      ${o.invoice ? `<button type="button" class="btn btn-outline" id="invoiceBtn">Download invoice (PDF)</button>` : ""}
    </div>`}`;

  if (el("cancelBtn")) el("cancelBtn").addEventListener("click", () => cancelOrder(o));
  if (el("invoiceBtn")) el("invoiceBtn").addEventListener("click", () => downloadShopInvoicePdf(o));
}

async function cancelOrder(o) {
  if (!confirm(`Cancel ${o.number}? Its pieces go back to the shop.`)) return;
  el("cancelBtn").disabled = true;
  try {
    const response = await fetch(`/api/shop/orders/${o.id}/cancel`, { method: "POST" });
    const result = await response.json();
    showToast(result.message);
    await loadOrders();
    await selectOrder(o.id);
  } catch (error) {
    showToast("Can't reach the shop right now. Please try again.");
    el("cancelBtn").disabled = false;
  }
}

async function loadOrders() {
  const response = await fetch("/api/shop/orders");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  orders = result.orders;
  drawList();
}

async function startPage() {
  const user = await startShopHeader("orders");
  if (!user) return location.replace(loginUrl());
  if (user.role !== "Customer") {
    el("orderList").innerHTML = `<div class="shop-empty"><h3>Orders are for customers</h3><p>You are logged in as ${safe(user.role)}.</p></div>`;
    return;
  }
  const notice = sessionStorage.getItem("shopNotice");
  if (notice) { sessionStorage.removeItem("shopNotice"); showToast(notice); }
  try {
    await loadOrders();
  } catch (error) {
    el("orderList").innerHTML = `<div class="shop-empty"><p>Can't load your orders. Please refresh the page.</p></div>`;
    return;
  }
  const chosen = orders.find((o) => o.id === selectedId) || orders[0];
  if (chosen) selectOrder(chosen.id);
}

startPage();
