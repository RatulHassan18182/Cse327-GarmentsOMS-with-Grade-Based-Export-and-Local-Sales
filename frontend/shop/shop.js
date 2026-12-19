// =========================================================
// GarmentsOMS Surplus Shop: the products (public, no login needed)
//   GET  /api/shop/products?collection=tshirts   products with pieces in stock
//   GET  /api/shop/products/{styleId}-{grade}    one product with its flaws
//   POST /api/shop/cart  { poItemId, grade, quantity }   add to cart (Customer login)
// (backend/shop/ShopController.cpp)
//
// shop/index.html#tshirts opens a collection; the landing page's
// Featured Collections link here. Looking is free; adding to the cart needs
// a customer login (the login page brings you back here afterwards).
// =========================================================

const el = (id) => document.getElementById(id);

let user = null;
let products = [];
let collection = "";
let grade = "";            // "" = all grades
let garmentType = "";      // "" = every garment in the collection
let current = null;        // the product in the dialog
let chosenSize = null;     // its poItemId
let quantity = 1;

// ---------- Collections and grade filter ----------
function collectionFromHash() {
  const id = location.hash.slice(1);
  return COLLECTIONS.some((c) => c.id === id) ? id : "";
}

function drawTabs() {
  el("collectionTabs").innerHTML = COLLECTIONS.map((c) => `
    <a href="#${c.id}" class="collection-tab ${c.id === collection ? "active" : ""}">${c.label}</a>`).join("");
  el("gradeFilter").innerHTML = [["", "All grades"], ["A1", "A1"], ["A2", "A2"], ["B", "B"], ["C", "C"]].map(([id, label]) => `
    <button type="button" class="${id === grade ? "active" : ""}" data-grade="${id}">${label}</button>`).join("");
}

// Every garment type of the collection, even ones out of stock (so shoppers see all we make)
function drawTypes() {
  const types = COLLECTIONS.find((c) => c.id === collection).garments;
  const count = (g) => products.filter((p) => p.garment === g && (!grade || p.grade === grade)).length;
  el("typeRow").innerHTML = (types.length > 1 ? `
    <button type="button" class="type-chip ${garmentType === "" ? "active" : ""}" data-type="">All types</button>` : "") +
    types.map((g) => `
      <button type="button" class="type-chip ${g === garmentType ? "active" : ""} ${count(g) ? "" : "empty"}" data-type="${g}">
        ${garmentName(g)}<span>${count(g)}</span></button>`).join("");
}

el("typeRow").addEventListener("click", (event) => {
  const button = event.target.closest("[data-type]");
  if (!button) return;
  garmentType = button.dataset.type;
  drawTypes();
  drawGrid();
});

el("gradeFilter").addEventListener("click", (event) => {
  const button = event.target.closest("[data-grade]");
  if (!button) return;
  grade = button.dataset.grade;
  drawTabs();
  drawTypes();
  drawGrid();
});

window.addEventListener("hashchange", () => {
  collection = collectionFromHash();
  garmentType = "";
  drawTabs();
  loadProducts();
});

// ---------- The products ----------
function sizeChips(p) {
  return p.sizes.map((s) => `<span>${safe(s.size)}</span>`).join("");
}

