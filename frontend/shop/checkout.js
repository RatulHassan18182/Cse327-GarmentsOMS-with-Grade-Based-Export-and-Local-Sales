// =========================================================
// GarmentsOMS Surplus Shop: checkout (Customer login)
//   GET  /api/shop/checkout   the cart, saved delivery details, districts and rates
//   POST /api/shop/orders     place the order { recipientName, phone, district, address, deliveryType, paymentMethod }
// (backend/shop/ShopController.cpp, rules in backend/shop/CheckoutService.cpp)
//
// Placing the order locks the pieces. Cash on delivery: done. bKash / Nagad / card:
// on to the (simulated) payment page.
// =========================================================

const el = (id) => document.getElementById(id);

const SPEEDS = [
  { id: "Standard", title: "Standard", note: "2–3 days in Dhaka, 3–5 days elsewhere" },
  { id: "Express",  title: "Express",  note: "Next day in Dhaka, 2 days elsewhere" },
];
const PAY_METHODS = [
  { id: "bKash", title: "bKash",            note: "Pay from your bKash wallet" },
  { id: "Nagad", title: "Nagad",            note: "Pay from your Nagad wallet" },
  { id: "Card",  title: "Card",             note: "Visa or Mastercard, debit or credit" },
  { id: "COD",   title: "Cash on delivery", note: "Pay the courier when it arrives" },
];

let data = null;        // from GET /api/shop/checkout
let speed = "Standard";
let method = "bKash";

// The same sums as the server (CheckoutService::charges)
function charges() {
  const r = data.rates;
  const subtotal = data.cart.subtotal;
  const vat = Math.round(subtotal * r.vat * 100) / 100;
  const delivery = el("district").value === "Dhaka" ? r.dhaka : r.outside;
  const express = speed === "Express" ? r.express : 0;
  return { subtotal, vat, delivery, express, total: Math.round((subtotal + vat + delivery + express) * 100) / 100 };
}

function drawChoices() {
  const r = data.rates;
  el("speedChoices").innerHTML = SPEEDS.map((s) => `
    <button type="button" class="choice ${s.id === speed ? "active" : ""}" data-speed="${s.id}">
      <strong>${s.title}${s.id === "Express" ? ` <em>+${taka(r.express)}</em>` : ""}</strong><small>${s.note}</small>
    </button>`).join("");
  el("payChoices").innerHTML = PAY_METHODS.map((m) => `
    <button type="button" class="choice ${m.id === method ? "active" : ""}" data-method="${m.id}">
      <strong>${m.title}</strong><small>${m.note}</small>
    </button>`).join("");
}

function drawSummary(message) {
  const c = charges();
  const lines = data.cart.lines.map((l) => `
    <li><span>${l.quantity} × ${safe(productName(l))}<small>Size ${safe(l.size)} · grade ${l.grade}</small></span><b>${taka(l.price * l.quantity)}</b></li>`).join("");
  el("orderSummary").innerHTML = `
    <h2>Your order</h2>
    <ul class="summary-lines">${lines}</ul>
    <dl>
      <div><dt>Items (${data.cart.pieces})</dt><dd>${taka(c.subtotal)}</dd></div>
      <div><dt>VAT ${(data.rates.vat * 100).toLocaleString()}%</dt><dd>${taka(c.vat)}</dd></div>
      <div><dt>Delivery ${el("district").value === "Dhaka" ? "inside Dhaka" : "outside Dhaka"}</dt><dd>${taka(c.delivery)}</dd></div>
      ${c.express ? `<div><dt>Express</dt><dd>${taka(c.express)}</dd></div>` : ""}
      <div class="grand"><dt>Total</dt><dd>${taka(c.total)}</dd></div>
    </dl>
    ${message ? `<p class="buy-message">${safe(message)}</p>` : ""}
    <button type="button" class="btn btn-dark btn-wide" id="placeBtn">${method === "COD" ? "Place order" : "Place order and pay"} · ${taka(c.total)}</button>
    <p class="buy-note">The pieces are held for you as soon as you place the order.</p>`;
  el("placeBtn").addEventListener("click", placeOrder);
}

document.addEventListener("click", (event) => {
  const s = event.target.closest("[data-speed]");
  const m = event.target.closest("[data-method]");
  if (!s && !m) return;
  if (s) speed = s.dataset.speed;
  if (m) method = m.dataset.method;
  drawChoices();
  drawSummary();
});

function showErrors(field, message) {
  document.querySelectorAll(".co-error").forEach((e) => (e.textContent = ""));
  const spot = document.querySelector(`.co-error[data-for="${field}"]`);
  if (spot) {
    spot.textContent = message;
    spot.closest(".co-field").querySelector("input, select, textarea").focus();
  } else {
    drawSummary(message);
  }
}

async function placeOrder() {
  const body = {
    recipientName: el("recipientName").value.trim(),
    phone: el("phone").value.trim(),
    district: el("district").value,
    address: el("address").value.trim(),
    deliveryType: speed,
    paymentMethod: method,
  };
  if (body.recipientName.length < 2) return showErrors("recipientName", "Enter the name of the person receiving the parcel.");
  if (!/^01[3-9]\d{8}$/.test(body.phone.replace(/\D/g, ""))) return showErrors("phone", "Enter an 11-digit mobile number, e.g. 01712345678.");
  if (!body.district) return showErrors("district", "Choose your district.");
  if (body.address.length < 10) return showErrors("address", "Enter the full address: house, road, area.");

  el("placeBtn").disabled = true;
  try {
    const response = await fetch("/api/shop/orders", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
    if (response.status === 401) return location.assign(loginUrl());
    const result = await response.json();
    if (!result.ok) {
      if (result.field === "cart") {   // pieces sold meanwhile: show the cart again
        sessionStorage.setItem("shopNotice", result.message);
        return location.assign("cart.html");
      }
      el("placeBtn").disabled = false;
      return showErrors(result.field, result.message);
    }
    updateCartCount(0);
    sessionStorage.setItem("shopNotice", result.message);
    location.assign(method === "COD" ? `orders.html#${result.orderId}` : `pay.html#${result.orderId}`);
  } catch (error) {
    el("placeBtn").disabled = false;
    drawSummary("Can't reach the shop right now. Please try again.");
  }
}

async function startPage() {
  const user = await startShopHeader("cart");
  if (!user) return location.replace(loginUrl());
  if (user.role !== "Customer") return location.replace("cart.html");
  try {
    const response = await fetch("/api/shop/checkout");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    data = result;
  } catch (error) {
    el("checkoutForm").innerHTML = `<div class="shop-empty"><p>Can't load checkout. Please refresh the page.</p></div>`;
    return;
  }
  if (!data.cart.pieces) return location.replace("cart.html");

  const c = data.customer;
  el("recipientName").value = c.name;
  el("phone").value = c.phone;
  el("address").value = c.address;
  el("district").innerHTML = `<option value="">Choose your district…</option>` +
    data.districts.map((d) => `<option ${d === c.district ? "selected" : ""}>${safe(d)}</option>`).join("");
  el("district").addEventListener("change", () => drawSummary());
  drawChoices();
  drawSummary();
}

startPage();
