// =========================================================
// GarmentsOMS: shared parts of every logged-in portal page
//
//   const user = await startPortal({
//     roles: ["Buyer"],            // who may open the page
//     label: "Buyer Portal",       // small text under the logo
//     menu: BUYER_MENU,            // [{ page, label, href | soon, icon }]
//     page: "company",             // which menu item is highlighted
//   });
//
// It checks the login (shared/session.js), draws the side menu, fills in
// the user's name, wires "Log out" and starts the notification bell
// (shared/notifications.js, loaded before this file). Each page only needs:
//   <aside class="sidebar" id="sidebar"></aside>
// =========================================================

function menuItemHtml(item, activePage) {
  const icon = `<svg viewBox="0 0 24 24"><path d="${item.icon}"/></svg>`;
  if (item.soon) return `<span class="menu-item soon">${icon}${item.label} <em>Soon</em></span>`;
  const active = item.page === activePage ? " active" : "";
  return `<a href="${item.href}" class="menu-item${active}">${icon}${item.label}</a>`;
}

function drawSidebar(options) {
  document.getElementById("sidebar").innerHTML = `
    <div class="side-top">
      <a href="../landing/index.html" class="logo">Garments<span>OMS</span></a>
      <button type="button" id="bellBtn"></button>
    </div>
    <p class="portal-label">${options.label}</p>
    <nav class="menu">${options.menu.map((item) => menuItemHtml(item, options.page)).join("")}</nav>
    <div class="user-card">
      <span class="avatar" id="avatar"></span>
      <div class="user-text">
        <strong id="userName"></strong>
        <small id="userRole"></small>
        <a class="user-link" href="../auth/change-password.html">My account</a>
      </div>
      <button type="button" class="logout-btn" id="logoutBtn" title="Log out" aria-label="Log out">
        <svg viewBox="0 0 24 24"><path d="M15 4h4v16h-4M10 8l-4 4 4 4M6 12h10"/></svg>
      </button>
    </div>`;
}

async function startPortal(options) {
  drawSidebar(options);
  const user = await requireLogin(options.roles);

  // textContent (not innerHTML) so a name can never inject HTML
  document.getElementById("userName").textContent = user.fullName;
  document.getElementById("userRole").textContent = user.role;
  const avatar = document.getElementById("avatar");
  if (user.photo && user.photo.startsWith("data:image/")) {
    avatar.innerHTML = `<img src="${user.photo}" alt="">`;   // the profile picture
  } else {
    avatar.textContent = user.fullName.split(" ").map((word) => word[0]).join("").slice(0, 2).toUpperCase();
  }

  document.querySelectorAll("#logoutBtn, [data-logout]").forEach((button) =>
    button.addEventListener("click", logout));

  // The notification bell (shared/notifications.js)
  if (typeof startBell === "function") startBell(document.getElementById("bellBtn"));

  document.body.classList.remove("checking");   // show the page
  return user;
}

// A person's or company's picture: their profile picture if they uploaded one, otherwise their initials.
// size: "" (52px), "big" (72px) or "mini" (44px). Used on the staff and admin pages.
function personAvatarHtml(name, photo, size = "") {
  const text = String(name || "").trim();
  const letters = text.split(/\s+/).map((word) => word[0] || "").join("").slice(0, 2).toUpperCase()
    .replace(/[&<>"']/g, "");
  const picture = typeof photo === "string" && /^data:image\/(jpeg|png);base64,[A-Za-z0-9+/=]+$/.test(photo);
  return `<span class="buyer-avatar ${size}">${picture ? `<img src="${photo}" alt="">` : letters || "–"}</span>`;
}
