// =========================================================
// GarmentsOMS: who is logged in (used by every logged-in page)
//
//   const user = await requireLogin(["Buyer"]);  // or go to the login page
//   logout();                                    // log out, go to login
//   homePageFor("Buyer")                         // where a role lands after login
//
// The login cookie is HttpOnly, so this page can't read it.
// We ask the server instead: GET /api/auth/me
// =========================================================

// The first page each role sees after logging in.
// Roles without their own pages yet go to the home page.
function homePageFor(role) {
  const pages = {
    Buyer: "/buyer/dashboard.html",
    Merchandiser: "/merchandiser/dashboard.html",
    "QC Inspector": "/grading/dashboard.html",
    "Production Manager": "/production/dashboard.html",
    "Store Officer": "/store/dashboard.html",
    Customer: "/shop/index.html",
    Admin: "/admin/overview.html",
  };
  return pages[role] || "/landing/index.html";
}

// Returns the logged-in user, or null if nobody is logged in.
async function currentUser() {
  try {
    const response = await fetch("/api/auth/me");
    const result = await response.json();
    return result.ok ? result.user : null;
  } catch (error) {
    return null;
  }
}

// Use at the top of a page that needs a login.
// Wrong role? Send them to their own home page.
async function requireLogin(allowedRoles) {
  const user = await currentUser();
  if (!user) {
    location.replace("/auth/login.html");
    return new Promise(() => {});   // stop here while the page changes
  }
  if (allowedRoles && !allowedRoles.includes(user.role)) {
    location.replace(homePageFor(user.role));
    return new Promise(() => {});
  }
  return user;
}

async function logout() {
  try {
    await fetch("/api/auth/logout", { method: "POST" });
  } finally {
    location.replace("/auth/login.html");
  }
}

// ---------- Email and phone links ----------
// Every email link (mailto:) is turned into a link to a new Gmail message that opens in a new Chrome tab,
// so it never tries the computer's mail app. Phone links (tel:) are left as they are: they open the
// phone / calling app.
function gmailComposeUrl(email, subject = "") {
  return "https://mail.google.com/mail/?view=cm&fs=1&to=" + encodeURIComponent(email) +
    (subject ? "&su=" + encodeURIComponent(subject) : "");
}

// "+49 40 555 0182" -> "tel:+49405550182"
function telHref(phone) {
  return "tel:" + String(phone || "").replace(/[^\d+]/g, "");
}

function useGmailLinks(root) {
  if (!root.querySelectorAll) return;
  const links = [...root.querySelectorAll('a[href^="mailto:"]')];
  if (root.matches && root.matches('a[href^="mailto:"]')) links.push(root);
  links.forEach((link) => {
    const address = decodeURIComponent(link.getAttribute("href").slice(7).split("?")[0]);
    link.href = gmailComposeUrl(address);
    link.target = "_blank";
    link.rel = "noopener";
    link.title = "Write to " + address + " in Gmail";
  });
}

// The pages draw their content after loading, so watch for new links too
useGmailLinks(document);
new MutationObserver((changes) => changes.forEach((change) => change.addedNodes.forEach(useGmailLinks)))
  .observe(document.documentElement, { childList: true, subtree: true });
