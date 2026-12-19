// =========================================================
// GarmentsOMS Surplus Shop: payment page (SIMULATED, no real gateway, no real money)
//   GET  /api/shop/orders/{id}       the order (amount, status)
//   POST /api/shop/orders/{id}/pay   { method: "bKash" | "Nagad", wallet, otp, pin }
//                                     { method: "Card", cardNumber, expiry, cvv, cardName }
// (backend/shop/ShopController.cpp, rules in backend/shop/CheckoutService.cpp)
//
// pay.html#5 pays order 5. Wallets go number -> code -> PIN like the real apps;
// PIN 00000 (bKash) / 0000 (Nagad) and card 4000 0000 0000 0002 show a failed payment.
// =========================================================

const el = (id) => document.getElementById(id);
const orderId = Number(location.hash.slice(1));

let order = null;
let method = "bKash";
let step = "number";              // wallets: number -> otp -> pin
const wallet = { number: "", otp: "", pin: "" };

const pinLength = () => (method === "bKash" ? 5 : 4);

function head() {
  return `
    <div class="pay-top">
      <p class="demo-tag">Demo payment · no real money moves</p>
      <p class="pay-merchant">GarmentsOMS Surplus Shop</p>
      <p class="pay-amount">${taka(order.total)}</p>
      <p class="pay-for">Order ${safe(order.number)} · ${order.pieces} ${order.pieces === 1 ? "piece" : "pieces"}</p>
      ${order.orderedAt ? `<p class="pay-for">Pay by <strong>${payDeadline(order.orderedAt)}</strong>, or the order is cancelled and its pieces go back to the shop.</p>` : ""}
    </div>
    <div class="pay-tabs" role="group" aria-label="Pay with">
      ${["bKash", "Nagad", "Card"].map((m) => `<button type="button" class="${m === method ? "active" : ""}" data-pay="${m}">${m}</button>`).join("")}
    </div>`;
}

function draw(message) {
  const error = message ? `<p class="buy-message">${safe(message)}</p>` : "";
  if (method === "Card") {
    el("payCard").innerHTML = head() + `
      <form class="pay-form" id="payForm" novalidate>
        <label class="co-field"><span>Card number</span><input id="cardNumber" inputmode="numeric" autocomplete="cc-number" maxlength="23" placeholder="1234 5678 9012 3456"></label>
        <div class="co-grid">
          <label class="co-field"><span>Expiry</span><input id="expiry" inputmode="numeric" autocomplete="cc-exp" maxlength="5" placeholder="MM/YY"></label>
          <label class="co-field"><span>CVV</span><input id="cvv" inputmode="numeric" autocomplete="cc-csc" maxlength="3" placeholder="123"></label>
        </div>
        <label class="co-field"><span>Name on card</span><input id="cardName" autocomplete="cc-name" maxlength="80"></label>
        ${error}
        <button type="submit" class="btn btn-dark btn-wide">Pay ${taka(order.total)}</button>
        <p class="buy-note">Test cards: 4242 4242 4242 4242 is approved, 4000 0000 0000 0002 is declined. Any future expiry and any 3-digit CVV.</p>
      </form>`;
    el("cardNumber").addEventListener("input", (e) => {
      e.target.value = e.target.value.replace(/\D/g, "").slice(0, 19).replace(/(\d{4})(?=\d)/g, "$1 ");
    });
    el("expiry").addEventListener("input", (e) => {
      const d = e.target.value.replace(/\D/g, "").slice(0, 4);
      e.target.value = d.length > 2 ? d.slice(0, 2) + "/" + d.slice(2) : d;
    });
    el("payForm").addEventListener("submit", (e) => {
      e.preventDefault();
      send({ method, cardNumber: el("cardNumber").value, expiry: el("expiry").value, cvv: el("cvv").value, cardName: el("cardName").value.trim() });
    });
    return;
  }

  // bKash / Nagad: three short steps, like the wallet apps
  let body;
  if (step === "number") {
    body = `
      <label class="co-field"><span>Your ${method} account number</span>
        <input id="walletInput" inputmode="numeric" maxlength="11" placeholder="01XXXXXXXXX" value="${safe(wallet.number)}"></label>
      ${error}
      <button type="submit" class="btn btn-dark btn-wide">Send code</button>
      <p class="buy-note">By continuing you agree to pay ${taka(order.total)} to GarmentsOMS Surplus Shop.</p>`;
  } else if (step === "otp") {
    body = `
      <p class="pay-step">We sent a 6-digit code to <b>${safe(wallet.number.slice(0, 3) + "•••••" + wallet.number.slice(8))}</b>.</p>
      <label class="co-field"><span>Verification code</span><input id="walletInput" inputmode="numeric" maxlength="6" placeholder="••••••" autocomplete="one-time-code"></label>
      ${error}
      <button type="submit" class="btn btn-dark btn-wide">Verify</button>
      <p class="buy-note">Demo: no SMS is sent. Type any 6 digits, e.g. 123456.</p>`;
  } else {
    body = `
      <p class="pay-step">Confirm ${taka(order.total)} from <b>${safe(wallet.number.slice(0, 3) + "•••••" + wallet.number.slice(8))}</b>.</p>
      <label class="co-field"><span>${method} PIN</span><input id="walletInput" type="password" inputmode="numeric" maxlength="${pinLength()}" placeholder="${"•".repeat(pinLength())}"></label>
      ${error}
      <button type="submit" class="btn btn-dark btn-wide">Confirm payment</button>
      <p class="buy-note">Demo: any ${pinLength()} digits work; ${"0".repeat(pinLength())} shows a failed payment.</p>`;
  }
  el("payCard").innerHTML = head() + `<form class="pay-form" id="payForm" novalidate>
    <ol class="wallet-steps"><li class="${step === "number" ? "on" : "done"}">Number</li><li class="${step === "otp" ? "on" : step === "pin" ? "done" : ""}">Code</li><li class="${step === "pin" ? "on" : ""}">PIN</li></ol>
    ${body}</form>`;
  el("walletInput").focus();
  el("payForm").addEventListener("submit", (e) => {
    e.preventDefault();
    const value = el("walletInput").value.replace(/\D/g, "");
    if (step === "number") {
      if (!/^01[3-9]\d{8}$/.test(value)) return draw(`Enter your 11-digit ${method} number.`);
      wallet.number = value;
      step = "otp";
      draw();
    } else if (step === "otp") {
      if (!/^\d{6}$/.test(value)) return draw("Enter the 6-digit code.");
      wallet.otp = value;
      step = "pin";
      draw();
    } else {
      if (value.length !== pinLength()) return draw(`Enter your ${pinLength()}-digit PIN.`);
      send({ method, wallet: wallet.number, otp: wallet.otp, pin: value });
    }
  });
}

