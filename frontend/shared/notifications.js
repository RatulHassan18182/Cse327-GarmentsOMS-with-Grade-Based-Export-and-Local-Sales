// =========================================================
// GarmentsOMS: the notification bell (every portal and the shop)
//   startBell(buttonElement)   shows the unread count on the button and opens the list on click
//   GET  /api/notifications            latest 30 + unread count
//   GET  /api/notifications/count      unread count (checked every minute)
//   POST /api/notifications/{id}/read  one read
//   POST /api/notifications/read-all   all read
// (backend/notifications/NotificationController.cpp)
// Its styles are added by this file, so a page only needs the script and a button.
// =========================================================

const BELL_CHECK_EVERY = 60 * 1000;   // ms

const BELL_CSS = `
.bell-btn { position: relative; display: grid; place-items: center; width: 36px; height: 36px; flex-shrink: 0;
  border: 0; border-radius: 50%; background: rgba(255, 255, 255, 0.08); color: inherit; cursor: pointer; }
.bell-btn:hover { background: rgba(255, 255, 255, 0.16); }
.bell-btn.light { background: var(--offwhite, #f2f1ed); }
.bell-btn.light:hover { background: var(--cream, #e6e3dc); }
.bell-btn svg { width: 18px; height: 18px; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
.bell-count { position: absolute; top: -3px; right: -3px; min-width: 18px; height: 18px; padding: 0 5px; border-radius: 99px;
  background: #c0533e; color: #fff; font-size: 0.66rem; font-weight: 700; line-height: 18px; text-align: center; }
.bell-panel { position: fixed; z-index: 60; width: min(380px, calc(100vw - 24px)); max-height: min(560px, calc(100vh - 40px));
  display: flex; flex-direction: column; border-radius: 20px; background: #fff; color: #1a1c1f;
  box-shadow: 0 24px 60px -18px rgba(0, 0, 0, 0.45); overflow: hidden; font-family: var(--sans, system-ui, sans-serif); }
.bell-head { display: flex; justify-content: space-between; align-items: center; gap: 0.5rem; padding: 0.9rem 1rem 0.7rem;
  border-bottom: 1px solid #ece8e1; }
.bell-head strong { font-family: var(--display, inherit); font-size: 1rem; }
.bell-head button { border: 0; background: none; font: inherit; font-size: 0.8rem; font-weight: 600; color: #8a6a45; cursor: pointer; }
.bell-list { list-style: none; margin: 0; padding: 0.3rem; overflow-y: auto; }
.bell-item { display: grid; grid-template-columns: 10px minmax(0, 1fr); gap: 0.55rem; width: 100%; padding: 0.65rem 0.7rem;
  border: 0; border-radius: 14px; background: none; font: inherit; text-align: left; color: inherit; cursor: pointer; }
.bell-item:hover { background: #f6f4ef; }
.bell-item .dot { width: 8px; height: 8px; margin-top: 0.35rem; border-radius: 50%; background: transparent; }
.bell-item.unread .dot { background: #b0906a; }
.bell-item strong { display: block; font-size: 0.86rem; }
.bell-item.unread strong { color: #1a1c1f; }
.bell-item:not(.unread) strong { font-weight: 600; color: #4a4d52; }
.bell-item p { margin: 0.1rem 0 0; font-size: 0.8rem; line-height: 1.4; color: #676a6f; }
.bell-item small { display: block; margin-top: 0.2rem; font-size: 0.72rem; color: #9a9da2; }
.bell-empty { padding: 2rem 1rem; text-align: center; font-size: 0.88rem; color: #676a6f; }
`;

// "5 min ago", "3 h ago", "2 days ago", else the date
function bellAgo(text) {
  const then = new Date(text.replace(" ", "T"));
  const minutes = Math.round((Date.now() - then) / 60000);
  if (minutes < 1) return "just now";
  if (minutes < 60) return `${minutes} min ago`;
  if (minutes < 24 * 60) return `${Math.round(minutes / 60)} h ago`;
  if (minutes < 7 * 24 * 60) return `${Math.round(minutes / 1440)} days ago`;
  return then.toLocaleDateString("en-GB", { day: "numeric", month: "short" });
}

function bellSafe(text) {
  const div = document.createElement("div");
  div.textContent = text;
  return div.innerHTML;
}

