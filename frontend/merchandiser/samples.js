// =========================================================
// GarmentsOMS: Samples (Merchandiser)
//   GET  /api/merch/samples                 every sample
//   GET  /api/merch/samples/{id}            one sample + the other samples of its order
//   POST /api/merch/samples                 { poId, type, note }  a new sample
//   POST /api/merch/samples/{id}/submit     { trackingNo }  sent to the buyer
//   POST /api/merch/samples/{id}/approve    { remarks }  record the buyer's email reply: approved
//   POST /api/merch/samples/{id}/reject     { remarks }  record the buyer's email reply: changes wanted
//   GET  /api/merch/orders                  (for the "New sample" order list)
// (backend/merchandiser/MerchandiserController.cpp)
//
// A sample goes: Pending (being made) -> Submitted (with the buyer) -> Approved or Rejected.
// The BUYER approves or rejects it in their portal (My Orders). If they answer by
// email instead, the merchandiser can record it here; the page shows who decided.
// A rejected sample is not changed: a new sample is made instead.
// Opening samples.html#7 selects sample 7; samples.html#new-5 opens "New sample" for order 5.
// =========================================================

const el = (id) => document.getElementById(id);

// Same list as backend/merchandiser/MerchandiserService.cpp
const SAMPLE_TYPES = ["Fit sample", "Size set", "Pre-production sample", "Shipment sample"];
const SAMPLE_LABELS = { Pending: "Being made", Submitted: "With buyer", Approved: "Approved", Rejected: "Rejected" };
const TABS = ["Pending", "Submitted", "Approved", "Rejected", "All"];
// Orders can get new samples between these steps
const SAMPLE_ORDER_STEPS = ["Sampling", "In Production", "Inspected"];

let samples = [];
let orders = [];      // for the "New sample" form
let tab = "Pending";
let selectedId = null;
let current = null;   // the sample that is open (full details)

const badge = (status) => badgeHtml(status, SAMPLE_LABELS);

// ---------- Tabs, search and the list ----------
function drawTabs() {
  el("statusTabs").innerHTML = TABS.map((name) => {
    const count = name === "All" ? samples.length : samples.filter((s) => s.status === name).length;
    return `<button type="button" class="status-tab ${name === tab ? "active" : ""}" data-tab="${name}">${name === "All" ? "All" : SAMPLE_LABELS[name]}<span>${count}</span></button>`;
  }).join("");
}

el("statusTabs").addEventListener("click", (event) => {
  const button = event.target.closest("[data-tab]");
  if (!button) return;
  tab = button.dataset.tab;
  drawTabs();
  drawList();
});
el("searchInput").addEventListener("input", drawList);

function visibleSamples() {
  const words = el("searchInput").value.trim().toLowerCase();
  return samples.filter((s) => (tab === "All" || s.status === tab) &&
    (!words || s.styleName.toLowerCase().includes(words) || s.buyerName.toLowerCase().includes(words) ||
     s.poNumber.toLowerCase().includes(words) || s.type.toLowerCase().includes(words)));
}

// The date that matters for each status
function sampleDate(s) {
  if (s.status === "Approved") return "approved " + niceDate(s.approvedOn);
  if (s.status === "Rejected") return "rejected " + niceDate(s.rejectedOn);
  if (s.status === "Submitted") return "sent " + niceDate(s.submittedOn);
  return "started " + niceDate(s.createdAt);
}

