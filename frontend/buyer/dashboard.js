// =========================================================
// GarmentsOMS: Buyer Dashboard
// Only logged-in Buyers may see this page (portal.js + shared/session.js).
// =========================================================

async function startPage() {
  const user = await startBuyerPage("dashboard");

  document.getElementById("firstName").textContent = user.fullName.split(" ")[0];

  // "Good morning" / "Good afternoon" / "Good evening" + today's date
  const hour = new Date().getHours();
  document.getElementById("greeting").textContent =
    hour < 12 ? "Good morning" : hour < 17 ? "Good afternoon" : "Good evening";
  document.getElementById("today").textContent = new Date().toLocaleDateString("en-GB", {
    weekday: "long", day: "numeric", month: "long", year: "numeric",
  });

  showRecentOrders();
}

// The 3 newest orders (GET /api/buyer/orders), each linking to My Orders

async function showRecentOrders() {
  try {
    const response = await fetch("/api/buyer/orders");
    const result = await response.json();
    if (!result.ok || result.orders.length === 0) return;   // keep "No orders yet"

    document.getElementById("noOrders").remove();
    document.getElementById("allOrdersLink").hidden = false;
    document.getElementById("recentOrders").innerHTML = result.orders.slice(0, 3).map((o) => `
      <a class="inq-card" href="orders.html#${o.id}">
        <span class="inq-thumb">
          <img src="${GARMENTS[o.garment] ? GARMENTS[o.garment].photo : ""}" alt="" style="${photoFocus(o.garment)}">
          <span class="inq-color" style="background:${safe(o.colorHex)}"></span>
        </span>
        <span class="inq-main">
          <span class="inq-title"><strong>${safe(o.styleName)}</strong><small>${safe(o.poNumber)}</small></span>
          <span class="inq-meta">${o.quantity} pcs · ${o.deliveryDate ? "due " + niceDate(o.deliveryDate) : "date to be fixed"}</span>
          ${o.samplesToReview ? `<span class="review-tag">Sample to review</span>` : ""}
        </span>
        <span class="inq-side">${badgeHtml(o.status, ORDER_LABELS)}<strong>${taka(o.total)}</strong></span>
      </a>`).join("");
  } catch (error) {
    // The dashboard still works without the list
  }
}

startPage();
