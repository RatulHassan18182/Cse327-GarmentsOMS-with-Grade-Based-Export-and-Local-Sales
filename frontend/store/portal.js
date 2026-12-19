// =========================================================
// GarmentsOMS: the Store Officer portal's side menu, and small
// helpers both store pages use.
//   const user = await startStorePage("stock");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

// "soon" = not built yet (shown greyed out)
const STORE_MENU = [
  { page: "dashboard", label: "Dashboard", href: "dashboard.html",
    icon: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-3H4zM14 7h6V4h-6z" },
  { page: "stock", label: "Stock", href: "stock.html",
    icon: "M3 8l9-5 9 5v12H3zM7 20v-7h10v7M7 16h10" },
  { page: "suppliers", label: "Suppliers", href: "suppliers.html",
    icon: "M3 7h11v10H3zM14 10h4l3 3v4h-7M7 20a2 2 0 1 0 0-4 2 2 0 0 0 0 4zM17 20a2 2 0 1 0 0-4 2 2 0 0 0 0 4z" },
  { page: "purchases", label: "Purchases", href: "purchases.html",
    icon: "M6 6h15l-2 8H8L6 3H3M9 20a1 1 0 1 0 0-2 1 1 0 0 0 0 2zM18 20a1 1 0 1 0 0-2 1 1 0 0 0 0 2z" },
  { page: "shop-orders", label: "Shop orders", href: "shop-orders.html",
    icon: "M6 7h12l-1 13H7zM9 7a3 3 0 0 1 6 0M9 12h6" },
  { page: "issues", label: "Order materials", href: "issues.html",
    icon: "M9 4h6l1 2h3v15H5V6h3zM9 11h6M9 15h6" },
];

function startStorePage(page) {
  return startPortal({ roles: ["Store Officer", "Admin"], label: "Store Officer", menu: STORE_MENU, page });
}

// (qty() lives in ../shared/materials-view.js, which every store page loads)

// Two letters for an avatar: "Ashulia Knit Fabrics" -> "AK"
function initials(name) {
  const words = name.trim().split(/\s+/);
  return ((words[0] || "")[0] + ((words[1] || "")[0] || "")).toUpperCase();
}

const plural = (count, word) => `${count} ${word}${count === 1 ? "" : "s"}`;

// Low stock: below the alert level (an alert level of 0 means "never warn")
const isLow = (m) => m.isActive && m.reorderLevel > 0 && m.onHand < m.reorderLevel;

// Sends JSON. Returns the answer, or null when the user is no longer logged in.
async function sendJson(url, method, body) {
  const response = await fetch(url, { method, headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
  if (response.status === 401) {
    location.replace("/auth/login.html");
    return null;
  }
  return response.json();
}

// Shows a server answer in a form: next to the field it is about, or at the bottom
function showFormError(form, messageEl, result) {
  const spot = form.querySelector(`[data-for="${result.field}"]`);
  if (spot) spot.textContent = result.message;
  else { messageEl.className = "form-message fail"; messageEl.textContent = result.message; }
}

function clearFormErrors(form, messageEl) {
  form.querySelectorAll(".error").forEach((e) => (e.textContent = ""));
  messageEl.textContent = "";
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}