function startBell(button) {
  if (!document.getElementById("bellStyles")) {
    const style = document.createElement("style");
    style.id = "bellStyles";
    style.textContent = BELL_CSS;
    document.head.appendChild(style);
  }
  button.classList.add("bell-btn");
  button.setAttribute("aria-label", "Notifications");
  button.innerHTML = `<svg viewBox="0 0 24 24"><path d="M6 16V11a6 6 0 0 1 12 0v5l1.5 2h-15zM10 20a2 2 0 0 0 4 0"/></svg>
    <b class="bell-count" hidden>0</b>`;
  const badge = button.querySelector(".bell-count");

  const panel = document.createElement("div");
  panel.className = "bell-panel";
  panel.hidden = true;
  panel.setAttribute("role", "dialog");
  panel.setAttribute("aria-label", "Notifications");
  document.body.appendChild(panel);

  function showCount(n) {
    badge.textContent = n > 99 ? "99+" : n;
    badge.hidden = !n;
  }

  async function refreshCount() {
    try {
      const response = await fetch("/api/notifications/count");
      if (!response.ok) return;
      const result = await response.json();
      if (result.ok) showCount(result.unread);
    } catch (error) { /* try again next time */ }
  }

  // Next to the button: beside the sidebar, or under a header button
  function place() {
    const box = button.getBoundingClientRect();
    if (box.left < 320) {                       // in the sidebar (left side): beside it, level with the bell
      panel.style.left = Math.min(box.right + 16, window.innerWidth - panel.offsetWidth - 12) + "px";
      panel.style.top = Math.max(12, Math.min(box.top, window.innerHeight - panel.offsetHeight - 12)) + "px";
      panel.style.bottom = panel.style.right = "";
    } else {                                    // in a top bar (right side)
      panel.style.right = Math.max(12, window.innerWidth - box.right) + "px";
      panel.style.top = box.bottom + 10 + "px";
      panel.style.left = panel.style.bottom = "";
    }
  }

  async function open() {
    panel.innerHTML = `<div class="bell-empty">Loading…</div>`;
    panel.hidden = false;
    place();
    try {
      const response = await fetch("/api/notifications");
      const result = await response.json();
      if (!result.ok) throw new Error();
      showCount(result.unread);
      draw(result.notifications, result.unread);
    } catch (error) {
      panel.innerHTML = `<div class="bell-empty">Can't load notifications right now.</div>`;
    }
    place();
  }

  function draw(list, unread) {
    panel.innerHTML = `
      <div class="bell-head"><strong>Notifications</strong>${unread ? `<button type="button" data-all>Mark all read</button>` : ""}</div>
      ${list.length ? `<ul class="bell-list">${list.map((n) => `
        <li><button type="button" class="bell-item ${n.isRead ? "" : "unread"}" data-id="${n.id}" data-link="${bellSafe(n.link)}">
          <span class="dot"></span>
          <span><strong>${bellSafe(n.title || "Update")}</strong><p>${bellSafe(n.message)}</p><small>${bellAgo(n.createdAt)}</small></span>
        </button></li>`).join("")}</ul>`
      : `<div class="bell-empty">Nothing yet. Updates about your work show up here.</div>`}`;
  }

  panel.addEventListener("click", async (event) => {
    if (event.target.closest("[data-all]")) {
      await fetch("/api/notifications/read-all", { method: "POST" }).catch(() => {});
      return open();
    }
    const item = event.target.closest("[data-id]");
    if (!item) return;
    await fetch(`/api/notifications/${item.dataset.id}/read`, { method: "POST" }).catch(() => {});
    panel.hidden = true;
    refreshCount();
    if (item.dataset.link) location.assign(item.dataset.link);
  });

  button.addEventListener("click", (event) => {
    event.stopPropagation();
    if (panel.hidden) open(); else panel.hidden = true;
  });
  document.addEventListener("click", (event) => {
    if (!panel.hidden && !panel.contains(event.target)) panel.hidden = true;
  });
  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape") panel.hidden = true;
  });
  window.addEventListener("resize", () => { if (!panel.hidden) place(); });

  refreshCount();
  setInterval(refreshCount, BELL_CHECK_EVERY);
}
