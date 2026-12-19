// =========================================================
// GarmentsOMS: the Buyer portal's side menu
//   const user = await startBuyerPage("company");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

// The side menu. "soon" = not built yet (shown greyed out).
const BUYER_MENU = [
  { page: "dashboard", label: "Dashboard", href: "dashboard.html",
    icon: "M4 4h7v7H4zM13 4h7v4h-7zM13 10h7v10h-7zM4 13h7v7H4z" },
  { page: "studio", label: "Design Studio", href: "studio.html",
    icon: "M8 3 4 6v4h3v11h10V10h3V6l-4-3c-.5 1.5-2 2.5-4 2.5S8.5 4.5 8 3z" },
  { page: "inquiries", label: "My Inquiries", href: "inquiries.html",
    icon: "M5 4h14v16H5zM9 9h6M9 13h6M9 17h3" },
  { page: "quotations", label: "Quotations", href: "quotations.html",
    icon: "M12 3v18M16.5 7.5C16 6 14.3 5 12 5c-2.8 0-4.5 1.3-4.5 3.2 0 4.3 9 2.3 9 6.6 0 2-1.8 3.2-4.5 3.2-2.4 0-4.1-1-4.6-2.6" },
  { page: "orders", label: "My Orders", href: "orders.html",
    icon: "M3 7h13v10H3zM16 10h3.5L21 13v4h-5M7 19.5a1.5 1.5 0 1 0 0-3 1.5 1.5 0 0 0 0 3zM17 19.5a1.5 1.5 0 1 0 0-3 1.5 1.5 0 0 0 0 3z" },
  { page: "company", label: "My Company", href: "company.html",
    icon: "M4 21V8l8-5 8 5v13M9 21v-6h6v6M8 11h.01M12 11h.01M16 11h.01" },
];

function startBuyerPage(page) {
  return startPortal({ roles: ["Buyer"], label: "Buyer Portal", menu: BUYER_MENU, page });
}
