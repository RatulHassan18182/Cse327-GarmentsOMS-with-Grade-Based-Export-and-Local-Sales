// =========================================================
// GarmentsOMS: Users (Admin)
//   GET  /api/admin/users                    every account
//   POST /api/admin/users/{id}/approve       a waiting staff sign-up can log in
//   POST /api/admin/users/{id}/decline       a waiting staff sign-up is removed
//   POST /api/admin/users/{id}/active        { active }   switch off / on
//   POST /api/admin/users/{id}/role          { role }     staff roles only
// (backend/admin/AdminController.cpp)
// =========================================================

const STAFF_ROLES = ["Merchandiser", "Store Officer", "QC Inspector", "Production Manager"];
const TABS = [
  { id: "waiting",   name: "Waiting approval", has: (u) => u.waiting },
  { id: "staff",     name: "Staff",            has: (u) => !u.waiting && (u.isStaff || u.role === "Admin") },
  { id: "buyers",    name: "Buyers",           has: (u) => u.role === "Buyer" },
  { id: "customers", name: "Shop customers",   has: (u) => u.role === "Customer" },
  { id: "off",       name: "Switched off",     has: (u) => !u.isActive },
  { id: "all",       name: "All",              has: () => true },
];
// What each role does, for the details panel
const ROLE_NOTE = {
  Admin: "Runs the system: users and factory settings.",
  Buyer: "A foreign company that orders garments for export.",
  Customer: "Buys surplus pieces in the local shop.",
  Merchandiser: "Prices inquiries, runs orders, samples, shipping and invoices.",
  "Store Officer": "Keeps the materials, buys from suppliers, sends out shop orders.",
  "QC Inspector": "Checks every finished piece and gives it a grade.",
  "Production Manager": "Plans orders on the sewing lines and records daily work.",
};

let users = [];
let myId = 0;
let tab = "waiting";
let selectedId = null;
let chosenRole = "";

const current = () => users.find((u) => u.id === selectedId);

// "#waiting" opens a tab, "#12" opens an account
function readAddress() {
  const hash = location.hash.slice(1);
  if (TABS.some((t) => t.id === hash)) { tab = hash; return null; }
  return Number(hash) || null;
}

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((t) => `
    <button type="button" class="status-tab ${t.id === tab ? "active" : ""}" data-tab="${t.id}">
      ${t.name}<span>${users.filter(t.has).length}</span>
    </button>`).join("");
}

el("statusTabs").addEventListener("click", (event) => {
  const button = event.target.closest("[data-tab]");
  if (!button) return;
  tab = button.dataset.tab;
  history.replaceState(null, "", "#" + tab);
  drawTabs();
  drawList();
});
el("searchInput").addEventListener("input", drawList);

function visibleUsers() {
  const words = el("searchInput").value.trim().toLowerCase();
  const inTab = TABS.find((t) => t.id === tab).has;
  return users.filter((u) => inTab(u) && (!words ||
    [u.fullName, u.username, u.email, u.company, u.role].some((text) => String(text).toLowerCase().includes(words))));
}

function statusBadge(u) {
  if (u.waiting) return `<span class="badge badge-waiting">Waiting approval</span>`;
  if (!u.isActive) return `<span class="badge badge-closed">Switched off</span>`;
  return `<span class="badge badge-converted">Active</span>`;
}

function drawList() {
  const items = visibleUsers();
  if (items.length === 0) {
    el("userList").innerHTML = `<div class="empty"><p>${tab === "waiting" ? "No sign-ups are waiting. New staff accounts show up here." : "No accounts here."}</p></div>`;
    return;
  }
  el("userList").innerHTML = items.map((u) => `
    <button type="button" class="inq-card buyer-card ${u.id === selectedId ? "active" : ""}" data-id="${u.id}">
      ${personAvatarHtml(u.fullName, u.photo)}
      <span class="inq-main">
        <span class="inq-title"><strong>${safeText(u.fullName)}</strong>${u.id === myId ? "<small>you</small>" : ""}</span>
        <span class="inq-meta">${safeText(u.role)}${u.company ? " · " + safeText(u.company) : ""} · @${safeText(u.username)}</span>
        ${u.waiting || !u.isActive ? statusBadge(u) : ""}
      </span>
    </button>`).join("");
}

el("userList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectUser(Number(card.dataset.id));
});

// ---------- One account ----------
function selectUser(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  chosenRole = "";
  drawList();
  drawDetail();
  drawActions();
}

function drawDetail() {
  const u = current();
  if (!u) {
    el("userDetail").innerHTML = `<div class="empty"><p>Choose an account to see its details.</p></div>`;
    return;
  }
  const facts = [
    ["Username", "@" + u.username],
    ["Email", u.email ? `<a href="mailto:${safeText(u.email)}">${safeText(u.email)}</a>` : "–", true],
    ["Phone", u.phone ? `<a href="${safeText(telHref(u.phone))}">${safeText(u.phone)}</a>` : "–", true],
    ["Address", u.address || "–"],
    ["Joined", whenText(u.createdAt)],
    u.role === "Buyer" ? ["Company", u.company || "–"] : null,
    u.role === "Buyer" ? ["Export orders", u.orders] : null,
    u.role === "Customer" ? ["Shop orders", u.orders] : null,
  ].filter(Boolean);

  el("userDetail").innerHTML = `
    <div class="detail-top">
      ${personAvatarHtml(u.fullName, u.photo, "big")}
      <div class="detail-head">
        ${statusBadge(u)}
        <h2>${safeText(u.fullName)}</h2>
        <p><span class="role-chip">${safeText(u.role)}</span></p>
      </div>
    </div>
    <p class="admin-note" style="margin-top:0.8rem">${safeText(ROLE_NOTE[u.role] || "")}</p>
    <div class="detail-section">
      <h4>Account</h4>
      <dl class="detail-spec contact-spec">${facts.map(([label, value, html]) =>
        `<div><dt>${label}</dt><dd class="${label === "Address" ? "address" : ""}">${html ? value : safeText(value)}</dd></div>`).join("")}</dl>
    </div>`;
}

