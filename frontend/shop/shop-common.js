// =========================================================
// GarmentsOMS Surplus Shop: parts every shop page uses
//   const user = await startShopHeader("shop");   draws the header, returns the user or null
//   updateCartCount(n)                             the number on the cart button
//   loginUrl()                                     login page that comes back here afterwards
//   productName(p), gradeInfo(grade), discount(p)
// Needs shared/session.js, shared/garments.js and shared/inquiry-view.js.
// =========================================================

// The landing page's Featured Collections and the garments in each. Together they cover
// every garment the factory makes (same list as backend/shop/ShopService.cpp).
const COLLECTIONS = [
  { id: "",         label: "All",          garments: ["tshirt", "polo", "shirt", "pant", "shorts", "jacket", "hoodie", "sweatshirt"] },
  { id: "shirts",   label: "Men's Shirts", garments: ["shirt"] },
  { id: "tshirts",  label: "T-Shirts",     garments: ["tshirt", "polo"] },
  { id: "trousers", label: "Trousers",     garments: ["pant", "shorts"] },
  { id: "jackets",  label: "Jackets",      garments: ["jacket"] },
  { id: "casual",   label: "Casual Wear",  garments: ["hoodie", "sweatshirt"] },
];

// What each surplus grade means for a shopper
const GRADE_INFO = {
  A1: { label: "Perfect",    note: "No flaw at all: export-quality pieces left over from an export order.", off: 0 },
  A2: { label: "Like new",   note: "A tiny flaw you will hardly notice.", off: 20 },
  B:  { label: "Small flaw", note: "A visible but small flaw, e.g. a stain or uneven stitch.", off: 40 },
  C:  { label: "Seconds",    note: "A clear flaw. Great for everyday or work wear.", off: 60 },
};
const gradeInfo = (grade) => GRADE_INFO[grade] || { label: grade, note: "", off: 0 };

// An order paid online must be paid within 24 hours of ordering (CheckoutService::PAY_WITHIN_HOURS)
const PAY_WITHIN_HOURS = 24;
// "2026-11-30 15:40" -> "1 Dec, 3:40 pm"
function payDeadline(orderedAt) {
  const by = new Date(new Date(orderedAt.replace(" ", "T")).getTime() + PAY_WITHIN_HOURS * 3600000);
  return by.toLocaleDateString("en-GB", { day: "numeric", month: "short" }) + ", " +
    by.toLocaleTimeString("en-GB", { hour: "numeric", minute: "2-digit", hour12: true });
}

// "Black Cotton T-Shirt"
function productName(p) {
  const fabric = { cotton: "Cotton", cotton_poly: "Cotton-Poly", polyester: "Polyester", fleece: "Fleece" }[p.fabric] || "";
  return `${p.colorName} ${fabric} ${garmentName(p.garment)}`.replace(/\s+/g, " ").trim();
}

const discount = (p) => (p.regularPrice > 0 ? Math.round((1 - p.price / p.regularPrice) * 100) : 0);

// The login page, coming back to this page (and its #collection) afterwards
function loginUrl() {
  return "/auth/login.html?next=" + encodeURIComponent(location.pathname + location.hash);
}

function updateCartCount(n) {
  const badge = document.getElementById("cartCount");
  if (!badge) return;
  badge.textContent = n;
  badge.hidden = !n;
}

async function startShopHeader(page) {
  const header = document.getElementById("shopHeader");
  header.innerHTML = `
    <div class="bar">
      <a href="../landing/index.html" class="logo">Garments<span>OMS</span></a>
      <nav class="bar-links" aria-label="Shop">
        <a href="../landing/index.html">Home</a>
        <a href="index.html" class="${page === "shop" ? "active" : ""}">Surplus Shop</a>
      </nav>
      <div class="bar-actions">
        <span id="account"></span>
        <a href="cart.html" class="cart-btn ${page === "cart" ? "active" : ""}" aria-label="Cart">
          <svg viewBox="0 0 24 24"><path d="M6 7h12l-1 13H7zM9 7a3 3 0 0 1 6 0"/></svg>
          <span>Cart</span><b id="cartCount" hidden>0</b>
        </a>
      </div>
    </div>`;

  const user = await currentUser();
  const account = document.getElementById("account");
  if (!user) {
    account.innerHTML = `<a href="${loginUrl()}" class="bar-login">Log in</a>
      <a href="../auth/register.html" class="bar-join">Create account</a>`;
    return null;
  }
  // Customers see their orders; staff and buyers can look around, their own pages a click away
  const own = user.role === "Customer"
    ? `<a href="orders.html" class="bar-login bar-own ${page === "orders" ? "active" : ""}">My orders</a>`
    : `<a href="${homePageFor(user.role)}" class="bar-login bar-own">My portal</a>`;
  // The name opens a small account menu (who is logged in, change password, log out)
  account.innerHTML = `${own}<button type="button" id="shopBell" class="light"></button>
    <div class="account-menu">
      <button type="button" class="bar-user" id="accountBtn" aria-haspopup="true" aria-expanded="false">
        ${safe(user.fullName.split(" ")[0])}<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 9l6 6 6-6"/></svg>
      </button>
      <div class="account-pop" id="accountPop" hidden>
        <p><strong>${safe(user.fullName)}</strong><small>${safe(user.role === "Customer" ? "Shop customer" : user.role)}</small></p>
        ${user.role === "Customer" ? `<a href="orders.html">My orders</a>` : `<a href="${homePageFor(user.role)}">My portal</a>`}
        <a href="../auth/change-password.html">My account</a>
        <button type="button" id="shopLogout">Log out</button>
      </div>
    </div>`;
  document.getElementById("shopLogout").addEventListener("click", logout);
  const accountBtn = document.getElementById("accountBtn"), accountPop = document.getElementById("accountPop");
  accountBtn.addEventListener("click", (event) => {
    event.stopPropagation();
    accountPop.hidden = !accountPop.hidden;
    accountBtn.setAttribute("aria-expanded", String(!accountPop.hidden));
  });
  document.addEventListener("click", (event) => {
    if (!accountPop.hidden && !event.target.closest(".account-menu")) {
      accountPop.hidden = true;
      accountBtn.setAttribute("aria-expanded", "false");
    }
  });
  if (typeof startBell === "function") startBell(document.getElementById("shopBell"));   // shared/notifications.js

  if (user.role === "Customer") {
    try {
      const response = await fetch("/api/shop/cart");
      const result = await response.json();
      if (result.ok) updateCartCount(result.cart.pieces);
    } catch (error) { /* the count is only a convenience */ }
  }
  return user;
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "shop-toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}