el("payCard").addEventListener("click", (event) => {
  const tab = event.target.closest("[data-pay]");
  if (!tab || tab.dataset.pay === method) return;
  method = tab.dataset.pay;
  step = "number";
  draw();
});

async function send(body) {
  el("payCard").innerHTML = head() + `<div class="pay-wait"><span class="spinner" aria-hidden="true"></span>
    <p>Contacting ${method === "Card" ? "your bank" : method}…</p></div>`;
  const pause = new Promise((resolve) => setTimeout(resolve, 1500));
  let result;
  try {
    const response = await fetch(`/api/shop/orders/${orderId}/pay`, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
    if (response.status === 401) return location.assign(loginUrl());
    result = await response.json();
  } catch (error) {
    result = { ok: false, message: "Can't reach the shop right now. Please try again." };
  }
  await pause;

  if (result.ok) {
    el("payCard").innerHTML = `
      <div class="pay-result ok">
        <span class="pay-tick" aria-hidden="true">✓</span>
        <h2>Payment successful</h2>
        <p>${taka(order.total)} paid with ${method} for order ${safe(order.number)}.</p>
        <p class="pay-ref">Transaction ID <b>${safe(result.reference)}</b></p>
        <a class="btn btn-dark btn-wide" href="orders.html#${orderId}">View my order</a>
        <a class="pay-link" href="index.html">Keep shopping</a>
      </div>`;
    return;
  }
  if (result.field === "declined") {
    el("payCard").innerHTML = `
      <div class="pay-result fail">
        <span class="pay-cross" aria-hidden="true">!</span>
        <h2>Payment failed</h2>
        <p>${safe(result.message)}</p>
        <p class="buy-note">Your pieces are still held for you.</p>
        <button type="button" class="btn btn-dark btn-wide" id="retryBtn">Try again</button>
        <a class="pay-link" href="orders.html#${orderId}">Pay later or cancel the order</a>
      </div>`;
    el("retryBtn").addEventListener("click", () => { step = "number"; draw(); });
    return;
  }
  if (method !== "Card" && ["wallet", "otp", "pin"].includes(result.field)) step = result.field === "wallet" ? "number" : result.field;
  draw(result.message);
}

async function startPage() {
  const user = await startShopHeader("orders");
  if (!user) return location.replace(loginUrl());
  if (user.role !== "Customer" || !orderId) return location.replace("orders.html");
  try {
    const response = await fetch("/api/shop/orders/" + orderId);
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    order = result.order;
  } catch (error) {
    el("payCard").innerHTML = `<div class="shop-empty"><p>Order not found. <a href="orders.html">See my orders</a></p></div>`;
    return;
  }
  if (order.status !== "Pending" || order.paymentMethod === "COD") return location.replace(`orders.html#${orderId}`);
  if (["bKash", "Nagad", "Card"].includes(order.paymentMethod)) method = order.paymentMethod;
  const notice = sessionStorage.getItem("shopNotice");
  if (notice) { sessionStorage.removeItem("shopNotice"); showToast(notice); }
  draw();
}

startPage();