function drawList() {
  const items = visibleSamples();
  if (items.length === 0) {
    el("sampleList").innerHTML = `<div class="empty"><p>${samples.length ? "No samples here." : "No samples yet. Add one when an order is in sampling."}</p></div>`;
    return;
  }
  el("sampleList").innerHTML = items.map((s) => `
    <button type="button" class="inq-card ${s.id === selectedId ? "active" : ""}" data-id="${s.id}">
      <span class="inq-thumb">
        <img src="${GARMENTS[s.garment] ? GARMENTS[s.garment].photo : ""}" alt="" style="${photoFocus(s.garment)}">
        <span class="inq-color" style="background:${safe(s.colorHex)}"></span>
      </span>
      <span class="inq-main">
        <span class="inq-title"><strong>${safe(s.type)}</strong></span>
        <span class="inq-meta">${safe(s.poNumber)} · ${safe(s.styleName)}</span>
        <span class="inq-meta">${safe(s.buyerName)} · ${sampleDate(s)}</span>
        ${tab === "All" ? badge(s.status) : ""}
      </span>
    </button>`).join("");
}

el("sampleList").addEventListener("click", (event) => {
  const card = event.target.closest("[data-id]");
  if (card) selectSample(Number(card.dataset.id));
});

// ---------- One sample ----------
async function selectSample(id) {
  selectedId = id;
  history.replaceState(null, "", "#" + id);
  drawList();
  el("sampleDetail").innerHTML = el("actionPanel").innerHTML = `<div class="empty"><p>Loading…</p></div>`;

  try {
    const response = await fetch("/api/merch/samples/" + id);
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    if (selectedId !== id) return;   // another one was clicked meanwhile
    if (!result.ok) {
      el("sampleDetail").innerHTML = `<div class="empty"><p>${safe(result.message)}</p></div>`;
      el("actionPanel").innerHTML = "";
      return;
    }
    current = result.sample;
    drawDetail();
    drawActionPanel();
  } catch (error) {
    el("sampleDetail").innerHTML = `<div class="empty"><p>Can't reach the server. Please try again.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
}

// Started -> Sent to buyer -> Approved / Rejected, with dates
function sampleTrackHtml(s) {
  const decided = s.status === "Approved" || s.status === "Rejected";
  const steps = [
    { name: "Started", date: s.createdAt, done: true },
    { name: "Sent to buyer", date: s.submittedOn, done: s.status !== "Pending", extra: s.trackingNo },
    { name: s.status === "Rejected" ? "Rejected" : "Approved", date: s.approvedOn || s.rejectedOn, done: decided },
  ];
  const now = s.status === "Pending" ? 0 : s.status === "Submitted" ? 1 : 2;
  return `<ol class="progress-track sample-track ${s.status === "Rejected" ? "rejected" : ""}">${steps.map((step, i) => `
    <li class="${i < now || (decided && i === 2) ? "done" : i === now ? "current" : ""}">
      <span class="dot"></span><strong>${step.name}</strong><small>${step.date ? niceDate(step.date) : "—"}</small>
      ${step.extra ? `<small>Tracking ${safe(step.extra)}</small>` : ""}
    </li>`).join("")}</ol>`;
}

function drawDetail() {
  const s = current;
  const buyer = s.buyer;
  const garment = GARMENTS[s.garment] || {};
  const contact = [
    buyer.contactPerson && `<span>${safe(buyer.contactPerson)}</span>`,
    buyer.email && `<a href="mailto:${safe(buyer.email)}">${safe(buyer.email)}</a>`,
    buyer.phone && `<a href="${safe(telHref(buyer.phone))}">${safe(buyer.phone)}</a>`,
  ].filter(Boolean).join("");

  // Every sample of this order, so the merchandiser sees the whole story
  const others = s.orderSamples.map((o) => `
    <li>
      <a href="#${o.id}" class="${o.id === s.id ? "this" : ""}">
        <span><strong>${safe(o.type)}</strong><small>${sampleDate(o)}</small></span>
        ${badge(o.status)}
      </a>
    </li>`).join("");

  el("sampleDetail").innerHTML = `
    <div class="detail-top">
      <div class="detail-photo">
        <img src="${garment.photo || ""}" alt="" style="${photoFocus(s.garment)}">
        <span class="chip-dot" style="background:${safe(s.colorHex)}" title="${safe(s.colorName)}"></span>
      </div>
      <div class="detail-head">
        ${badge(s.status)}
        <h2>${safe(s.type)}</h2>
        <p>${safe(s.styleName)} · ${safe(s.colorName)} · <a href="orders.html#${s.poId}">${safe(s.poNumber)}</a></p>
      </div>
    </div>

    <div class="buyer-box">
      ${personAvatarHtml(buyer.companyName, buyer.photo, "mini")}
      <div class="buyer-box-text">
        <div><small>Buyer</small><strong>${safe(buyer.companyName)}</strong>${buyer.country ? `<em>${safe(buyer.country)}</em>` : ""}</div>
        <div class="buyer-contact">${contact || "<span>No contact details yet</span>"}</div>
      </div>
    </div>

    ${sampleTrackHtml(s)}

    ${s.status === "Approved" || s.status === "Rejected" ? `
      <div class="detail-section">
        <h4>Buyer's answer <small>${whoDecided(s)}</small></h4>
        <p class="remarks ${s.status === "Rejected" ? "rejected" : ""}">${s.remarks ? safe(s.remarks) : "No comments."}</p>
      </div>` : ""}

    ${s.note ? `
      <div class="detail-section">
        <h4>Our note</h4>
        <p class="remarks">${safe(s.note)}</p>
      </div>` : ""}

    <div class="detail-section">
      <h4>Samples of this order <small>${safe(ORDER_LABELS[s.orderStatus] || s.orderStatus)}</small></h4>
      <ol class="order-samples">${others}</ol>
    </div>`;
}

// "by the buyer" (in their portal) or "recorded by <staff name>" (from an email reply)
function whoDecided(s) {
  if (!s.decidedBy) return "";
  return s.decidedByBuyer ? `by ${safe(s.decidedBy)} (buyer)` : `recorded by ${safe(s.decidedBy)}`;
}

// ---------- What to do next ----------
function drawActionPanel() {
  const s = current;
  let body = "", buttons = "";

  if (s.status === "Pending") {
    body = `<div class="next-step"><span>Now: <strong>Being made</strong></span>
              <p>When the sample is ready, courier it to the buyer and mark it here. The buyer then approves or rejects it in their portal.</p></div>
            <div class="field remarks-field">
              <label for="trackingInput">Courier tracking number <span class="muted">(optional)</span></label>
              <input type="text" id="trackingInput" maxlength="60" placeholder="e.g. DHL 1234567890">
            </div>`;
    buttons = `<button type="button" class="btn btn-dark btn-wide" id="submitBtn">Mark as sent to buyer</button>`;
  } else if (s.status === "Submitted") {
    // Normally the buyer answers in their portal; the form below is for an email reply
    body = `<div class="next-step"><span>Now: <strong>With the buyer</strong> since ${niceDate(s.submittedOn)}</span>
              <p>Waiting for the buyer to approve or reject it in their portal${s.trackingNo ? ` (tracking ${safe(s.trackingNo)})` : ""}.</p></div>
            <details class="email-reply">
              <summary>The buyer replied by email instead?</summary>
              <p class="hint-line">Record their answer here. It will show as recorded by you, not by the buyer.</p>
              <div class="field remarks-field">
                <label for="remarksInput">Buyer's comments</label>
                <textarea id="remarksInput" rows="3" maxlength="255" placeholder="Needed for a rejection, e.g. Collar too wide, use a darker navy"></textarea>
              </div>
              <div class="reply-buttons">
                <button type="button" class="btn btn-outline" id="approveBtn">Record approved</button>
                <button type="button" class="btn btn-outline danger" id="rejectBtn">Record rejected</button>
              </div>
            </details>`;
  } else if (s.status === "Approved") {
    const canStart = s.orderStatus === "Sampling";
    body = `<p class="order-note">Approved ${whoDecided(s)} on <strong>${niceDate(s.approvedOn)}</strong>.</p>
            ${canStart ? `<p class="hint-line">The order can now move to production.</p>` : ""}`;
    buttons = canStart ? `<a class="btn btn-dark btn-wide" href="orders.html#${s.poId}">Open the order</a>` : "";
  } else {
    const canRemake = SAMPLE_ORDER_STEPS.includes(s.orderStatus);
    body = `<p class="rejected-note">Rejected ${whoDecided(s)} on ${niceDate(s.rejectedOn)}. Make a new sample with the buyer's changes.</p>`;
    buttons = canRemake ? `<button type="button" class="btn btn-dark btn-wide" id="remakeBtn">Make a new ${safe(s.type.toLowerCase())}</button>` : "";
  }

  el("actionPanel").innerHTML = `
    <h3>Next step</h3>
    ${body}
    <div class="quote-actions">
      <p class="form-message" id="actionMessage" role="status"></p>
      ${buttons}
    </div>`;

  if (el("submitBtn")) el("submitBtn").addEventListener("click", () => act("submit"));
  if (el("approveBtn")) el("approveBtn").addEventListener("click", () => act("approve"));
  if (el("rejectBtn")) el("rejectBtn").addEventListener("click", () => act("reject"));
  if (el("remakeBtn")) el("remakeBtn").addEventListener("click", () => openNewSample(s.poId, s.type, "Changes: " + s.remarks));
}

