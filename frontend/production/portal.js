// =========================================================
// GarmentsOMS: the Production Manager portal's side menu
//   const user = await startProductionPage("orders");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

const PRODUCTION_MENU = [
  { page: "dashboard", label: "Dashboard", href: "dashboard.html",
    icon: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-3H4zM14 7h6V4h-6z" },
  { page: "orders", label: "Production", href: "orders.html",
    icon: "M3 21V9l6 4V9l6 4V5h6v16zM7 17h2M12 17h2M17 17h2" },
];

function startProductionPage(page) {
  return startPortal({ roles: ["Production Manager", "Admin"], label: "Production Manager", menu: PRODUCTION_MENU, page });
}
