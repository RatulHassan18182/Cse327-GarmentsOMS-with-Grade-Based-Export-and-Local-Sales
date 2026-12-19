// =========================================================
// GarmentsOMS: the Admin portal's side menu and small helpers
//   const user = await startAdminPage("users");
// (The drawing itself is shared: ../shared/portal.js)
// =========================================================

const ADMIN_MENU = [
  { page: "overview", label: "Overview", href: "overview.html",
    icon: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-3H4zM14 7h6V4h-6z" },
  { page: "users", label: "Users", href: "users.html",
    icon: "M9 11a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM2 21a7 7 0 0 1 14 0M17 11a3 3 0 1 0 0-6M22 21a5 5 0 0 0-4-5" },
  { page: "settings", label: "Factory settings", href: "settings.html",
    icon: "M12 15a3 3 0 1 0 0-6 3 3 0 0 0 0 6zM19.4 15l1.6 1-2 3.4-1.8-.6a8 8 0 0 1-2 1.2L15 22h-4l-.3-2a8 8 0 0 1-2-1.2l-1.8.6-2-3.4 1.6-1a8 8 0 0 1 0-2.3L4.9 11l2-3.4 1.8.6a8 8 0 0 1 2-1.2L11 5h4l.3 2a8 8 0 0 1 2 1.2l1.8-.6 2 3.4-1.6 1a8 8 0 0 1 0 2.3z" },
  { page: "log", label: "Activity log", href: "log.html",
    icon: "M8 6h13M8 12h13M8 18h13M3 6h.01M3 12h.01M3 18h.01" },
];

function startAdminPage(page) {
  return startPortal({ roles: ["Admin"], label: "Admin", menu: ADMIN_MENU, page });
}

const el = (id) => document.getElementById(id);

// "Rahim Uddin" -> "RU"
function initials(name) {
  const words = String(name).trim().split(/\s+/);
  return ((words[0] || "")[0] + ((words[1] || "")[0] || "")).toUpperCase();
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3500);
}

// "2026-11-30 14:05" -> "30 Nov 2026, 2:05 pm"
function whenText(text) {
  if (!text) return "";
  const date = new Date(text.replace(" ", "T"));
  return date.toLocaleDateString("en-GB", { day: "numeric", month: "short", year: "numeric" }) + ", " +
    date.toLocaleTimeString("en-GB", { hour: "numeric", minute: "2-digit", hour12: true });
}

// Sends JSON and returns the answer ({ ok, message, field }); goes to login when logged out
async function sendJson(url, method, body) {
  try {
    const response = await fetch(url, {
      method, headers: { "Content-Type": "application/json" }, body: body ? JSON.stringify(body) : undefined,
    });
    if (response.status === 401) { location.replace("/auth/login.html"); return { ok: false, message: "" }; }
    return await response.json();
  } catch (error) {
    return { ok: false, message: "Can't reach the server. Please try again." };
  }
}

async function getJson(url) {
  const response = await fetch(url);
  if (response.status === 401) { location.replace("/auth/login.html"); throw new Error("logged out"); }
  return response.json();
}

function safeText(text) {
  return String(text ?? "").replace(/[&<>"']/g, (c) =>
    ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
}