function drawActions() {
  const u = current();
  const panel = el("actionPanel");
  if (!u) { panel.innerHTML = ""; return; }

  if (u.waiting) {
    panel.innerHTML = `
      <h3 class="work-title">Approve this sign-up?</h3>
      <p class="admin-note">${safeText(u.fullName)} registered as <strong>${safeText(u.role)}</strong> and verified their email.
        Staff can see orders, buyers and money, so check that this person really works at the factory.</p>
      <div class="user-actions" style="margin-top:0.9rem">
        <button type="button" class="btn btn-dark" data-do="approve">Approve: they can log in</button>
        <button type="button" class="btn btn-outline danger" data-do="decline">Decline and remove</button>
      </div>
      <p class="admin-note">They get an email either way.</p>`;
    return;
  }
  if (u.role === "Admin") {
    panel.innerHTML = `<h3 class="work-title">Admin account</h3>
      <p class="admin-note">${u.id === myId ? "This is you." : ""} Admin accounts can't be switched off or changed here.</p>`;
    return;
  }

  const roleBlock = u.isStaff ? `
    <h3 class="work-title" style="margin-top:1.2rem">Change role</h3>
    <div class="role-pick" role="group" aria-label="Role">${STAFF_ROLES.map((r) => `
      <button type="button" class="${(chosenRole || u.role) === r ? "active" : ""}" data-role="${r}" ${u.isActive ? "" : "disabled"}>${r}</button>`).join("")}
    </div>
    <button type="button" class="btn btn-dark" style="margin-top:0.6rem;width:100%;justify-content:center" data-do="role"
      ${chosenRole && chosenRole !== u.role ? "" : "disabled"}>Save new role</button>
    <p class="admin-note">They are logged out and see the pages of the new role next time.</p>`
    : `<p class="admin-note" style="margin-top:1.2rem">A ${safeText(u.role.toLowerCase())}'s role can't change: their
        ${u.role === "Buyer" ? "company, orders and invoices" : "cart and shop orders"} belong to this role.</p>`;

  panel.innerHTML = `
    <h3 class="work-title">${u.isActive ? "Account is on" : "Account is switched off"}</h3>
    <p class="admin-note">${u.isActive
      ? "Switching off logs them out at once and stops them logging in. Their orders and history stay."
      : "They can't log in. Switch it on again to let them back in."}</p>
    <div class="user-actions" style="margin-top:0.8rem">
      ${u.isActive
        ? `<button type="button" class="btn btn-outline danger" data-do="off">Switch account off</button>`
        : `<button type="button" class="btn btn-dark" data-do="on">Switch account on</button>`}
    </div>
    ${roleBlock}`;
}

el("actionPanel").addEventListener("click", async (event) => {
  const u = current();
  if (!u) return;
  const roleButton = event.target.closest("[data-role]");
  if (roleButton) {
    chosenRole = roleButton.dataset.role;
    drawActions();
    return;
  }
  const button = event.target.closest("[data-do]");
  if (!button) return;
  const what = button.dataset.do;
  const ask = {
    decline: `Decline ${u.fullName}'s sign-up? The account is removed.`,
    off: `Switch off ${u.fullName}'s account? They are logged out at once.`,
    role: `Change ${u.fullName} from ${u.role} to ${chosenRole}?`,
  }[what];
  if (ask && !confirm(ask)) return;

  button.disabled = true;
  const url = `/api/admin/users/${u.id}/`;
  const result =
    what === "approve" ? await sendJson(url + "approve", "POST") :
    what === "decline" ? await sendJson(url + "decline", "POST") :
    what === "role" ? await sendJson(url + "role", "POST", { role: chosenRole }) :
    await sendJson(url + "active", "POST", { active: what === "on" });
  button.disabled = false;
  if (!result.message && !result.ok) return;
  showToast(result.message);
  if (result.ok) {
    if (what === "decline") selectedId = null;
    chosenRole = "";
    await loadUsers();
  }
});

// ---------- Start ----------
async function loadUsers() {
  try {
    const result = await getJson("/api/admin/users");
    users = result.ok ? result.users : [];
    myId = result.myId || 0;
  } catch (error) {
    el("userList").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    return;
  }
  if (selectedId && !current()) selectedId = null;
  drawTabs();
  drawList();
  drawDetail();
  drawActions();
}

window.addEventListener("hashchange", () => {
  const id = readAddress();
  if (id && users.some((u) => u.id === id)) selectUser(id);
  else { drawTabs(); drawList(); }
});

async function startPage() {
  await startAdminPage("users");
  const id = readAddress();
  await loadUsers();
  if (id && users.some((u) => u.id === id)) {
    const chosen = users.find((u) => u.id === id);
    tab = TABS.find((t) => t.id !== "all" && t.has(chosen)).id;
    drawTabs();
    selectUser(id);
  } else if (tab === "waiting" && !users.some((u) => u.waiting) && !location.hash) {
    tab = "all";   // nothing waiting: show everyone
    drawTabs();
    drawList();
  }
}

startPage();
