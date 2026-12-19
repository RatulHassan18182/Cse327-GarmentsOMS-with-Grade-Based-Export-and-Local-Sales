// =========================================================
// GarmentsOMS: the staff dashboards (Merchandiser, Store Officer, Production Manager, QC Inspector)
//   <body data-portal="store">   which portal's side menu to draw
//   GET /api/dashboard?role=…     "to do now" tiles, charts and the sections for this page's role
//                                 (staff always get their own; the admin gets the role of the page they opened)
//   GET /api/notifications        the latest unread notifications
// What goes on each dashboard is decided by the server (backend/dashboard/DashboardService.cpp);
// this file only draws it, so all four look the same.
// =========================================================

const DASH_PORTALS = {
  merchandiser: () => startMerchandiserPage("dashboard"),
  store: () => startStorePage("dashboard"),
  production: () => startProductionPage("dashboard"),
  qc: () => startQcPage("dashboard"),
};

// The role each portal's dashboard is for (the admin may open all four)
const DASH_ROLES = { merchandiser: "Merchandiser", store: "Store Officer", production: "Production Manager", qc: "QC Inspector" };

function dashSafe(text) {
  return String(text ?? "").replace(/[&<>"']/g, (c) =>
    ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
}

function dashGreeting() {
  const hour = new Date().getHours();
  return hour < 12 ? "Good morning" : hour < 17 ? "Good afternoon" : "Good evening";
}

function tileHtml(t, big) {
  const inner = `<span>${dashSafe(t.label)}</span><strong>${dashSafe(t.value)}</strong>${t.note ? `<small>${dashSafe(t.note)}</small>` : ""}`;
  const cls = `${big ? "dash-tile" : "dash-number"} ${t.warn ? "warn" : ""}`;
  return t.link ? `<a class="${cls}" href="${dashSafe(t.link)}">${inner}</a>` : `<div class="${cls}">${inner}</div>`;
}

function itemHtml(i) {
  const bar = i.total > 0
    ? `<i class="dash-bar"><b style="width:${Math.min(100, Math.round((i.done / i.total) * 100))}%"></b></i>` : "";
  return `
    <li><a href="${dashSafe(i.link)}" class="${i.warn ? "warn" : ""}">
      <span class="dash-item-text"><strong>${dashSafe(i.title)}</strong><small>${dashSafe(i.detail)}</small>${bar}</span>
      ${i.tag ? `<em class="dash-tag">${dashSafe(i.tag)}</em>` : ""}
    </a></li>`;
}

function sectionHtml(s) {
  const numbers = s.numbers.length ? `<div class="dash-numbers">${s.numbers.map((n) => tileHtml(n, false)).join("")}</div>` : "";
  const items = s.items.length
    ? `<ul class="dash-list">${s.items.map(itemHtml).join("")}</ul>`
    : s.emptyText ? `<p class="dash-empty">${dashSafe(s.emptyText)}</p>` : "";
  return `
    <section class="dash-card">
      <h3>${dashSafe(s.title)}${s.link ? `<a href="${dashSafe(s.link)}">Open →</a>` : ""}</h3>
      ${numbers}${items}
    </section>`;
}

async function notificationsHtml() {
  try {
    const response = await fetch("/api/notifications");
    const result = await response.json();
    if (!result.ok) return "";
    const unread = result.notifications.filter((n) => !n.isRead).slice(0, 5);
    return `
      <section class="dash-card">
        <h3>Latest notifications${result.unread > unread.length ? `<small>${result.unread} unread</small>` : ""}</h3>
        ${unread.length ? `<ul class="dash-list">${unread.map((n) => `
          <li><a href="${dashSafe(n.link || "#")}" data-note="${n.id}">
            <span class="dash-item-text"><strong>${dashSafe(n.title || "Update")}</strong><small>${dashSafe(n.message)}</small></span>
            <em class="dash-tag plain">${typeof bellAgo === "function" ? bellAgo(n.createdAt) : ""}</em>
          </a></li>`).join("")}</ul>`
          : `<p class="dash-empty">You have read everything. New updates show up here and on the bell.</p>`}
      </section>`;
  } catch (error) {
    return "";
  }
}

async function loadDashboard() {
  const box = document.getElementById("dashboard");
  try {
    const role = DASH_ROLES[document.body.dataset.portal] || "";
    const response = await fetch("/api/dashboard?role=" + encodeURIComponent(role));
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    const d = result.dashboard;
    box.innerHTML = `
      <section class="dash-todo" aria-label="To do now">${d.todo.map((t) => tileHtml(t, true)).join("")}</section>
      ${d.charts && d.charts.length ? `<div class="dash-charts">${d.charts.map(chartHtml).join("")}</div>` : ""}
      <div class="dash-grid">${d.sections.map(sectionHtml).join("")}${await notificationsHtml()}</div>`;
  } catch (error) {
    box.innerHTML = `<div class="empty"><p>Can't load your dashboard right now. Please try again.</p></div>`;
  }
}

// Opening a notification from the dashboard marks it read (like the bell)
document.addEventListener("click", (event) => {
  const note = event.target.closest("[data-note]");
  if (note) fetch(`/api/notifications/${note.dataset.note}/read`, { method: "POST", keepalive: true }).catch(() => {});
});

async function startStaffDashboard() {
  const start = DASH_PORTALS[document.body.dataset.portal];
  const user = await start();
  document.getElementById("greeting").textContent = `${dashGreeting()}, ${user.fullName.split(" ")[0]}`;
  document.getElementById("today").textContent =
    new Date().toLocaleDateString("en-GB", { weekday: "long", day: "numeric", month: "long", year: "numeric" });
  document.getElementById("refreshBtn").addEventListener("click", loadDashboard);
  await loadDashboard();
}

startStaffDashboard();
