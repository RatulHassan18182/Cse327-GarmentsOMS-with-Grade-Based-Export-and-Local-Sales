// =========================================================
// GarmentsOMS: Forgot password page
// The user types their email; the server emails a 6-digit code:
//   POST /api/auth/forgot-password   { email }
// Then we go to reset-password.html to type the code and a new password.
// =========================================================

const API_BASE = location.port === "8080" ? "" : "http://127.0.0.1:8080";

const form = document.getElementById("forgotForm");
const emailInput = document.getElementById("email");
const sendBtn = document.getElementById("sendBtn");
const sendLabel = document.getElementById("sendLabel");
const formMessage = document.getElementById("formMessage");

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

function showEmailError(message) {
  const box = emailInput.closest(".field");
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
}

emailInput.addEventListener("input", () => showEmailError(""));

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  const email = emailInput.value.trim();
  if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(email)) {
    showEmailError("Please enter a valid email.");
    return;
  }

  sendBtn.disabled = true;
  sendLabel.textContent = "Sending…";

  try {
    const response = await fetch(API_BASE + "/api/auth/forgot-password", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ email }),
    });
    const result = await response.json();

    if (result.ok) {
      // Next step: type the code and the new password
      location.assign(API_BASE + "/auth/reset-password.html?email=" + encodeURIComponent(email));
      return;
    }
    showEmailError(result.message);
    showMessage("fail", result.message);
  } catch (error) {
    showMessage("fail", "Can't reach the server. Start the back end: in the backend folder run ./build/garmentoms");
  }

  sendBtn.disabled = false;
  sendLabel.textContent = "Send Code";
});
