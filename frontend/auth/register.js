// =========================================================
// GarmentsOMS: Register page (3 steps)
// Checks each step in the browser, then sends the form to the
// back end: POST /api/auth/register (backend/auth/AuthController.cpp).
// =========================================================

const form = document.getElementById("registerForm");
const panels = [...document.querySelectorAll(".panel")];
const stepItems = [...document.querySelectorAll(".step")];
const backBtn = document.getElementById("backBtn");
const nextBtn = document.getElementById("nextBtn");
const staffRoles = document.getElementById("staffRoles");
const nextLabel = document.getElementById("nextLabel");
const progressFill = document.getElementById("progressFill");
const formMessage = document.getElementById("formMessage");
const summary = document.getElementById("summary");

// Where the back end runs. If this page was opened some other way
// (double-click, VS Code Live Server, XAMPP), still send the form there.
const API_BASE = location.port === "8080" ? "" : "http://127.0.0.1:8080";

let current = 0;

// ---- Rules: return an error message, or "" when the value is fine ----
const rules = {
  firstName: (v) => (v.trim() ? "" : "Please enter your first name."),
  lastName: (v) => (v.trim() ? "" : "Please enter your last name."),
  phone: (v) => {
    if (!v.trim()) return "Please enter your phone number.";
    if (!/^01[3-9]\d{8}$/.test(v)) return "Use 11 digits, e.g. 017XXXXXXXX.";
    return "";
  },
  address: (v) => (v.trim().length >= 5 ? "" : "Please enter your full address."),
  username: (v) => {
    if (!v.trim()) return "Please choose a username.";
    if (!/^[A-Za-z0-9_]{3,20}$/.test(v)) return "3–20 letters, numbers or _ (no spaces).";
    return "";
  },
  email: (v) => {
    if (!v.trim()) return "Please enter your email.";
    if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(v)) return "Please enter a valid email.";
    return "";
  },
  role: (v) => (v ? "" : "Please choose how you will use GarmentsOMS."),
  staffRole: (v) => (v || valueOf("role") !== "staff" ? "" : "Please choose your team role."),
  password: (v) => (v.length >= 6 ? "" : "Password must be at least 6 characters."),
  confirmPassword: (v) => {
    if (!v) return "Please confirm your password.";
    if (v !== form.password.value) return "Passwords do not match.";
    return "";
  },
};

// Which fields belong to which step
const stepFields = [
  ["firstName", "lastName", "phone", "address"],
  ["username", "email", "role", "staffRole"],
  ["password", "confirmPassword"],
];

// Radio groups (role, staffRole) need the checked one; other fields just their value
function valueOf(name) {
  if (name === "role" || name === "staffRole") {
    return form.querySelector(`input[name="${name}"]:checked`)?.value || "";
  }
  return form.elements[name].value;
}

// The role the server expects: factory staff send their team role instead of "staff"
function roleForServer() {
  const role = valueOf("role");
  return role === "staff" ? valueOf("staffRole") : role;
}

const ROLE_LABELS = {
  customer: "Customer", buyer: "Buyer", merchandiser: "Merchandiser",
  store_officer: "Store Officer", qc_inspector: "QC Inspector", production_manager: "Production Manager",
};

function fieldBox(name) {
  if (name === "role") return form.querySelector(".role-grid").closest(".field");
  if (name === "staffRole") return staffRoles;
  const el = form.elements[name];
  return el.closest(".field");
}

// Show or clear one field's error. Returns true when valid.
function checkField(name) {
  const message = rules[name](valueOf(name));
  const box = fieldBox(name);
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
  return message === "";
}

function checkStep(index) {
  return stepFields[index].map(checkField).every(Boolean);
}

// ---- Move between steps ----
function showStep(index, goingBack = false) {
  panels[current].classList.remove("active", "back");
  current = index;
  const panel = panels[current];
  panel.classList.toggle("back", goingBack);
  panel.classList.add("active");

  stepItems.forEach((item, i) => {
    item.classList.toggle("current", i === current);
    item.classList.toggle("done", i < current);
  });

  progressFill.style.width = ((current + 1) / panels.length) * 100 + "%";
  backBtn.hidden = current === 0;
  nextLabel.textContent = current === panels.length - 1 ? "Create Account" : "Continue";
  formMessage.textContent = "";

  if (current === panels.length - 1) buildSummary();
  panel.querySelector("input, textarea")?.focus({ preventScroll: true });
}

