// =========================================================
// GarmentsOMS: the Merchandiser portal's side menu
//   const user = await startMerchandiserPage("inquiries");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

// "soon" = not built yet (shown greyed out)
const MERCHANDISER_MENU = [
  { page: "dashboard", label: "Dashboard", href: "dashboard.html",
    icon: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-3H4zM14 7h6V4h-6z" },
  { page: "inquiries", label: "Inquiries", href: "inquiries.html",
    icon: "M4 13h4l2 3h4l2-3h4M4 13l2-8h12l2 8v6H4z" },
  { page: "orders", label: "Orders", href: "orders.html",
    icon: "M5 4h14v16H5zM9 9h6M9 13h6M9 17h3" },
  { page: "materials", label: "Materials", href: "materials.html",
    icon: "M9 4h6l1 2h3v15H5V6h3zM9 11h6M9 15h6" },
  { page: "shipments", label: "Shipments", href: "shipments.html",
    icon: "M3 7h11v10H3zM14 10h4l3 3v4h-7M7 20a2 2 0 1 0 0-4 2 2 0 0 0 0 4zM17 20a2 2 0 1 0 0-4 2 2 0 0 0 0 4z" },
  { page: "invoices", label: "Invoices", href: "invoices.html",
    icon: "M6 3h12v18l-3-2-3 2-3-2-3 2zM9 8h6M9 12h6M9 16h3" },
  { page: "samples", label: "Samples", href: "samples.html",
    icon: "M8 3 4 6v4h3v11h10V10h3V6l-4-3c-.5 1.5-2 2.5-4 2.5S8.5 4.5 8 3z" },
  { page: "buyers", label: "Buyers", href: "buyers.html",
    icon: "M9 11a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM2 21c0-4 3-6 7-6s7 2 7 6M17 11a3 3 0 1 0 0-6M22 21c0-3-2-5-5-5" },
];

function startMerchandiserPage(page) {
  return startPortal({ roles: ["Merchandiser", "Admin"], label: "Merchandiser", menu: MERCHANDISER_MENU, page });
}
