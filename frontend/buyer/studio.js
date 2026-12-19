// =========================================================
// GarmentsOMS: Design Studio (Buyer), 4 steps
//   1. Garment
//   2. Fabric & colour
//   3. Printing         method, positions, a logo or text for each position, the full design file (optional)
//   4. Sizes & price    quantity per size, delivery date, price breakdown, Request Quote
// Prices are in taka (৳).
//
// Server calls (backend/buyer/BuyerController.cpp):
//   POST /api/buyer/price-estimate   the live price (worked out on the server)
//   POST /api/buyer/inquiries        "Request Quote"
//
// All choices live in one object, `design`. After every change we call
// render(), which redraws the page from it and asks for a new price.
// The design is also kept in the browser, so a refresh does not lose it.
// =========================================================

const DRAFT_KEY = "garmentoms-studio-draft-v3";
const LOGO_MAX_SIDE = 600;   // logos are shrunk to this many pixels

function newDesign() {
  return {
    garment: "tshirt",
    fabric: "cotton",
    colorName: COLORS[0].name,
    colorHex: COLORS[0].hex,
    printMethod: "screen_print",
    prints: [{ position: "front_center", kind: "logo", text: "", logo: "" }],
    sizes: {},              // e.g. { M: 100, L: 80 }  (pants: { "32": 60 })
    wantedDelivery: "",     // "YYYY-MM-DD", or "" for no date
    designFile: "",         // the buyer's own full design: PNG/JPEG/PDF data URL (optional)
    designFileName: "",
  };
}

function loadDraft() {
  try {
    const saved = JSON.parse(localStorage.getItem(DRAFT_KEY));
    if (!saved || !GARMENTS[saved.garment] || !Array.isArray(saved.prints)) return null;
    saved.prints.forEach((p) => { if (p.logo && !p.logo.startsWith("data:image/")) p.logo = ""; });
    if (!COLORS.some((c) => c.hex === saved.colorHex)) {   // a colour we no longer offer
      saved.colorName = COLORS[0].name;
      saved.colorHex = COLORS[0].hex;
    }
    return saved;
  } catch (error) {
    return null;
  }
}

function saveDraft() {
  try {
    localStorage.setItem(DRAFT_KEY, JSON.stringify(design));
  } catch (error) {
    // Browser storage full (a big design file or logos): keep the rest of the draft
    try {
      localStorage.setItem(DRAFT_KEY, JSON.stringify({ ...design, designFile: "", designFileName: "" }));
    } catch (stillFull) {
      // The page still works, it just isn't kept
    }
  }
}

let design = loadDraft() || newDesign();
let step = 1;
const LAST_STEP = 4;
const NEXT_LABELS = { 1: "Continue to fabric & colour", 2: "Continue to printing", 3: "Continue to sizes", 4: "Request Quote" };
let price = null;         // the last price from the server
const el = (id) => document.getElementById(id);
const totalPieces = () => sizesFor(design.garment).reduce((sum, size) => sum + (design.sizes[size] || 0), 0);

// ---------- Steps 1 and 2: garment, then fabric and colour ----------
function drawStep1() {
  el("garmentChoices").innerHTML = Object.entries(GARMENTS).map(([id, g]) => `
    <button type="button" class="garment-card ${id === design.garment ? "active" : ""}" data-garment="${id}">
      <img src="${g.photo}" alt="${g.label}" style="${photoFocus(id)}">
      <span class="garment-name"><strong>${g.label}</strong><small>${g.note}</small></span>
      <span class="check">✓</span>
    </button>`).join("");

  // One card per fabric: its texture, name, what it's like and its weight (the note ends in "· 180 GSM")
  el("fabricChoices").innerHTML = FABRICS.map((f) => {
    const [about, weight] = f.note.split(" · ");
    return `
    <button type="button" class="fabric ${f.id === design.fabric ? "active" : ""}" data-fabric="${f.id}">
      <span class="fabric-swatch fabric-${f.id}"></span>
      <strong>${f.label}</strong>
      <small>${about}</small>
      ${weight ? `<em class="fabric-weight">${weight}</em>` : ""}
    </button>`;
  }).join("");

  // Colours: a big round swatch with the name under it
  el("colorChoices").innerHTML = COLORS.map((c) => `
    <button type="button" class="swatch ${c.hex === design.colorHex ? "active" : ""}" data-color="${c.hex}" aria-label="${c.name}">
      <span class="swatch-dot" style="--c:${c.hex}"></span><span class="swatch-name">${c.name}</span>
    </button>`).join("");
  el("colorName").textContent = design.colorName;
}

