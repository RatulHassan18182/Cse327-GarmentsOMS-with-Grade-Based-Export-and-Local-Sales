// =========================================================
// GarmentsOMS Surplus Shop: the cart (Customer login)
//   GET /api/shop/cart                                   the cart
//   PUT /api/shop/cart  { poItemId, grade, quantity }    set a line's quantity (0 removes it)
// (backend/shop/ShopController.cpp)
//
// A cart doesn't hold pieces for you: someone else can buy them first, and they
// then drop out of your cart. Pieces are locked when you check out.
// =========================================================

const el = (id) => document.getElementById(id);
let cart = null;

function drawCart(notice) {
  if (!cart.lines.length) {
    el("cartLines").innerHTML = `
      ${notice ? `<p class="cart-notice">${safe(notice)}</p>` : ""}
      <div class="shop-empty">
        <h3>Your cart is empty</h3>
        <p><a href="index.html">Browse the surplus shop</a>: export-made menswear 20–60% below the regular price.</p>
      </div>`;
    el("cartSummary").innerHTML = "";
    updateCartCount(0);
    return;
  }

  el("cartLines").innerHTML = (notice ? `<p class="cart-notice">${safe(notice)}</p>` : "") + cart.lines.map((l) => {
    const garment = GARMENTS[l.garment] || {};
    return `
      <article class="cart-line">
        <a class="line-photo" href="index.html">
          <img src="${garment.photo || ""}" alt="" style="${photoFocus(l.garment)}">
          <span class="swatch" style="background:${safe(l.colorHex)}"></span>
        </a>
        <div class="line-info">
          <strong>${safe(productName(l))}</strong>
          <span>Size ${safe(l.size)} · <b class="grade-pill small g-${l.grade.toLowerCase()}">${l.grade}</b> ${gradeInfo(l.grade).label}</span>
          <span class="line-each">${taka(l.price)} each${l.regularPrice > l.price ? ` <s>${taka(l.regularPrice)}</s>` : ""}</span>
        </div>
        <div class="qty-stepper">
          <button type="button" data-line="${l.poItemId}" data-grade="${l.grade}" data-to="${l.quantity - 1}" aria-label="One less" ${l.quantity <= 1 ? "disabled" : ""}>−</button>
          <span>${l.quantity}</span>
          <button type="button" data-line="${l.poItemId}" data-grade="${l.grade}" data-to="${l.quantity + 1}" aria-label="One more" ${l.quantity >= 10 ? "disabled" : ""}>+</button>
        </div>
        <strong class="line-total">${taka(l.price * l.quantity)}</strong>
        <button type="button" class="line-remove" data-line="${l.poItemId}" data-grade="${l.grade}" data-to="0" aria-label="Remove">Remove</button>
      </article>`;
  }).join("");

  const saved = cart.lines.reduce((sum, l) => sum + (l.regularPrice - l.price) * l.quantity, 0);
  el("cartSummary").innerHTML = `
    <h2>Summary</h2>
    <dl>
      <div><dt>${cart.pieces} ${cart.pieces === 1 ? "piece" : "pieces"}</dt><dd>${taka(cart.subtotal)}</dd></div>
      ${saved > 0 ? `<div class="saved"><dt>You save</dt><dd>${taka(saved)}</dd></div>` : ""}
      <div class="muted"><dt>Delivery and VAT</dt><dd>at checkout</dd></div>
    </dl>
    <a class="btn btn-dark btn-wide" href="checkout.html">Checkout</a>
    <p class="buy-note">Pay with bKash, Nagad, card or cash on delivery. Pieces aren't held for you until you check out.</p>`;
  updateCartCount(cart.pieces);
}

document.addEventListener("click", async (event) => {
  const button = event.target.closest("[data-to]");
  if (!button) return;
  button.disabled = true;
  try {
    const response = await fetch("/api/shop/cart", {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ poItemId: Number(button.dataset.line), grade: button.dataset.grade, quantity: Number(button.dataset.to) }),
    });
    if (response.status === 401) return location.assign(loginUrl());
    const result = await response.json();
    if (!result.ok) {
      showToast(result.message);
      button.disabled = false;
      return;
    }
    cart = result.cart;
    drawCart(result.message.startsWith("Only") ? result.message : "");
  } catch (error) {
    showToast("Can't reach the shop right now. Please try again.");
    button.disabled = false;
  }
});

async function startPage() {
  const user = await startShopHeader("cart");
  if (!user) return location.replace(loginUrl());
  if (user.role !== "Customer") {
    el("cartLines").innerHTML = `<div class="shop-empty"><h3>Carts are for customers</h3>
      <p>You are logged in as ${safe(user.role)}. Shopping needs a customer account.</p></div>`;
    return;
  }
  try {
    const response = await fetch("/api/shop/cart");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    cart = result.cart;
    // A message from checkout (e.g. pieces sold meanwhile) wins over the cart's own notice
    const notice = sessionStorage.getItem("shopNotice");
    sessionStorage.removeItem("shopNotice");
    drawCart(notice || (cart.removed ? `${cart.removed} ${cart.removed === 1 ? "piece was" : "pieces were"} sold to someone else and left your cart.` : ""));
  } catch (error) {
    el("cartLines").innerHTML = `<div class="shop-empty"><p>Can't load your cart. Please refresh the page.</p></div>`;
  }
}

startPage();