function buildSummary() {
  const role = ROLE_LABELS[roleForServer()];
  summary.innerHTML =
    `<span><b>${escapeHtml(form.firstName.value)} ${escapeHtml(form.lastName.value)}</b></span>` +
    `<span>@${escapeHtml(form.username.value)}</span>` +
    `<span>${escapeHtml(form.email.value)}</span>` +
    `<span>+88 ${escapeHtml(form.phone.value)}</span>` +
    (role ? `<span>${role}</span>` : "");
}

function escapeHtml(text) {
  const div = document.createElement("div");
  div.textContent = text;
  return div.innerHTML;
}

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  if (!checkStep(current)) {
    showMessage("fail", "Please fix the highlighted fields.");
    return;
  }
  if (current < panels.length - 1) {
    showStep(current + 1);
    return;
  }
  await sendToServer();
});

// Sends the form to the back end and shows its answer
async function sendToServer() {
  const data = {
    firstName: form.firstName.value,
    lastName: form.lastName.value,
    username: form.username.value,
    email: form.email.value,
    phone: form.phone.value,
    address: form.address.value,
    password: form.password.value,
    role: roleForServer(),
  };

  nextBtn.disabled = true;
  nextLabel.textContent = "Creating account…";

  try {
    const response = await fetch(API_BASE + "/api/auth/register", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(data),
    });
    const result = await response.json();

    if (result.ok) {
      // Next step: type the 6-digit code from the email (go there straight away)
      location.assign(API_BASE + "/auth/verify.html?email=" + encodeURIComponent(result.email));
      return;   // keep the button disabled so the account is not created twice
    }

    // The server found a problem with one field: show it on that field's step
    if (result.field && rules[result.field]) {
      const step = stepFields.findIndex((fields) => fields.includes(result.field));
      if (step !== -1 && step !== current) showStep(step, true);
      const box = fieldBox(result.field);
      box.querySelector(".error").textContent = result.message;
      box.classList.add("invalid");
    }
    showMessage("fail", result.message);
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }

  nextBtn.disabled = false;
  nextLabel.textContent = current === panels.length - 1 ? "Create Account" : "Continue";
}

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

backBtn.addEventListener("click", () => showStep(current - 1, true));

// Clicking a finished step in the side panel jumps back to it
stepItems.forEach((item, i) => {
  item.addEventListener("click", () => {
    if (i < current) showStep(i, true);
  });
});

// ---- Live re-checking while the user fixes a field ----
Object.keys(rules).forEach((name) => {
  if (name === "role" || name === "staffRole") return;
  const input = form.elements[name];
  input.addEventListener("blur", () => { if (input.value) checkField(name); });
  input.addEventListener("input", () => {
    if (fieldBox(name).classList.contains("invalid")) checkField(name);
    if (name === "password" && form.confirmPassword.value) checkField("confirmPassword");
  });
});
// Choosing "Factory Staff" opens the team role sub-section
form.querySelectorAll('input[name="role"]').forEach((radio) =>
  radio.addEventListener("change", () => {
    checkField("role");
    staffRoles.hidden = valueOf("role") !== "staff";
  })
);
form.querySelectorAll('input[name="staffRole"]').forEach((radio) =>
  radio.addEventListener("change", () => checkField("staffRole"))
);

// Phone: digits only
form.phone.addEventListener("input", () => {
  form.phone.value = form.phone.value.replace(/\D/g, "");
});

// ---- Password strength meter ----
const strength = document.getElementById("strength");
const strengthLabel = document.getElementById("strengthLabel");
form.password.addEventListener("input", () => {
  const v = form.password.value;
  let score = 0;
  if (v.length >= 6) score++;
  if (v.length >= 10) score++;
  if (/[A-Z]/.test(v) && /[a-z]/.test(v)) score++;
  if (/\d/.test(v) && /[^A-Za-z0-9]/.test(v)) score++;
  if (v.length < 6) score = v ? 1 : 0;
  strength.dataset.level = score;
  strengthLabel.textContent = ["Use letters, numbers and a symbol", "Weak", "Fair", "Good", "Strong"][score];
});

// ---- Password show / hide ----
document.querySelectorAll(".toggle-pass").forEach((button) => {
  button.addEventListener("click", () => {
    const input = document.getElementById(button.dataset.target);
    const show = input.type === "password";
    input.type = show ? "text" : "password";
    button.textContent = show ? "Hide" : "Show";
  });
});