el("garmentChoices").addEventListener("click", (event) => {
  const card = event.target.closest("[data-garment]");
  if (!card || card.dataset.garment === design.garment) return;
  const wasPant = GARMENTS[design.garment].isPant;
  design.garment = card.dataset.garment;

  // Switching between a top and a pant: positions and sizes are different
  if (wasPant !== Boolean(GARMENTS[design.garment].isPant)) {
    const allowed = positionsFor(design.garment).map((p) => p.id);
    design.prints = design.prints.filter((p) => allowed.includes(p.position));
    if (design.printMethod !== "none" && design.prints.length === 0) design.prints = [defaultPrint()];
    design.sizes = {};
    drawSizeInputs();
  }
  render();
});

// The first position of the garment, ready for a logo
function defaultPrint() {
  return { position: positionsFor(design.garment)[0].id, kind: "logo", text: "", logo: "" };
}
el("fabricChoices").addEventListener("click", (event) => {
  const row = event.target.closest("[data-fabric]");
  if (row) { design.fabric = row.dataset.fabric; render(); }
});
el("colorChoices").addEventListener("click", (event) => {
  const swatch = event.target.closest("[data-color]");
  if (!swatch) return;
  const color = COLORS.find((c) => c.hex === swatch.dataset.color);
  design.colorHex = color.hex;
  design.colorName = color.name;
  render();
});

// ---------- Step 3: printing ----------
function drawStep2() {
  el("methodChoices").innerHTML = PRINT_METHODS.map((m) => `
    <button type="button" class="method ${m.id === design.printMethod ? "active" : ""}" data-method="${m.id}">
      <span class="method-top"><strong>${m.label}</strong><em>${m.from}</em></span>
      <small>${m.about}</small>
    </button>`).join("");

  const noPrint = design.printMethod === "none";
  el("whereCard").classList.toggle("disabled", noPrint);
  el("printCard").classList.toggle("disabled", noPrint);

  el("positionChoices").innerHTML = positionsFor(design.garment).map((p) => {
    const on = !noPrint && design.prints.some((print) => print.position === p.id);   // nothing ticked when there is no print
    return `
    <button type="button" class="position ${on ? "active" : ""}" data-position="${p.id}" ${noPrint ? "disabled" : ""}>
      <span class="tick"></span>
      <span class="position-text"><strong>${p.label}</strong><small>${p.area}</small></span>
    </button>`;
  }).join("");

  // One row per chosen position: logo or text, and the upload / text box
  const rows = el("printRows");
  rows.innerHTML = "";
  if (noPrint) {
    rows.innerHTML = `<p class="empty-rows">No printing: the garment stays plain. You can go on to sizes.</p>`;
    return;
  }
  if (design.prints.length === 0) {
    rows.innerHTML = `<p class="empty-rows">Choose at least one place in part 2.</p>`;
    return;
  }
  design.prints.forEach((print) => {
    const row = document.createElement("div");
    row.className = "print-row";
    row.innerHTML = `
      <strong class="print-where">${labelOf(POSITIONS, print.position)}</strong>
      <span class="kind-switch">
        <button type="button" class="${print.kind === "logo" ? "active" : ""}" data-kind="logo">Logo</button>
        <button type="button" class="${print.kind === "text" ? "active" : ""}" data-kind="text">Text</button>
      </span>
      <span class="print-input"></span>`;
    const input = row.querySelector(".print-input");

    if (print.kind === "logo") {
      const button = document.createElement("button");
      button.type = "button";
      button.className = "upload" + (print.logo ? " done" : "");
      button.innerHTML = print.logo
        ? `<img src="${print.logo}" alt=""><span>Logo added · change</span>`
        : `<svg viewBox="0 0 24 24"><path d="M12 16V4M7 9l5-5 5 5M5 20h14"/></svg><span>Upload logo (PNG/JPG)</span>`;
      button.addEventListener("click", () => { uploadFor = print.position; el("logoFile").click(); });
      input.appendChild(button);
    } else {
      const text = document.createElement("input");
      text.type = "text";
      text.maxLength = 40;
      text.placeholder = "Text to print";
      text.value = print.text;
      text.addEventListener("input", () => { print.text = text.value; el("printError").textContent = ""; drawSummary(); saveDraft(); });
      input.appendChild(text);
    }

    row.querySelectorAll("[data-kind]").forEach((button) =>
      button.addEventListener("click", () => { print.kind = button.dataset.kind; render(); }));
    rows.appendChild(row);
  });
}