function drawGrid() {
  const items = products.filter((p) => (!grade || p.grade === grade) && (!garmentType || p.garment === garmentType));
  const name = garmentType ? garmentName(garmentType) + "s" : COLLECTIONS.find((c) => c.id === collection).label;
  const pieces = items.reduce((sum, p) => sum + p.pieces, 0);
  el("resultCount").textContent = items.length
    ? `${items.length} ${items.length === 1 ? "product" : "products"} · ${pieces} pieces${collection ? " in " + name : ""}`
    : "";

  if (!items.length) {
    el("productGrid").innerHTML = `
      <div class="shop-empty">
        <h3>${products.length ? `No ${garmentType ? name.toLowerCase() : "pieces"}${grade ? " in grade " + grade : ""} right now` : `No ${collection ? name.toLowerCase() : "surplus pieces"} in stock right now`}</h3>
        <p>New pieces arrive after each export order passes quality inspection. ${collection ? `<a href="#">See all collections</a>` : "Please check back soon."}</p>
      </div>`;
    return;
  }

  el("productGrid").innerHTML = items.map((p) => {
    const garment = GARMENTS[p.garment] || {};
    return `
      <button type="button" class="product-card" data-product="${p.id}">
        <span class="product-photo">
          <img src="${garment.photo || ""}" alt="" style="${photoFocus(p.garment)}" loading="lazy">
          <b class="grade-pill g-${p.grade.toLowerCase()}">${p.grade}</b>
          <span class="swatch" style="background:${safe(p.colorHex)}" title="${safe(p.colorName)}"></span>
        </span>
        <span class="product-body">
          <span class="product-name">${safe(productName(p))}</span>
          <span class="product-grade">${gradeInfo(p.grade).label}${p.pieces <= 5 ? ` · <em>only ${p.pieces} left</em>` : ""}</span>
          <span class="product-price"><strong>${taka(p.price)}</strong>
            ${p.regularPrice > p.price ? `<s>${taka(p.regularPrice)}</s><i>−${discount(p)}%</i>` : ""}</span>
          <span class="size-row">${sizeChips(p)}</span>
        </span>
      </button>`;
  }).join("");
}

el("productGrid").addEventListener("click", (event) => {
  const card = event.target.closest("[data-product]");
  if (card) openProduct(card.dataset.product);
});

// The grade list at the top: "Like new · 20% off", from the grade prices the admin sets
function drawGradeKey(percents) {
  const key = el("gradeKey");
  if (!key) return;
  key.innerHTML = ["A1", "A2", "B", "C"].map((g) => {
    const off = Math.round(100 - (percents[g] ?? 100));
    if (GRADE_INFO[g]) GRADE_INFO[g].off = off;
    return `<li><b class="grade-pill g-${g.toLowerCase()}">${g}</b><span><strong>${gradeInfo(g).label}</strong> · ${
      g === "A1" ? "spare export pieces" : off + "% off"}</span></li>`;
  }).join("");
}

async function loadProducts() {
  el("productGrid").innerHTML = `<div class="shop-empty"><p>Loading…</p></div>`;
  try {
    const response = await fetch("/api/shop/products?collection=" + encodeURIComponent(collection));
    const result = await response.json();
    products = result.ok ? result.products : [];
    if (result.gradePercents) drawGradeKey(result.gradePercents);
    drawTypes();
  } catch (error) {
    products = [];
    el("productGrid").innerHTML = `<div class="shop-empty"><p>Can't reach the shop right now. Please try again.</p></div>`;
    return;
  }
  drawGrid();
}

// ---------- One product ----------
async function openProduct(id) {
  try {
    const response = await fetch("/api/shop/products/" + id);
    const result = await response.json();
    if (!result.ok) {
      showToast(result.message);
      loadProducts();
      return;
    }
    current = result.product;
  } catch (error) {
    showToast("Can't reach the shop right now. Please try again.");
    return;
  }
  // Start on the first size in stock
  chosenSize = (current.sizes.find((s) => s.available > 0) || {}).poItemId || null;
  quantity = 1;
  drawProduct();
  el("productBox").showModal();
}