function showMessage(text) {
  el("actionMessage").className = "form-message fail";
  el("actionMessage").textContent = text;
}

// Sends a change; null = not logged in any more (the page is leaving)
async function post(url, body) {
  const response = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(body || {}),
  });
  if (response.status === 401) { location.replace("/auth/login.html"); return null; }
  return response.json();
}

async function act(action) {
  const remarks = el("remarksInput") ? el("remarksInput").value.trim() : "";
  const trackingNo = el("trackingInput") ? el("trackingInput").value.trim() : "";
  if (action === "reject" && !remarks) {
    el("remarksInput").focus();
    return showMessage("Write what the buyer wants changed.");
  }
  const question = { submit: "Mark this sample as sent? The buyer can then approve or reject it in their portal.",
                     approve: "Record that the buyer approved this sample (by email)?",
                     reject: "Record that the buyer rejected this sample (by email)?" }[action];
  if (!confirm(question)) return;

  const buttons = document.querySelectorAll("#actionPanel button");
  buttons.forEach((b) => (b.disabled = true));
  try {
    const result = await post(`/api/merch/samples/${current.id}/${action}`, { remarks, trackingNo });
    if (!result) return;
    if (result.ok) return reloadAfterChange(result.message, current.id);
    showMessage(result.message);
  } catch (error) {
    showMessage("Can't reach the server. Please try again.");
  }
  buttons.forEach((b) => (b.disabled = false));
}

