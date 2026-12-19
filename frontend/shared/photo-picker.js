// =========================================================
// GarmentsOMS: the profile picture picker (any logged-in user)
//   POST /api/auth/photo   { photo }   a JPEG data URL, or "" to remove it
//
//   startPhotoPicker({ avatar, pickBtn, removeBtn, message, fileInput, photo, name, onChange })
// avatar     the element that shows the picture (or the initials when there is none)
// onChange   called with the new photo ("" = removed) after the server saved it
// Used by the account page (auth/change-password.html) and the buyer's company page.
// =========================================================

const PHOTO_SIDE = 320;   // pictures are cut to a square and shrunk to this many pixels

function startPhotoPicker(options) {
  let photo = options.photo || "";
  let name = options.name || "";

  function initialsOf(text) {
    return text.trim() ? text.trim().split(/\s+/).map((word) => word[0]).join("").slice(0, 2).toUpperCase() : "–";
  }

  function draw() {
    options.avatar.innerHTML = "";
    if (photo) {
      const image = document.createElement("img");
      image.src = photo;
      image.alt = "Profile picture";
      options.avatar.appendChild(image);
    } else {
      options.avatar.textContent = initialsOf(name);
    }
    options.pickBtn.textContent = photo ? "Change picture" : "Add picture";
    options.removeBtn.hidden = !photo;
  }

  function say(type, text) {
    options.message.className = (options.message.className.split(" ")[0] || "photo-message") + " " + type;
    options.message.textContent = text;
  }

  // The side menu avatar shows the same picture
  function drawSidebar() {
    const side = document.getElementById("avatar");
    if (!side) return;
    if (photo) side.innerHTML = `<img src="${photo}" alt="">`;
    else side.textContent = initialsOf(options.sidebarName || name);
  }

  async function save(newPhoto) {
    say("", "Saving…");
    try {
      const response = await fetch("/api/auth/photo", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ photo: newPhoto }),
      });
      if (response.status === 401) return location.replace("/auth/login.html");
      const result = await response.json();
      if (!result.ok) return say("fail", result.message);
      photo = newPhoto;
      say("success", result.message);
      draw();
      drawSidebar();
      if (options.onChange) options.onChange(photo);
    } catch (error) {
      say("fail", "Can't reach the server. Please try again.");
    }
  }

  options.pickBtn.addEventListener("click", () => options.fileInput.click());
  options.removeBtn.addEventListener("click", () => save(""));
  options.fileInput.addEventListener("change", () => {
    const file = options.fileInput.files[0];
    options.fileInput.value = "";
    if (!file) return;
    if (!/^image\/(png|jpeg|webp)$/.test(file.type)) return say("fail", "Please choose a JPG or PNG picture.");
    if (file.size > 10 * 1024 * 1024) return say("fail", "That picture is bigger than 10 MB.");

    // Cut the middle square out of the picture, shrink it and save it as a JPEG
    const image = new Image();
    image.onload = () => {
      const side = Math.min(image.width, image.height);
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = Math.min(PHOTO_SIDE, side);
      canvas.getContext("2d").drawImage(image, (image.width - side) / 2, (image.height - side) / 2, side, side,
                                        0, 0, canvas.width, canvas.height);
      URL.revokeObjectURL(image.src);
      save(canvas.toDataURL("image/jpeg", 0.85));
    };
    image.onerror = () => say("fail", "That picture could not be opened.");
    image.src = URL.createObjectURL(file);
  });

  draw();
  return {
    hasPhoto: () => photo !== "",
    setName: (text) => { name = text; draw(); },   // the initials follow a name that is being typed
  };
}
