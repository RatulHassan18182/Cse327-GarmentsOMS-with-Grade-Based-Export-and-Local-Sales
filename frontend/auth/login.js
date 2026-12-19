// =========================================================
// GarmentsOMS: Login page
// Sends the form to the back end: POST /api/auth/login
// (backend/auth/AuthController.cpp). On success the server
// sets a session cookie, so this page must be opened through
// the server for the login to be remembered.
// =========================================================

// Opened some other way (double-click, Live Server, XAMPP)? Reload it from our server,
// otherwise the browser can't keep the login cookie.
if (location.port !== "8080") {
  location.replace("http://localhost:8080/auth/login.html");
}

// "?next=/shop/index.html#tshirts": go back there after logging in (only to shop pages,
// so a link can't send people somewhere else)
const nextPage = (() => {
  const next = new URLSearchParams(location.search).get("next") || "";
  return next.startsWith("/shop/") && !next.includes("//") ? next : "";
})();

// Already logged in (and your role has its own pages)? Skip the form.
currentUser().then((user) => {
  if (user && nextPage) location.replace(nextPage);
  else if (user && homePageFor(user.role) !== "/landing/index.html") location.replace(homePageFor(user.role));
});

const form = document.getElementById("loginForm");
const loginBtn = document.getElementById("loginBtn");
const loginLabel = document.getElementById("loginLabel");
const formMessage = document.getElementById("formMessage");

const rules = {
  usernameOrEmail: (v) => (v.trim() ? "" : "Please enter your username or email."),
  password: (v) => (v ? "" : "Please enter your password."),
};

function showFieldError(name, message) {
  const box = form.elements[name].closest(".field");
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
}

function checkField(name) {
  const message = rules[name](form.elements[name].value);
  showFieldError(name, message);
  return message === "";
}

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

// Re-check a field while the user fixes it
Object.keys(rules).forEach((name) => {
  form.elements[name].addEventListener("input", () => {
    if (form.elements[name].closest(".field").classList.contains("invalid")) checkField(name);
  });
});

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  const valid = Object.keys(rules).map(checkField).every(Boolean);
  if (!valid) return;

  loginBtn.disabled = true;
  loginLabel.textContent = "Logging in…";

  try {
    const response = await fetch("/api/auth/login", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        usernameOrEmail: form.usernameOrEmail.value,
        password: form.password.value,
      }),
    });
    const result = await response.json();

    if (result.ok) {
      showMessage("success", result.message);
      loginLabel.textContent = "Logged in";
      // Back to the shop page they came from, or each role's own first page (shared/session.js)
      location.assign(nextPage || homePageFor(result.user.role));
      return;
    }

    if (result.field) showFieldError(result.field, result.message);
    showMessage("fail", result.message);
    form.password.value = "";
    form.password.focus();
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }

  loginBtn.disabled = false;
  loginLabel.textContent = "Log In";
});

// Password show / hide
document.querySelectorAll(".toggle-pass").forEach((button) => {
  button.addEventListener("click", () => {
    const input = document.getElementById(button.dataset.target);
    const show = input.type === "password";
    input.type = show ? "text" : "password";
    button.textContent = show ? "Hide" : "Show";
  });
});