// ---------- New sample ----------
async function openNewSample(poId, type, note) {
  // Only orders that are in sampling or production can get a sample
  try {
    const response = await fetch("/api/merch/orders");
    if (response.status === 401) return location.replace("/auth/login.html");
    const result = await response.json();
    orders = result.ok ? result.orders.filter((o) => SAMPLE_ORDER_STEPS.includes(o.status)) : [];
  } catch (error) {
    orders = [];
  }

  el("orderSelect").innerHTML = orders.length
    ? `<option value="">Choose an order…</option>` + orders.map((o) =>
        `<option value="${o.id}">${safe(o.poNumber)} · ${safe(o.styleName)} · ${safe(o.buyerName)}</option>`).join("")
    : `<option value="">No order is in sampling. Move one to Sampling first.</option>`;
  el("typeSelect").innerHTML = SAMPLE_TYPES.map((t) => `<option>${t}</option>`).join("");

  if (poId && orders.some((o) => o.id === poId)) el("orderSelect").value = String(poId);
  if (type) el("typeSelect").value = type;
  el("newRemarks").value = (note || "").slice(0, 255);
  document.querySelectorAll("#newSampleForm .error").forEach((e) => (e.textContent = ""));
  el("newSampleMessage").textContent = "";
  el("newSampleBox").showModal();
}