el("methodChoices").addEventListener("click", (event) => {
  const button = event.target.closest("[data-method]");
  if (!button) return;
  design.printMethod = button.dataset.method;
  if (design.printMethod !== "none" && design.prints.length === 0) design.prints = [defaultPrint()];
  el("printError").textContent = "";
  render();
});

// Positions switch on and off (more than one allowed)
el("positionChoices").addEventListener("click", (event) => {
  const button = event.target.closest("[data-position]");
  if (!button) return;
  const id = button.dataset.position;
  const existing = design.prints.find((p) => p.position === id);
  if (existing) {
    design.prints = design.prints.filter((p) => p !== existing);
  } else {
    // Keep the same order as the list of positions
    design.prints.push({ position: id, kind: "logo", text: "", logo: "" });
    design.prints.sort((a, b) =>
      POSITIONS.findIndex((p) => p.id === a.position) - POSITIONS.findIndex((p) => p.id === b.position));
  }
  el("printError").textContent = "";
  render();
});

// Uploading a logo for one position
let uploadFor = null;
el("logoFile").addEventListener("change", () => {
  const file = el("logoFile").files[0];
  el("logoFile").value = "";
  const print = design.prints.find((p) => p.position === uploadFor);
  if (!file || !print) return;
  if (!/^image\/(png|jpeg|webp)$/.test(file.type)) return (el("printError").textContent = "Please choose a PNG or JPG picture.");
  if (file.size > 5 * 1024 * 1024) return (el("printError").textContent = "That picture is bigger than 5 MB.");

  // Draw the picture on a canvas to shrink it and turn it into a PNG
  const image = new Image();
  image.onload = () => {
    const scale = Math.min(1, LOGO_MAX_SIDE / Math.max(image.width, image.height));
    const canvas = document.createElement("canvas");
    canvas.width = Math.round(image.width * scale);
    canvas.height = Math.round(image.height * scale);
    canvas.getContext("2d").drawImage(image, 0, 0, canvas.width, canvas.height);
    URL.revokeObjectURL(image.src);
    print.logo = canvas.toDataURL("image/png");
    el("printError").textContent = "";
    render();
  };
  image.onerror = () => (el("printError").textContent = "That picture could not be opened.");
  image.src = URL.createObjectURL(file);
});

// ---------- Step 3, part 4: the full design file (optional) ----------
const DESIGN_FILE_MAX = 5 * 1024 * 1024;   // 5 MB
const DESIGN_FILE_TYPES = ["image/png", "image/jpeg", "application/pdf"];

function drawDesignFile() {
  const box = el("designFileBox");
  if (!design.designFile) {
    box.innerHTML = `
      <button type="button" class="design-drop" id="designPick">
        <svg viewBox="0 0 24 24"><path d="M12 16V4M7 9l5-5 5 5M5 20h14"/></svg>
        <strong>Upload your design</strong><small>PNG, JPG or PDF · up to 5 MB</small>
      </button>`;
    return;
  }
  const isPdf = design.designFile.startsWith("data:application/pdf");
  box.innerHTML = `
    <div class="design-file">
      ${isPdf ? `<span class="design-thumb pdf">PDF</span>` : `<img class="design-thumb" src="${design.designFile}" alt="Your design">`}
      <span class="design-file-text"><strong></strong><small>${isPdf ? "PDF document" : "Picture"} · ${fileSize(design.designFile)}</small></span>
      <button type="button" class="file-btn" id="designPick">Change</button>
      <button type="button" class="file-btn danger" id="designRemove">Remove</button>
    </div>`;
  box.querySelector(".design-file-text strong").textContent = design.designFileName;   // file names are not trusted HTML
  el("designRemove").addEventListener("click", () => {
    design.designFile = "";
    design.designFileName = "";
    el("designFileError").textContent = "";
    render();
  });
}

