// =========================================================
// GarmentsOMS: Reset password page
// forgot-password.html sends people here with ?email=... in the address.
// They type the 6-digit code from the email and a new password:
//   POST /api/auth/reset-password    { email, code, password }
//   POST /api/auth/forgot-password   { email }      ("Send again")
// =========================================================

const API_BASE = location.port === "8080" ? "" : "http://127.0.0.1:8080";

const email = new URLSearchParams(location.search).get("email") || "";

const form = document.getElementById("resetForm");
const passwordInput = document.getElementById("password");
const confirmInput = document.getElementById("confirmPassword");
const resetBtn = document.getElementById("resetBtn");
const resetLabel = document.getElementById("resetLabel");
const resendBtn = document.getElementById("resendBtn");
const formMessage = document.getElementById("formMessage");

if (email) document.getElementById("emailText").textContent = email;

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

function showFieldError(input, message) {
  const box = input.closest(".field");
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
}

// Sends JSON to the server and returns its JSON answer
async function post(path, data) {
  const response = await fetch(API_BASE + path, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(data),
  });
  return response.json();
}

// The 6 code boxes (code-boxes.js). All 6 typed? Move on to the password.
const code = setupCodeBoxes(() => passwordInput.focus());

passwordInput.addEventListener("input", () => showFieldError(passwordInput, ""));
confirmInput.addEventListener("input", () => showFieldError(confirmInput, ""));

// ---------- Change password ----------
form.addEventListener("submit", async (event) => {
  event.preventDefault();

  // Check the form before asking the server
  let ok = true;
  if (!/^\d{6}$/.test(code.value())) {
    code.showError("Enter the 6-digit code from the email.");
    ok = false;
  }
  if (passwordInput.value.length < 6) {
    showFieldError(passwordInput, "Password must be at least 6 characters.");
    ok = false;
  }
  if (confirmInput.value !== passwordInput.value) {
    showFieldError(confirmInput, "The passwords don't match.");
    ok = false;
  }
  if (!ok) return;

  resetBtn.disabled = true;
  resetLabel.textContent = "Saving…";

  try {
    const result = await post("/api/auth/reset-password", {
      email,
      code: code.value(),
      password: passwordInput.value,
    });

    if (result.ok) {
      showMessage("success", result.message + " Taking you to the login page…");
      resetLabel.textContent = "Password changed";
      setTimeout(() => location.assign(API_BASE + "/auth/login.html"), 1500);
      return;
    }

    if (result.field === "password") {
      showFieldError(passwordInput, result.message);
    } else {
      code.showError(result.message);
      code.clear();
    }
    showMessage("fail", result.message);
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }

  resetBtn.disabled = false;
  resetLabel.textContent = "Change Password";
});

// ---------- Send again (then wait 60 seconds) ----------
function waitBeforeResend(seconds) {
  resendBtn.disabled = true;
  const timer = setInterval(() => {
    resendBtn.textContent = "Send again (" + seconds + "s)";
    seconds--;
    if (seconds < 0) {
      clearInterval(timer);
      resendBtn.disabled = false;
      resendBtn.textContent = "Send again";
    }
  }, 1000);
}

resendBtn.addEventListener("click", async () => {
  try {
    const result = await post("/api/auth/forgot-password", { email });
    showMessage(result.ok ? "success" : "fail", result.message);
    if (result.ok) {
      code.clear();
      waitBeforeResend(60);
    }
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }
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

// The first code was just sent, so start with the wait
waitBeforeResend(60);
