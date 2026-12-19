// =========================================================
// GarmentsOMS: Verify email page
// The register page sends people here with ?email=... in the address.
// They type the 6-digit code from the email:
//   POST /api/auth/verify-email   { email, code }
//   POST /api/auth/resend-code    { email }       ("Send again")
// (backend/auth/AuthController.cpp)
// =========================================================

const API_BASE = location.port === "8080" ? "" : "http://127.0.0.1:8080";

const email = new URLSearchParams(location.search).get("email") || "";

const form = document.getElementById("verifyForm");
const verifyBtn = document.getElementById("verifyBtn");
const verifyLabel = document.getElementById("verifyLabel");
const resendBtn = document.getElementById("resendBtn");
const formMessage = document.getElementById("formMessage");

if (email) document.getElementById("emailText").textContent = email;

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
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

// The 6 code boxes (code-boxes.js). All 6 typed? Verify straight away.
const code = setupCodeBoxes(() => form.requestSubmit());

// ---------- Verify ----------
form.addEventListener("submit", async (event) => {
  event.preventDefault();
  if (!/^\d{6}$/.test(code.value())) {
    code.showError("Enter the 6-digit code from the email.");
    return;
  }

  verifyBtn.disabled = true;
  verifyLabel.textContent = "Checking…";

  try {
    const result = await post("/api/auth/verify-email", { email, code: code.value() });

    if (result.ok) {
      showMessage("success", result.message + " Taking you to the login page…");
      verifyLabel.textContent = "Verified";
      setTimeout(() => location.assign(API_BASE + "/auth/login.html"), 1500);
      return;
    }
    code.showError(result.message);
    showMessage("fail", result.message);
    code.clear();
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }

  verifyBtn.disabled = false;
  verifyLabel.textContent = "Verify Email";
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
    const result = await post("/api/auth/resend-code", { email });
    showMessage(result.ok ? "success" : "fail", result.message);
    if (result.ok) {
      code.clear();
      waitBeforeResend(60);
    }
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }
});

// The first code was just sent, so start with the wait
waitBeforeResend(60);