// The size of the original file, worked out from the base64 text
function fileSize(dataUrl) {
  const bytes = Math.round((dataUrl.length - dataUrl.indexOf(",") - 1) * 0.75);
  return bytes >= 1024 * 1024 ? (bytes / 1024 / 1024).toFixed(1) + " MB" : Math.max(1, Math.round(bytes / 1024)) + " KB";
}

el("designFileBox").addEventListener("click", (event) => {
  if (event.target.closest("#designPick")) el("designFileInput").click();
});

el("designFileInput").addEventListener("change", () => {
  const file = el("designFileInput").files[0];
  el("designFileInput").value = "";
  if (!file) return;
  if (!DESIGN_FILE_TYPES.includes(file.type)) return (el("designFileError").textContent = "Please choose a PNG, JPG or PDF file.");
  if (file.size > DESIGN_FILE_MAX) return (el("designFileError").textContent = "That file is bigger than 5 MB.");
  const reader = new FileReader();
  reader.onload = () => {
    design.designFile = reader.result;
    design.designFileName = file.name;
    el("designFileError").textContent = "";
    render();
  };
  reader.onerror = () => (el("designFileError").textContent = "That file could not be opened.");
  reader.readAsDataURL(file);
});

// ---------- Step 4: sizes and price ----------
function drawSizeInputs() {
  el("wantedDelivery").value = design.wantedDelivery || "";
  // Built once; typing only updates the totals (so the cursor is not lost)
  el("sizeInputs").innerHTML = sizesFor(design.garment).map((size) => `
    <label class="size-box">
      <span>${size}${BIG_SIZES.includes(size) ? "<em>+fabric</em>" : ""}</span>
      <input type="number" min="0" step="1" inputmode="numeric" data-size="${size}" value="${design.sizes[size] || ""}" placeholder="0">
    </label>`).join("");
}

el("sizeInputs").addEventListener("input", (event) => {
  const size = event.target.dataset.size;
  if (!size) return;
  const count = Math.max(0, Math.floor(Number(event.target.value) || 0));
  if (count) design.sizes[size] = count; else delete design.sizes[size];
  el("sizeError").textContent = "";
  drawSizeTotal();
  drawSummary();
  saveDraft();
  askForPrice();
});

function drawSizeTotal() {
  const total = totalPieces();
  el("sizeTotal").textContent = total + " pcs";
  el("sizeNote").textContent = total >= MIN_ORDER ? "Minimum order reached" : `Minimum order: ${MIN_ORDER} pieces (${MIN_ORDER - total} more)`;
  el("sizeNote").classList.toggle("ok", total >= MIN_ORDER);
}

function drawPrice() {
  const lines = el("priceLines");
  if (!price) {
    lines.innerHTML = `<tr><td colspan="2" class="muted">Working out the price…</td></tr>`;
    el("unitPriceUSD").textContent = "–";
    el("totalPriceUSD").textContent = "–";
    el("currentExchangeRate").textContent = "–";
    return;
  }
  lines.innerHTML = "";
  price.lines.forEach((line) => {
    const row = document.createElement("tr");
    const label = document.createElement("td");
    label.textContent = line.label;
    const amount = document.createElement("td");
    amount.textContent = (line.amount < 0 ? "−" : "") + taka(Math.abs(line.amount));
    if (line.amount < 0) row.className = "saving";
    row.append(label, amount);
    lines.appendChild(row);
  });

  el("unitPrice").textContent = taka(price.unitPrice);
  el("totalLabel").textContent = price.quantity > 0 ? `Total for ${price.quantity} pcs` : "Total";
  el("totalPrice").textContent = price.quantity > 0 ? taka(price.total) : "add sizes";
  // dollar prices come from the server (Adapter: taka -> dollar)
  const dollars = (amount) => "$" + Number(amount).toLocaleString("en-US", { minimumFractionDigits: 2, maximumFractionDigits: 2 });
  el("unitPriceUSD").textContent = dollars(price.unitPriceUSD);
  el("totalPriceUSD").textContent = price.quantity > 0 ? dollars(price.totalUSD) : "add sizes";
  el("currentExchangeRate").textContent = Number(price.exchangeRate).toFixed(2);
}

