// =========================================================
// GarmentsOMS: Landing page interactions
// =========================================================

// ---- Photos: show the real photo if it exists, otherwise keep the placeholder ----
function markPhoto(img) {
  if (img.naturalWidth > 0) {
    img.closest(".collection")?.classList.add("has-photo");
  } else {
    img.classList.add("missing");
  }
}

document.querySelectorAll("img.photo").forEach((img) => {
  if (img.complete) {
    markPhoto(img);
  } else {
    img.addEventListener("load", () => markPhoto(img));
    img.addEventListener("error", () => img.classList.add("missing"));
  }
});

// ---- Navigation ----
const nav = document.getElementById("nav");
const menuToggle = document.getElementById("menuToggle");
const navLinks = document.getElementById("navLinks");

menuToggle.addEventListener("click", () => {
  const isOpen = navLinks.classList.toggle("open");
  menuToggle.setAttribute("aria-expanded", isOpen);
});

navLinks.querySelectorAll("a").forEach((link) => {
  link.addEventListener("click", () => {
    navLinks.classList.remove("open");
    menuToggle.setAttribute("aria-expanded", false);
  });
});

function updateNav() {
  nav.classList.toggle("scrolled", window.scrollY > 30);
}
window.addEventListener("scroll", updateNav, { passive: true });
updateNav();

// ---- Fade sections in as they scroll into view ----
const revealObserver = new IntersectionObserver(
  (entries) => {
    entries.forEach((entry) => {
      if (entry.isIntersecting) {
        entry.target.classList.add("visible");
        revealObserver.unobserve(entry.target);
      }
    });
  },
  { threshold: 0.12, rootMargin: "0px 0px -40px 0px" }
);
document.querySelectorAll(".reveal").forEach((el) => revealObserver.observe(el));

// ---- Footer year ----
document.getElementById("year").textContent = new Date().getFullYear();