el("newSampleBtn").addEventListener("click", () => openNewSample());
el("newSampleCancel").addEventListener("click", () => el("newSampleBox").close());

el("newSampleForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  document.querySelectorAll("#newSampleForm .error").forEach((e) => (e.textContent = ""));
  const poId = Number(el("orderSelect").value);
  if (!poId) {
    document.querySelector('[data-for="order"]').textContent = "Please choose an order.";
    return;
  }

  el("newSampleSave").disabled = true;
  try {
    const result = await post("/api/merch/samples", {
      poId, type: el("typeSelect").value, note: el("newRemarks").value.trim(),
    });
    if (!result) return;
    if (result.ok) {
      el("newSampleBox").close();
      tab = "Pending";
      await reloadAfterChange(result.message, result.id);
    } else {
      const spot = document.querySelector(`[data-for="${result.field}"]`);
      if (spot) spot.textContent = result.message;
      else { el("newSampleMessage").className = "form-message fail"; el("newSampleMessage").textContent = result.message; }
    }
  } catch (error) {
    el("newSampleMessage").className = "form-message fail";
    el("newSampleMessage").textContent = "Can't reach the server. Please try again.";
  }
  el("newSampleSave").disabled = false;
});

// ---------- Reloading ----------
async function reloadAfterChange(text, id) {
  await loadSamples();
  const sample = samples.find((s) => s.id === id);
  if (sample && tab !== "All" && sample.status !== tab) { tab = sample.status; drawTabs(); drawList(); }
  await selectSample(id);
  showToast(text);
}

function showToast(text) {
  const toast = document.createElement("div");
  toast.className = "toast";
  toast.textContent = text;
  document.body.appendChild(toast);
  setTimeout(() => toast.remove(), 3000);
}

async function loadSamples() {
  const response = await fetch("/api/merch/samples");
  if (response.status === 401) return location.replace("/auth/login.html");
  const result = await response.json();
  if (!result.ok) throw new Error(result.message);
  samples = result.samples;
  drawTabs();
  drawList();
}

// "#7" = sample 7, "#new-5" = open "New sample" for order 5
function readAddress() {
  const hash = location.hash.slice(1);
  if (hash.startsWith("new-")) {
    history.replaceState(null, "", location.pathname + (selectedId ? "#" + selectedId : ""));
    openNewSample(Number(hash.slice(4)));
    return;
  }
  const id = Number(hash);
  if (id && id !== selectedId && samples.some((s) => s.id === id)) {
    const sample = samples.find((s) => s.id === id);
    if (tab !== "All" && sample.status !== tab) { tab = sample.status; drawTabs(); }
    selectSample(id);
  }
}
window.addEventListener("hashchange", readAddress);

// ---------- Start ----------
async function startPage() {
  await startMerchandiserPage("samples");
  try {
    await loadSamples();
  } catch (error) {
    el("sampleList").innerHTML = `<div class="empty"><p>Could not load samples. Please refresh the page.</p></div>`;
    return;
  }

  // The sample from the address, otherwise the oldest one still being made, otherwise the newest
  const hash = location.hash.slice(1);
  const fromAddress = samples.find((s) => s.id === Number(hash));
  const pending = samples.filter((s) => s.status === "Pending");
  const first = fromAddress || pending[pending.length - 1] || samples[0];
  if (first) {
    tab = first.status;
    drawTabs();
    selectSample(first.id);
  } else {
    el("sampleDetail").innerHTML = `<div class="empty"><p>Nothing to show yet.</p></div>`;
    el("actionPanel").innerHTML = "";
  }
  // samples.html#new-5 (from the Orders page): open "New sample" for that order
  if (hash.startsWith("new-")) openNewSample(Number(hash.slice(4)));
}

startPage();
