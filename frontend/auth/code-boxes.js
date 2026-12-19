// =========================================================
// GarmentsOMS: the 6 boxes for typing an email code.
// Used by verify.html and reset-password.html.
//
//   const code = setupCodeBoxes(onFilled);
//   code.value()            -> "123456"
//   code.clear()            -> empty all boxes
//   code.showError("...")   -> red boxes + message ("" hides it)
//
// onFilled() is called when all 6 digits are typed.
// =========================================================

function setupCodeBoxes(onFilled) {
  const boxes = [...document.querySelectorAll(".code-box")];
  const field = boxes[0].closest(".field");

  function value() {
    return boxes.map((box) => box.value).join("");
  }

  function clear() {
    boxes.forEach((box) => { box.value = ""; box.classList.remove("filled"); });
    boxes[0].focus();
  }

  function showError(message) {
    field.querySelector(".error").textContent = message;
    field.classList.toggle("invalid", message !== "");
  }

  // Puts digits into the boxes, starting at box number "start"
  function fillFrom(start, digits) {
    digits.split("").forEach((digit, i) => {
      const box = boxes[start + i];
      if (box) { box.value = digit; box.classList.add("filled"); }
    });
    boxes[Math.min(start + digits.length, boxes.length - 1)].focus();
    showError("");
    if (value().length === 6) onFilled();
  }

  boxes.forEach((box, index) => {
    // Typing (or the phone's auto-fill) puts digits in and moves to the next box
    box.addEventListener("input", () => {
      const digits = box.value.replace(/\D/g, "");
      box.value = "";
      box.classList.remove("filled");
      if (digits) fillFrom(index, digits.slice(0, boxes.length - index));
    });

    // Backspace on an empty box goes back one box; arrow keys move left/right
    box.addEventListener("keydown", (event) => {
      if (event.key === "Backspace" && !box.value && index > 0) {
        boxes[index - 1].value = "";
        boxes[index - 1].classList.remove("filled");
        boxes[index - 1].focus();
      }
      if (event.key === "ArrowLeft" && index > 0) boxes[index - 1].focus();
      if (event.key === "ArrowRight" && index < boxes.length - 1) boxes[index + 1].focus();
    });

    // Pasting "123456" fills all the boxes at once
    box.addEventListener("paste", (event) => {
      event.preventDefault();
      const digits = event.clipboardData.getData("text").replace(/\D/g, "").slice(0, 6);
      if (digits) fillFrom(0, digits);
    });

    box.addEventListener("focus", () => box.select());
  });

  boxes[0].focus();
  return { value, clear, showError };
}