// Ask the server for the price. Waits until typing stops for a moment,
// and ignores answers that arrive after a newer question was sent.
let priceTimer = null, priceAsked = 0;
function askForPrice() {
  clearTimeout(priceTimer);
  priceTimer = setTimeout(async () => {
    const ticket = ++priceAsked;
    // Logos are not needed for the price, so they are not sent
    const prints = design.printMethod === "none" ? [] : design.prints.map(({ position, kind }) => ({ position, kind }));
    try {
      const response = await fetch("/api/buyer/price-estimate", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ design: { ...design, prints, designFile: "", designFileName: "" } }),
      });
      if (response.status === 401) return location.replace("/auth/login.html");
      const result = await response.json();
      if (ticket !== priceAsked) return;
      price = result.ok ? result.price : null;
      if (!result.ok) el("sumTotal").textContent = result.message;
    } catch (error) {
      if (ticket === priceAsked) price = null;
    }
    drawPrice();
    drawSummary();
  }, 200);
}

// ---------- Summary (right side) ----------
function drawSummary() {
  const garment = GARMENTS[design.garment];
  el("sumPhoto").src = garment.photo;
  el("sumPhoto").alt = garment.label;
  el("sumPhoto").style.cssText = photoFocus(design.garment);   // keep the garment in view
  el("sumDot").style.background = design.colorHex;
  el("sumColor").textContent = design.colorName;
  el("sumGarment").textContent = garment.label;
  el("sumFabric").textContent = labelOf(FABRICS, design.fabric);
  el("sumPrint").textContent = design.printMethod === "none" || design.prints.length === 0
    ? "No print"
    : labelOf(PRINT_METHODS, design.printMethod) + " · " + design.prints.map((p) => labelOf(POSITIONS, p.position)).join(", ");
  el("sumDesignFile").textContent = design.designFile ? "Attached" : "None";
  const total = totalPieces();
  el("sumQuantity").textContent = total ? total + " pcs" : "not set yet";
  el("sumDelivery").textContent = design.wantedDelivery
    ? new Date(design.wantedDelivery + "T12:00").toLocaleDateString("en-GB", { day: "numeric", month: "short", year: "numeric" })
    : "no date";

  if (price) {
    el("sumUnit").textContent = taka(price.unitPrice) + " / pc";
    el("sumTotal").textContent = price.quantity > 0
      ? `${taka(price.total)} for ${price.quantity} pcs`
      : `for ${price.pricedFor} pcs (add sizes in step 4)`;
  } else {
    el("sumUnit").textContent = "–";
  }
}

// ---------- Moving between steps ----------
// Returns "" if the step is complete, otherwise what is missing
function stepProblem(number) {
  if (number === 3 && design.printMethod !== "none") {
    if (design.prints.length === 0) return "Choose at least one print position.";
    for (const print of design.prints) {
      const where = labelOf(POSITIONS, print.position);
      if (print.kind === "logo" && !print.logo) return `Upload a logo for ${where}.`;
      if (print.kind === "text" && !print.text.trim()) return `Type the text for ${where}.`;
    }
  }
  return "";
}

function goTo(number) {
  // Going forward: every step before must be complete
  for (let n = 1; n < number; n++) {
    const problem = stepProblem(n);
    if (problem) {
      step = n;
      render();
      el(n === 3 ? "printError" : "sizeError").textContent = problem;
      return;
    }
  }
  step = number;
  render();
  if (step === LAST_STEP) el("sizeInputs").querySelector("input").focus();
}

el("stepper").addEventListener("click", (event) => {
  const item = event.target.closest("[data-go]");
  if (item) goTo(Number(item.dataset.go));
});
el("backBtn").addEventListener("click", () => goTo(Math.max(1, step - 1)));
el("nextBtn").addEventListener("click", () => (step < LAST_STEP ? goTo(step + 1) : sendQuote()));

function drawSteps() {
  document.querySelectorAll(".step").forEach((panel) => (panel.hidden = Number(panel.dataset.step) !== step));
  document.querySelectorAll(".stepper-item").forEach((item) => {
    const n = Number(item.dataset.go);
    item.classList.toggle("active", n === step);
    item.classList.toggle("done", n < step);
  });
  el("nextLabel").textContent = NEXT_LABELS[step];
  el("backBtn").hidden = step === 1;
}

