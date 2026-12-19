// =========================================================
// GarmentsOMS: showing a shipment (merchandiser Shipments page, buyer My Orders)
//   SHIPMENT_LABELS              Preparing -> "Packing", Shipped, Delivered
//   PACKED_KG[garment]           a starting weight for one packed piece (kg)
//   packingListHtml(shipment)    the packing list: runs of cartons, totals
//   shipmentFactsHtml(shipment)  mode, carrier, BL/AWB, dates
// Needs shared/inquiry-view.js (safe, niceDate).
// =========================================================

const SHIPMENT_LABELS = { Preparing: "Packing", Shipped: "Shipped", Delivered: "Delivered" };

// One folded, poly-bagged piece, roughly (the merchandiser can change it)
const PACKED_KG = { tshirt: 0.2, polo: 0.25, shirt: 0.25, hoodie: 0.6, sweatshirt: 0.5, jacket: 0.9, pant: 0.5, shorts: 0.3 };

const kg = (value) => Number(value).toLocaleString("en-IN", { maximumFractionDigits: 2 }) + " kg";

// Cartons that look the same (same size, pieces and weight) are shown as one run:
// "C-001 – C-010 · M · 10 cartons × 24 pcs · 5.6 kg each"
function cartonRuns(cartons) {
  const runs = [];
  cartons.forEach((c) => {
    const last = runs[runs.length - 1];
    if (last && last.size === c.size && last.pieces === c.pieces && last.grossWeight === c.grossWeight) {
      last.to = c.cartonNo;
      last.count++;
    } else {
      runs.push({ from: c.cartonNo, to: c.cartonNo, size: c.size, pieces: c.pieces, grossWeight: c.grossWeight, count: 1 });
    }
  });
  return runs;
}

function packingListHtml(s) {
  if (!s || s.cartons.length === 0) return `<p class="muted">Not packed yet.</p>`;
  const rows = cartonRuns(s.cartons).map((r) => `
    <tr>
      <td class="left">${r.from === r.to ? r.from : `${r.from} – ${r.to}`}</td>
      <td><strong>${safe(r.size)}</strong></td>
      <td>${r.count}</td>
      <td>${r.pieces}</td>
      <td>${r.count * r.pieces}</td>
      <td>${kg(r.grossWeight)}</td>
    </tr>`).join("");
  return `
    <table class="size-table line-table">
      <thead><tr><th class="left">Cartons</th><th>Size</th><th>Cartons</th><th>Pcs each</th><th>Pcs</th><th>Weight each (with carton)</th></tr></thead>
      <tbody>${rows}</tbody>
      <tfoot><tr><td class="left" colspan="2">Total</td><td>${s.cartons.length}</td><td></td><td>${s.pieces}</td><td>${kg(s.grossWeight)}</td></tr></tfoot>
    </table>`;
}

function shipmentFactsHtml(s) {
  const facts = [
    s.mode && `<div><dt>Sent by</dt><dd>${safe(s.mode)}</dd></div>`,
    s.carrier && `<div><dt>Shipping company</dt><dd>${safe(s.carrier)}</dd></div>`,
    s.trackingNo && `<div><dt>Shipping document no.</dt><dd>${safe(s.trackingNo)}</dd></div>`,
    s.destination && `<div><dt>Destination</dt><dd>${safe(s.destination)}</dd></div>`,
    s.shipDate && `<div><dt>Shipped</dt><dd>${niceDate(s.shipDate)}</dd></div>`,
    s.deliveredDate && `<div><dt>Delivered</dt><dd>${niceDate(s.deliveredDate)}</dd></div>`,
  ].filter(Boolean).join("");
  return facts ? `<dl class="detail-spec">${facts}</dl>` : "";
}
