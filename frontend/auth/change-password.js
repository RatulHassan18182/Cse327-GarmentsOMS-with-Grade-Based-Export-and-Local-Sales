// =========================================================
// GarmentsOMS: My account (any logged-in user): profile picture and password
//   POST /api/auth/photo             { photo }   (shared/photo-picker.js)
//   POST /api/auth/shop-emails       { on }      "Email me about new surplus products"
//   POST /api/auth/change-password   { currentPassword, newPassword }
// Opened from the side menu of every portal ("My account") and the shop's account menu.
// =========================================================

const form = document.getElementById("changeForm");
const inputs = {
  currentPassword: document.getElementById("currentPassword"),
  newPassword: document.getElementById("newPassword"),
  confirmPassword: document.getElementById("confirmPassword"),
};
const formMessage = document.getElementById("formMessage");
const saveBtn = document.getElementById("saveBtn");

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

function showFieldError(input, message) {
  const box = input.closest(".field");
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
}

Object.values(inputs).forEach((input) => input.addEventListener("input", () => showFieldError(input, "")));

// Show / hide a password
document.querySelectorAll(".toggle-pass").forEach((button) => {
  button.addEventListener("click", () => {
    const input = document.getElementById(button.dataset.target);
    const hidden = input.type === "password";
    input.type = hidden ? "text" : "password";
    button.textContent = hidden ? "Hide" : "Show";
  });
});

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  showMessage("", "");
  let ok = true;
  if (!inputs.currentPassword.value) { showFieldError(inputs.currentPassword, "Enter your current password."); ok = false; }
  if (inputs.newPassword.value.length < 6) { showFieldError(inputs.newPassword, "Password must be at least 6 characters."); ok = false; }
  else if (inputs.newPassword.value === inputs.currentPassword.value) { showFieldError(inputs.newPassword, "Choose a password different from the current one."); ok = false; }
  if (inputs.confirmPassword.value !== inputs.newPassword.value) { showFieldError(inputs.confirmPassword, "The two passwords are not the same."); ok = false; }
  if (!ok) return;

  saveBtn.disabled = true;
  try {
    const response = await fetch("/api/auth/change-password", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ currentPassword: inputs.currentPassword.value, newPassword: inputs.newPassword.value }),
    });
    const result = await response.json();
    if (result.ok) {
      form.reset();
      showMessage("success", result.message);
    } else if (result.field && inputs[result.field]) {
      showFieldError(inputs[result.field], result.message);
    } else {
      showMessage("fail", result.message);
      if (response.status === 401 && !result.field) setTimeout(() => location.assign("/auth/login.html"), 1200);
    }
  } catch (error) {
    showMessage("fail", "Can't reach the server. Please try again.");
  } finally {
    saveBtn.disabled = false;
  }
});

// Surplus-shop emails: saved as soon as the box is clicked
const shopEmails = document.getElementById("shopEmails");
const shopEmailsMessage = document.getElementById("shopEmailsMessage");

shopEmails.addEventListener("change", async () => {
  const on = shopEmails.checked;
  shopEmails.disabled = true;
  shopEmailsMessage.className = "photo-message toggle-message";
  shopEmailsMessage.textContent = "Saving...";
  try {
    const response = await fetch("/api/auth/shop-emails", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ on }),
    });
    const result = await response.json();
    if (!result.ok) shopEmails.checked = !on;
    shopEmailsMessage.className = "photo-message toggle-message " + (result.ok ? "success" : "fail");
    shopEmailsMessage.textContent = result.message;
  } catch (error) {
    shopEmails.checked = !on;
    shopEmailsMessage.className = "photo-message toggle-message fail";
    shopEmailsMessage.textContent = "Can't reach the server. Please try again.";
  } finally {
    shopEmails.disabled = false;
  }
});

// Only for logged-in users; "Back" and "Cancel" return to their own pages
(async function start() {
  const user = await currentUser();
  if (!user) return location.replace("/auth/login.html?next=" + encodeURIComponent(location.pathname));
  document.getElementById("whoText").textContent = `${user.fullName} · ${user.role}`;
  shopEmails.checked = user.shopEmails !== false;
  startPhotoPicker({
    avatar: document.getElementById("accountAvatar"), pickBtn: document.getElementById("photoPick"),
    removeBtn: document.getElementById("photoRemove"), message: document.getElementById("photoMessage"),
    fileInput: document.getElementById("photoFile"), photo: user.photo, name: user.fullName,
  });
  const back = document.referrer && new URL(document.referrer).origin === location.origin &&
    !document.referrer.includes("/auth/") ? document.referrer : homePageFor(user.role);
  document.querySelectorAll(".back-link").forEach((link) => (link.href = back));
})();