// ---------- Request Quote ----------
function showFieldError(id, message) {
  const box = el(id).closest(".field");
  box.querySelector(".error").textContent = message;
  box.classList.toggle("invalid", message !== "");
}

function showMessage(type, text) {
  el("formMessage").className = "form-message " + type;
  el("formMessage").textContent = text;
}

["styleName", "targetPrice"].forEach((id) =>
  el(id).addEventListener("input", () => showFieldError(id, "")));

// ---------- Wanted delivery date ----------
// "YYYY-MM-DD" for a day `days` from today
function dateFromToday(days) {
  const date = new Date();
  date.setDate(date.getDate() + days);
  return date.getFullYear() + "-" + String(date.getMonth() + 1).padStart(2, "0") + "-" + String(date.getDate()).padStart(2, "0");
}

el("wantedDelivery").min = dateFromToday(MIN_DELIVERY_DAYS);
el("wantedDelivery").max = dateFromToday(365);
el("wantedDelivery").addEventListener("change", () => {
  const value = el("wantedDelivery").value;
  showFieldError("wantedDelivery", "");
  if (value && value < el("wantedDelivery").min) {
    showFieldError("wantedDelivery", `At least ${MIN_DELIVERY_DAYS} days from today.`);
    return;
  }
  design.wantedDelivery = value;
  drawSummary();
  saveDraft();
  askForPrice();
});
el("quoteForm").addEventListener("submit", (event) => { event.preventDefault(); sendQuote(); });

async function sendQuote() {
  // Same rules as the server (backend/buyer/BuyerService.cpp)
  const styleName = el("styleName").value.trim();
  const targetPrice = el("targetPrice").value.trim();
  let ok = true;
  if (totalPieces() < MIN_ORDER) { el("sizeError").textContent = `The smallest order is ${MIN_ORDER} pieces in total.`; ok = false; }
  if (styleName.length < 2) { showFieldError("styleName", "Give your design a name."); ok = false; }
  if (targetPrice && !/^\d{1,6}(\.\d{1,2})?$/.test(targetPrice)) { showFieldError("targetPrice", "e.g. 450"); ok = false; }
  if (!ok) return;

  el("nextBtn").disabled = true;
  el("nextLabel").textContent = "Sending…";
  showMessage("", "");

  try {
    const response = await fetch("/api/buyer/inquiries", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ styleName, targetPrice, design }),
    });
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();

    if (result.ok) {
      el("sentId").textContent = "#" + result.inquiryId;
      el("viewInquiryLink").href = "inquiries.html#" + result.inquiryId;   // opens this inquiry
      el("sentPhoto").src = GARMENTS[design.garment].photo;
      el("sentPhoto").style.cssText = photoFocus(design.garment);
      el("sentText").textContent = `Estimated ${taka(result.price.unitPrice)} per piece, ${taka(result.price.total)} in total. ` +
        "Our team will check your design and send you a quotation.";
      el("sentBox").hidden = false;
      localStorage.removeItem(DRAFT_KEY);
    } else {
      if (["styleName", "targetPrice", "wantedDelivery"].includes(result.field)) showFieldError(result.field, result.message);
      if (result.field === "designFile") { goTo(3); el("designFileError").textContent = result.message; }
      showMessage("fail", result.message);
    }
  } catch (error) {
    showMessage("fail", "Can't reach the server. Please try again.");
  }

  el("nextBtn").disabled = false;
  drawSteps();
}

el("anotherBtn").addEventListener("click", () => {
  el("sentBox").hidden = true;
  design = newDesign();
  el("quoteForm").reset();
  drawSizeInputs();
  goTo(1);
});

// ---------- Redraw everything ----------
function render() {
  drawSteps();
  drawStep1();
  drawStep2();
  drawDesignFile();
  drawSizeTotal();
  drawSummary();
  saveDraft();
  askForPrice();
}

// ---------- Start ----------
async function startPage() {
  const user = await requireLogin(["Buyer"]);
  el("userName").textContent = user.fullName;
  if (user.photo && user.photo.startsWith("data:image/")) el("avatar").innerHTML = `<img src="${user.photo}" alt="">`;
  else el("avatar").textContent = user.fullName.split(" ").map((w) => w[0]).join("").slice(0, 2).toUpperCase();
  drawSizeInputs();
  render();
  drawPrice();
  document.body.classList.remove("checking");
}

startPage();
