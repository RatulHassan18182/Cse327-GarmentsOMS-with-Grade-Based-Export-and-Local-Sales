// =========================================================
// GarmentsOMS: the QC Inspector portal's side menu
//   const user = await startQcPage("inspections");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

const QC_MENU = [
  { page: "dashboard", label: "Dashboard", href: "dashboard.html",
    icon: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-3H4zM14 7h6V4h-6z" },
  { page: "inspections", label: "Inspections", href: "inspections.html",
    icon: "M9 11l3 3 8-8M20 12v7a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1h11" },
];

function startQcPage(page) {
  return startPortal({ roles: ["QC Inspector", "Admin"], label: "QC Inspector", menu: QC_MENU, page });
}