function drawProduct(message) {
  const p = current;
  const garment = GARMENTS[p.garment] || {};
  const info = gradeInfo(p.grade);
  const size = p.sizes.find((s) => s.poItemId === chosenSize);
  const defects = (p.defects || []).map((d) => `<li><span>${safe(d.name)}</span><small>${safe(d.severity.toLowerCase())} · ${d.pieces} pc${d.pieces === 1 ? "" : "s"}</small></li>`).join("");

  // What the main button does depends on who is looking
  let action;
  if (!user) {
    action = `<a class="btn btn-dark btn-wide" href="${loginUrl()}">Log in to buy</a>
      <p class="buy-note">Browsing is free. To add to your cart, <a href="${loginUrl()}">log in</a> or <a href="../auth/register.html">create a customer account</a>.</p>`;
  } else if (user.role !== "Customer") {
    action = `<button type="button" class="btn btn-dark btn-wide" disabled>Add to cart</button>
      <p class="buy-note">You are logged in as ${safe(user.role)}. Shopping needs a customer account.</p>`;
  } else {
    action = `<button type="button" class="btn btn-dark btn-wide" id="addBtn" ${size ? "" : "disabled"}>
      Add to cart · ${taka(p.price * quantity)}</button>`;
  }

  el("productBox").innerHTML = `
    <button type="button" class="dialog-close" id="closeProduct" aria-label="Close">×</button>
    <div class="product-detail">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="${safe(productName(p))}" style="${photoFocus(p.garment)}">
        <span class="swatch big" style="background:${safe(p.colorHex)}" title="${safe(p.colorName)}"></span>
      </div>
      <div class="detail-info">
        <p class="detail-kicker">${garmentName(p.garment)} · ${labelOf(FABRICS, p.fabric)}</p>
        <h2 id="productTitle">${safe(productName(p))}</h2>
        <p class="product-price big"><strong>${taka(p.price)}</strong>
          ${p.regularPrice > p.price ? `<s>${taka(p.regularPrice)}</s><i>−${discount(p)}%</i>` : ""}</p>

        <div class="grade-box">
          <b class="grade-pill g-${p.grade.toLowerCase()}">${p.grade}</b>
          <div><strong>${info.label}</strong><span>${info.note}</span></div>
        </div>
        ${defects ? `<p class="detail-label">Flaws our QC team found on these pieces</p><ul class="defect-list">${defects}</ul>` : ""}

        <p class="detail-label">Size</p>
        <div class="size-pick" role="group" aria-label="Size">
          ${p.sizes.map((s) => `<button type="button" class="${s.poItemId === chosenSize ? "active" : ""}" data-size="${s.poItemId}">
            ${safe(s.size)}<small>${s.available} left</small></button>`).join("")}
        </div>

        ${user && user.role === "Customer" ? `
        <p class="detail-label">Quantity</p>
        <div class="qty-stepper">
          <button type="button" data-qty="-1" aria-label="One less" ${quantity <= 1 ? "disabled" : ""}>−</button>
          <span>${quantity}</span>
          <button type="button" data-qty="1" aria-label="One more" ${!size || quantity >= Math.min(size.available, 10) ? "disabled" : ""}>+</button>
        </div>` : ""}

        ${message ? `<p class="buy-message">${safe(message)}</p>` : ""}
        ${action}
      </div>
    </div>`;

  el("closeProduct").addEventListener("click", () => el("productBox").close());
  if (el("addBtn")) el("addBtn").addEventListener("click", addToCart);
}

el("productBox").addEventListener("click", (event) => {
  if (event.target === el("productBox")) return el("productBox").close();   // click outside
  const sizeBtn = event.target.closest("[data-size]");
  const qtyBtn = event.target.closest("[data-qty]");
  if (sizeBtn) {
    chosenSize = Number(sizeBtn.dataset.size);
    const size = current.sizes.find((s) => s.poItemId === chosenSize);
    quantity = Math.min(quantity, size.available);
    drawProduct();
  } else if (qtyBtn) {
    quantity = Math.max(1, quantity + Number(qtyBtn.dataset.qty));
    drawProduct();
  }
});

async function addToCart() {
  el("addBtn").disabled = true;
  try {
    const response = await fetch("/api/shop/cart", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ poItemId: chosenSize, grade: current.grade, quantity }),
    });
    if (response.status === 401) return location.assign(loginUrl());
    const result = await response.json();
    if (!result.ok) return drawProduct(result.message);
    updateCartCount(result.cart.pieces);
    el("productBox").close();
    showToast(result.message);
  } catch (error) {
    drawProduct("Can't reach the shop right now. Please try again.");
  }
}

// ---------- Start ----------
async function startPage() {
  collection = collectionFromHash();
  drawTabs();
  user = await startShopHeader("shop");
  loadProducts();
}

startPage();
