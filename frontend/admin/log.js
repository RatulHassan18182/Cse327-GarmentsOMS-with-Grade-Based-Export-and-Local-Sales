// =========================================================
// GarmentsOMS: Activity log (Admin)
//   GET /api/admin/log   the latest 300 admin actions, newest first
// (backend/admin/AdminController.cpp; rows are written by AdminService)
// =========================================================

const TABS = [
  { name: "All",      has: () => true },
  { name: "Users",    has: (e) => e.area === "Users" },
  { name: "Settings", has: (e) => e.area === "Settings" },
];

let entries = [];
let tab = "All";

function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.name === tab ? "active" : ""}" data-tab="${t.name}">
      ${t.name}<span>${entries.filter(t.has).length}</span>
    </button>`).join("");
}

el("statusTabs").addEventListener("click", (event) => {
  const button = event.target.closest("[data-tab]");
  if (!button) return;
  tab = button.dataset.tab;
  drawTabs();
  drawLog();
});
el("searchInput").addEventListener("input", drawLog);

function drawLog() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.name === tab).has;
  const list = entries.filter((e) => inTab(e) && (!words ||
    [e.adminName, e.action, e.details].some((text) => text.toLowerCase().includes(words))));
  if (list.length === 0) {
    el("logPanel").innerHTML = `<div class="empty"><p>${entries.length ? "Nothing matches." :
      "Nothing yet. Approving accounts and changing settings is written down here."}</p></div>`;
    return;
  }
  el("logPanel").innerHTML = `
    <table class="log-table">
      <thead><tr><th>When</th><th>Area</th><th>What</th><th>Details</th><th>By</th></tr></thead>
      <tbody>${list.map((e) => `
        <tr>
          <td class="when">${whenText(e.createdAt)}</td>
          <td class="area"><span class="area-${e.area.toLowerCase()}">${safeText(e.area)}</span></td>
          <td><strong>${safeText(e.action)}</strong></td>
          <td>${safeText(e.details)}</td>
          <td>${safeText(e.adminName)}</td>
        </tr>`).join("")}</tbody>
    </table>`;
}

async function startPage() {
  await startAdminPage("log");
  try {
    const result = await getJson("/api/admin/log");
    entries = result.ok ? result.entries : [];
  } catch (error) {
    el("logPanel").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    return;
  }
  drawTabs();
  drawLog();
}

startPage();
