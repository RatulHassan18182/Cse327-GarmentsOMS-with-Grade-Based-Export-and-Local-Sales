// =========================================================
// GarmentsOMS: how one inquiry is shown (buyer and staff pages)
//   inquiryHeaderHtml(item, labels)   photo, status badge, name, number
//   progressHtml(status)              Sent -> Quoted -> Ordered
//   inquiryBodyHtml(item)             garment, price & delivery, printing, sizes
// `item` is an inquiry from the server (with prints and sizes).
// Needs shared/garments.js.
// =========================================================

// Makes text safe to put inside HTML (names come from users)
function safe(text) {
  return String(text).replace(/[&<>"']/g, (c) =>
    ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
}

// "2026-11-22 14:05" or "2026-11-22" -> "22 Nov 2026"
function niceDate(text) {
  if (!text) return "";
  return new Date(text.slice(0, 10) + "T12:00").toLocaleDateString("en-GB", { day: "numeric", month: "short", year: "numeric" });
}

// "2026-11-29 15:40" -> "29 Nov 2026, 3:40 pm"
function niceDateTime(text) {
  if (!text || text.length < 16) return niceDate(text);
  const date = new Date(text.replace(" ", "T"));
  return niceDate(text) + ", " + date.toLocaleTimeString("en-GB", { hour: "numeric", minute: "2-digit", hour12: true });
}

// Time until "YYYY-MM-DD HH:MM": "23 h 10 min left", "40 min left" ("" once it has passed)
function timeLeft(text) {
  const minutes = Math.floor((new Date(text.replace(" ", "T")) - Date.now()) / 60000);
  if (minutes < 0) return "";
  if (minutes < 60) return `${minutes} min left`;
  return `${Math.floor(minutes / 60)} h ${minutes % 60} min left`;
}

const garmentName = (id) => (GARMENTS[id] ? GARMENTS[id].label : id);

// How far along an inquiry is (Converted = all three steps done)
const STATUS_STEP = { Open: 1, Quoted: 2, Converted: 4, Closed: 0 };

// labels = what each status is called on this page, e.g. { Open: "Waiting for quote", ... }
function badgeHtml(status, labels) {
  return `<span class="badge badge-${safe(status.toLowerCase().replace(/ /g, "-"))}">${safe(labels[status] || status)}</span>`;
}

function inquiryHeaderHtml(item, labels) {
  const garment = GARMENTS[item.garment] || {};
  return `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(item.garment)}">
        <span class="chip-dot" style="background:${safe(item.colorHex)}" title="${safe(item.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badgeHtml(item.status, labels)}
        <h2>${safe(item.styleName)}</h2>
        <p>Inquiry #${item.id} · sent ${niceDate(item.createdAt)}</p>
      </div>
    </div>`;
}

function progressHtml(status) {
  if (status === "Closed") return `<p class="closed-note">This inquiry is closed.</p>`;
  const step = STATUS_STEP[status] || 1;
  const steps = [
    { name: "Sent", note: "Design received" },
    { name: "Quoted", note: "Price sent to buyer" },
    { name: "Ordered", note: "Buyer accepted" },
  ];
  return `<ol class="progress-track">${steps.map((s, i) => `
    <li class="${i + 1 < step ? "done" : i + 1 === step ? "current" : ""}">
      <span class="dot"></span><strong>${s.name}</strong><small>${s.note}</small>
    </li>`).join("")}</ol>`;
}

// The buyer's own full design (picture or PDF), if they uploaded one in the Design Studio
function designFileHtml(file) {
  if (!file || !/^data:(image\/(png|jpeg)|application\/pdf);base64,/.test(file.data)) return "";
  const isPdf = file.data.startsWith("data:application/pdf");
  return `
    <div class="detail-section">
      <h4>Full design <small>from the buyer</small></h4>
      <div class="design-file-view">
        ${isPdf ? `<span class="design-file-icon">PDF</span>` : `<img src="${file.data}" alt="The buyer's full design">`}
        <span><strong>${safe(file.name)}</strong><small>${isPdf ? "PDF document" : "Picture"}</small></span>
        <a class="btn-small" href="${file.data}" download="${safe(file.name)}">Download</a>
      </div>
    </div>`;
}

// The prints: one row per position with its logo or text (also used on the order pages)
function printListHtml(printMethod, prints) {
  return printMethod === "none" || prints.length === 0
    ? `<p class="muted">No printing (plain garment).</p>`
    : `<ul class="print-list">${prints.map((print) => `
         <li>
           <span>${labelOf(POSITIONS, print.position)}</span>
           ${print.kind === "logo" && print.logo.startsWith("data:image/")
             ? `<img src="${print.logo}" alt="Logo">`
             : `<em>“${safe(print.text)}”</em>`}
         </li>`).join("")}</ul>`;
}

function inquiryBodyHtml(item) {
  const prints = printListHtml(item.printMethod, item.prints);

  return `
    <div class="detail-columns">
      <div class="detail-section">
        <h4>Garment</h4>
        <dl class="detail-spec">
          <div><dt>Garment</dt><dd>${garmentName(item.garment)}</dd></div>
          <div><dt>Fabric</dt><dd>${labelOf(FABRICS, item.fabric)}</dd></div>
          <div><dt>Colour</dt><dd>${safe(item.colorName)}</dd></div>
        </dl>
      </div>
      <div class="detail-section">
        <h4>Price &amp; delivery</h4>
        <dl class="detail-spec">
          <div><dt>Estimate</dt><dd>${taka(item.estUnitPrice)} / pc</dd></div>
          <div><dt>Total</dt><dd>${taka(item.estTotal)}</dd></div>
          <div><dt>Target</dt><dd>${item.targetPrice ? taka(item.targetPrice) : "—"}</dd></div>
          <div><dt>Delivery</dt><dd>${item.wantedDelivery ? niceDate(item.wantedDelivery) : "No date"}</dd></div>
        </dl>
      </div>
    </div>

    <div class="detail-section">
      <h4>Printing <small>${item.printMethod === "none" ? "" : labelOf(PRINT_METHODS, item.printMethod)}</small></h4>
      ${prints}
    </div>

    ${designFileHtml(item.designFile)}

    <div class="detail-section">
      <h4>Sizes <small>${item.quantity} pcs</small></h4>
      <div class="size-chips">${item.sizes.map((s) => `<span><strong>${safe(s.size)}</strong>${s.quantity}</span>`).join("")}</div>
    </div>`;
}
