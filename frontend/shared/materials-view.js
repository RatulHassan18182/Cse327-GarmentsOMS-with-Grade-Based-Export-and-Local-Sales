// =========================================================
// GarmentsOMS: showing an order's materials (merchandiser, store, production)
//   qty(1250.5)                 "1,250.5" (no needless zeros, Bangladeshi grouping)
//   materialsTagHtml(status)    a small tag: "No materials list", "3 of 5 issued", "Materials issued"
// =========================================================

function qty(value) {
  return Number(value).toLocaleString("en-IN", { maximumFractionDigits: 3 });
}

// status = { lines, issuedLines, complete } from the server
function materialsTagHtml(status) {
  if (!status || status.lines === 0) return `<span class="mat-tag none">No materials list</span>`;
  if (status.complete) return `<span class="mat-tag done">Materials given out</span>`;
  return `<span class="mat-tag part">${status.issuedLines} of ${status.lines} given out</span>`;
}
