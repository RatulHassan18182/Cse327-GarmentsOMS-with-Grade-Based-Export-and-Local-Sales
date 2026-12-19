// =========================================================
// GarmentsOMS: My Company page (Buyer)
//   GET /api/buyer/profile   -> fill the form
//   PUT /api/buyer/profile   -> save it
//   POST /api/auth/photo     -> the profile picture (backend/auth/AuthController.cpp)
// (backend/buyer/BuyerController.cpp)
// =========================================================

const form = document.getElementById("companyForm");
const saveBtn = document.getElementById("saveBtn");
const saveLabel = document.getElementById("saveLabel");
const formMessage = document.getElementById("formMessage");

const FIELDS = ["companyName", "country", "email", "phone", "address"];

// Same rules as the server (backend/buyer/BuyerService.cpp)
const rules = {
  companyName: (v) => (v.trim().length >= 2 ? "" : "Please enter your company name."),
  country: () => "",
  email: (v) => (!v.trim() || /^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(v.trim()) ? "" : "Please enter a valid email."),
  phone: (v) => (!v.trim() || /^[0-9+()\- ]{6,30}$/.test(v.trim()) ? "" : "Use digits only, e.g. +44 20 7946 0958."),
  address: () => "",
};

// What the side card counts as "complete"
const CHECKS = [
  { field: "companyName", label: "Company name" },
  { field: "country", label: "Country" },
  { field: "email", label: "Company email" },
  { field: "phone", label: "Phone" },
  { field: "address", label: "Address" },
];

function showMessage(type, text) {
  formMessage.className = "form-message " + type;
  formMessage.textContent = text;
}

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

// Updates the side card from what is typed in the form
function updateSideCard() {
  const value = (name) => form.elements[name].value.trim();
  const name = value("companyName");

  document.getElementById("companyTitle").textContent = name || "Your company";
  document.getElementById("companySub").textContent =
    value("country") || "Add your country";
  if (picker) picker.setName(name);

  const done = CHECKS.filter((check) => value(check.field) !== "").length + (hasPhoto() ? 1 : 0);
  const percent = Math.round((done / (CHECKS.length + 1)) * 100);
  document.getElementById("progressText").textContent = percent + "%";
  document.getElementById("progressBar").style.width = percent + "%";

  const list = document.getElementById("checklist");
  list.innerHTML = "";
  CHECKS.forEach((check) => {
    const item = document.createElement("li");
    item.textContent = check.label;
    if (value(check.field)) item.classList.add("done");
    list.appendChild(item);
  });
  const photoItem = document.createElement("li");
  photoItem.textContent = "Profile picture";
  if (hasPhoto()) photoItem.classList.add("done");
  list.appendChild(photoItem);
}

// ---------- Profile picture (shared/photo-picker.js) ----------
let picker = null;
const hasPhoto = () => (picker ? picker.hasPhoto() : false);

FIELDS.forEach((name) => {
  form.elements[name].addEventListener("input", () => {
    if (form.elements[name].closest(".field").classList.contains("invalid")) checkField(name);
    showMessage("", "");
    updateSideCard();
  });
});

// ---------- Save ----------
form.addEventListener("submit", async (event) => {
  event.preventDefault();
  const valid = FIELDS.map(checkField).every(Boolean);
  if (!valid) return;

  const data = {};
  FIELDS.forEach((name) => (data[name] = form.elements[name].value));

  saveBtn.disabled = true;
  saveLabel.textContent = "Saving…";

  try {
    const response = await fetch("/api/buyer/profile", {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(data),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();

    if (result.ok) {
      showMessage("success", result.message);
    } else {
      if (result.field) showFieldError(result.field, result.message);
      showMessage("fail", result.message);
    }
  } catch (error) {
    showMessage("fail", "Can't reach the server. Please try again.");
  }

  saveBtn.disabled = false;
  saveLabel.textContent = "Save Changes";
});

// ---------- Start ----------
async function startPage() {
  const user = await startBuyerPage("company");

  try {
    const response = await fetch("/api/buyer/profile");
    const result = await response.json();
    if (!result.ok) throw new Error(result.message);
    FIELDS.forEach((name) => (form.elements[name].value = result.profile[name]));
  } catch (error) {
    showMessage("fail", "Could not load your company details. Please refresh the page.");
  }
  picker = startPhotoPicker({
    avatar: document.getElementById("companyInitials"), pickBtn: document.getElementById("photoPick"),
    removeBtn: document.getElementById("photoRemove"), message: document.getElementById("photoMessage"),
    fileInput: document.getElementById("photoFile"), photo: user.photo, name: form.elements.companyName.value.trim(),
    sidebarName: user.fullName, onChange: updateSideCard,
  });
  updateSideCard();
}

startPage();
