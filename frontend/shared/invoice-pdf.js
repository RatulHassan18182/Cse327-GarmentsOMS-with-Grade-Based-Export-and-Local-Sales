// =========================================================
// GarmentsOMS: download an invoice as a PDF file
//   downloadInvoicePdf(invoice)    export invoice, saves "INV-0001.pdf" (from GET /api/merch/invoices/{id})
//   downloadShopInvoicePdf(order)  surplus-shop invoice, saves "SINV-0012.pdf" (from GET /api/shop/orders/{id})
// The PDF is written right here in the browser (no library, no server work): one A4 page.
// It uses the PDF's built-in Helvetica font, so the taka sign is written as "BDT".
// Needs shared/inquiry-view.js (niceDate, garmentName); the shop invoice also needs
// shop/shop-common.js (productName, gradeInfo).
// =========================================================

// How wide each letter is in Helvetica (1000 = the font size), for letters 32 (space) to 126 (~).
// Needed to line numbers up on the right.
const PDF_WIDTHS = {
  normal: [278,278,355,556,556,889,667,191,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,
    278,278,584,584,584,556,1015,667,667,722,722,667,611,778,722,278,500,667,556,833,722,778,667,778,722,667,611,722,
    667,944,667,667,611,278,278,278,469,556,333,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,556,556,
    333,500,278,556,500,722,500,500,500,334,260,334,584],
  bold: [278,333,474,556,556,889,722,238,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,
    333,333,584,584,584,611,975,722,722,722,722,667,611,778,722,278,556,722,611,833,722,778,667,778,722,667,611,722,
    667,944,667,667,611,333,278,333,584,556,333,556,611,556,611,556,333,611,611,278,278,556,278,889,611,611,611,611,
    389,556,333,611,556,778,556,556,500,389,280,389,584],
};

// Letters the PDF font can't show are swapped for ones it can (WinAnsi codes for • – —)
function pdfClean(text) {
  return String(text ?? "")
    .replace(/৳/g, "BDT ")
    .replace(/•/g, "\x95").replace(/–/g, "\x96").replace(/—/g, "\x97")
    .replace(/[‘’]/g, "'").replace(/[“”]/g, '"')
    .replace(/[^\x20-\x7e\x95-\x97\xa0-\xff]/g, "?");
}

function pdfWidth(text, size, bold) {
  const table = bold ? PDF_WIDTHS.bold : PDF_WIDTHS.normal;
  let units = 0;
  for (const ch of pdfClean(text)) {
    const code = ch.charCodeAt(0);
    units += code >= 32 && code <= 126 ? table[code - 32] : 556;
  }
  return (units * size) / 1000;
}

// 123456.5 -> "BDT 1,23,456.50" (the Bangladeshi way, like the page)
function pdfMoney(amount, currency) {
  const text = Number(amount).toLocaleString(currency === "USD" ? "en-US" : "en-IN",
    { minimumFractionDigits: 2, maximumFractionDigits: 2 });
  return (currency === "USD" ? "US$ " : "BDT ") + text;
}

// One A4 page and the three things we draw on it. PDF pages count from the bottom, so y goes down as we write.
const PDF_PAGE = { W: 595, H: 842, LEFT: 50, RIGHT: 545 };
const PDF_COLOR = { SLATE: "0.180 0.224 0.267", CAMEL: "0.541 0.416 0.271", GRAY: "0.38 0.40 0.42", INK: "0.10 0.11 0.12" };

function pdfDrawer() {
  const ops = [];
  const esc = (t) => pdfClean(t).replace(/\\/g, "\\\\").replace(/\(/g, "\\(").replace(/\)/g, "\\)");
  // text(x, y, words, { size, bold, color, align: "left" | "right" })
  const text = (x, yy, words, o = {}) => {
    const size = o.size || 10, bold = !!o.bold;
    const left = o.align === "right" ? x - pdfWidth(words, size, bold) : x;
    ops.push(`BT /${bold ? "F2" : "F1"} ${size} Tf ${o.color || PDF_COLOR.INK} rg ${left.toFixed(2)} ${yy.toFixed(2)} Td (${esc(words)}) Tj ET`);
  };
  const line = (x1, y1, x2, y2, color = "0.85 0.84 0.82", width = 0.8) =>
    ops.push(`${color} RG ${width} w ${x1} ${y1.toFixed(2)} m ${x2} ${y2.toFixed(2)} l S`);
  const box = (x, yy, w, h, color) => ops.push(`${color} rg ${x} ${yy.toFixed(2)} ${w} ${h} re f`);
  return { ops, text, line, box };
}

// Put the PDF file together (6 numbered objects and a table of where each one starts) and download it
function pdfSave(ops, fileName) {
  const content = ops.join("\n");
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
    `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ${PDF_PAGE.W} ${PDF_PAGE.H}] /Resources << /Font << /F1 4 0 R /F2 5 0 R >> >> /Contents 6 0 R >>`,
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>",
    `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
  ];
  let pdf = "%PDF-1.4\n";
  const starts = [];
  objects.forEach((body, i) => {
    starts.push(pdf.length);
    pdf += `${i + 1} 0 obj\n${body}\nendobj\n`;
  });
  const xref = pdf.length;
  pdf += `xref\n0 ${objects.length + 1}\n0000000000 65535 f \n`;
  for (const at of starts) pdf += String(at).padStart(10, "0") + " 00000 n \n";
  pdf += `trailer\n<< /Size ${objects.length + 1} /Root 1 0 R >>\nstartxref\n${xref}\n%%EOF\n`;

  // Every letter is one byte (codes 0-255), so the lengths above are byte counts
  const bytes = new Uint8Array(pdf.length);
  for (let i = 0; i < pdf.length; i++) bytes[i] = pdf.charCodeAt(i) & 0xff;
  const url = URL.createObjectURL(new Blob([bytes], { type: "application/pdf" }));
  const link = document.createElement("a");
  link.href = url;
  link.download = fileName;
  document.body.appendChild(link);
  link.click();
  link.remove();
  setTimeout(() => URL.revokeObjectURL(url), 2000);
}

function downloadInvoicePdf(v) {
  const { LEFT, RIGHT } = PDF_PAGE;
  const { SLATE, CAMEL, GRAY } = PDF_COLOR;
  const { ops, text, line, box } = pdfDrawer();
  let y = PDF_PAGE.H - 60;

  // ---- Header: who we are, what this is
  text(LEFT, y, "GarmentsOMS BD", { size: 20, bold: true, color: SLATE });
  text(LEFT, y - 16, "Garment manufacturer & exporter · Dhaka, Bangladesh", { size: 9, color: GRAY });
  text(RIGHT, y, "COMMERCIAL INVOICE", { size: 13, bold: true, align: "right", color: CAMEL });
  text(RIGHT, y - 17, v.invoiceNo, { size: 12, bold: true, align: "right" });
  const state = v.status === "Paid" ? "PAID" : v.status === "Void" ? "VOID" : v.overdue ? "OVERDUE" : v.paid > 0 ? "PART PAID" : "UNPAID";
  text(RIGHT, y - 31, state, { size: 9, bold: true, align: "right", color: v.status === "Paid" ? "0.25 0.42 0.31" : "0.70 0.25 0.18" });
  y -= 48;
  line(LEFT, y, RIGHT, y, SLATE, 1.5);

  // ---- Bill to (left) and the invoice facts (right)
  y -= 22;
  const top = y;
  text(LEFT, y, "BILL TO", { size: 8, bold: true, color: GRAY });
  y -= 15;
  text(LEFT, y, v.buyerName, { size: 11, bold: true });
  for (const part of [...String(v.buyerAddress || "").split("\n"), v.buyerCountry || ""].filter((p) => p.trim())) {
    y -= 13;
    text(LEFT, y, part.trim(), { size: 9.5, color: GRAY });
  }
  let fy = top;
  for (const [label, value] of [["Invoice date", niceDate(v.issuedOn)], ["Due date", v.dueDate ? niceDate(v.dueDate) : "-"],
                                ["PO no.", v.poNumber], ["Style no.", v.styleNo]]) {
    text(360, fy, label, { size: 9.5, color: GRAY });
    text(RIGHT, fy, value, { size: 9.5, bold: true, align: "right" });
    fy -= 15;
  }
  y = Math.min(y, fy) - 18;

  // ---- The shipment
  text(LEFT, y, "SHIPMENT", { size: 8, bold: true, color: GRAY });
  y -= 14;
  const shipped = [`Shipped ${niceDate(v.shipDate)} by ${String(v.mode).toLowerCase()} with ${v.carrier}`,
    v.trackingNo ? `Shipping document no.: ${v.trackingNo}` : "",
    `To ${v.destination} · ${v.cartons} cartons`].filter(Boolean);
  for (const part of shipped) {
    text(LEFT, y, part, { size: 9.5 });
    y -= 13;
  }

  // ---- The lines
  y -= 12;
  const COL_PCS = 350, COL_PRICE = 450, COL_AMOUNT = RIGHT - 6;
  box(LEFT, y - 6, RIGHT - LEFT, 20, SLATE);
  text(LEFT + 6, y, "DESCRIPTION", { size: 8, bold: true, color: "1 1 1" });
  text(COL_PCS, y, "PCS", { size: 8, bold: true, color: "1 1 1", align: "right" });
  text(COL_PRICE, y, "UNIT PRICE", { size: 8, bold: true, color: "1 1 1", align: "right" });
  text(COL_AMOUNT, y, "AMOUNT", { size: 8, bold: true, color: "1 1 1", align: "right" });
  y -= 24;
  let pieces = 0;
  for (const l of v.lines) {
    pieces += l.pieces;
    text(LEFT + 6, y, `${v.styleName} · ${garmentName(v.garment)}, ${v.colorName}`, { size: 9.5 });
    text(LEFT + 6, y - 11, `Size ${l.size}`, { size: 8.5, color: GRAY });
    text(COL_PCS, y, String(l.pieces), { size: 9.5, align: "right" });
    text(COL_PRICE, y, pdfMoney(l.unitPrice, v.currency), { size: 9.5, align: "right" });
    text(COL_AMOUNT, y, pdfMoney(l.pieces * l.unitPrice, v.currency), { size: 9.5, align: "right" });
    y -= 20;
    line(LEFT, y + 5, RIGHT, y + 5);
    y -= 6;
  }
  // Totals
  y -= 6;
  text(LEFT + 6, y, "Total", { size: 10, bold: true });
  text(COL_PCS, y, String(pieces), { size: 10, bold: true, align: "right" });
  text(COL_AMOUNT, y, pdfMoney(v.amount, v.currency), { size: 10, bold: true, align: "right" });
  y -= 16;
  text(COL_PRICE, y, "Received", { size: 9.5, color: GRAY, align: "right" });
  text(COL_AMOUNT, y, pdfMoney(v.paid, v.currency), { size: 9.5, align: "right" });
  y -= 20;
  box(330, y - 7, RIGHT - 330, 22, "0.965 0.937 0.898");
  text(COL_PRICE, y, "Balance due", { size: 10.5, bold: true, align: "right" });
  text(COL_AMOUNT, y, pdfMoney(v.balance, v.currency), { size: 10.5, bold: true, align: "right" });
  y -= 34;

  // ---- Where to pay
  if (v.payTo) {
    text(LEFT, y, "PAY TO", { size: 8, bold: true, color: GRAY });
    y -= 14;
    for (const [label, value] of [["Account name", v.payTo.accountName], ["Account number", v.payTo.accountNo],
                                  ["Bank", v.payTo.bankName], ["SWIFT code", v.payTo.swift]]) {
      text(LEFT, y, label, { size: 9.5, color: GRAY });
      text(LEFT + 100, y, value, { size: 9.5, bold: label === "Account number" });
      y -= 13;
    }
    y -= 10;
  }

  // ---- Payments received (confirmed ones count)
  const received = (v.payments || []).filter((p) => p.status === "Confirmed");
  if (received.length) {
    text(LEFT, y, "PAYMENTS RECEIVED", { size: 8, bold: true, color: GRAY });
    y -= 14;
    for (const p of received.slice(0, 8)) {
      const how = p.method === "TT" ? "Bank transfer" : "Letter of credit";
      text(LEFT, y, `${niceDate(p.receivedOn)} · ${how} · ref ${p.bankRef}${p.fromAccount ? " · from account " + p.fromAccount : ""}`, { size: 9 });
      text(COL_AMOUNT, y, pdfMoney(p.amount, v.currency), { size: 9, align: "right" });
      y -= 13;
    }
    y -= 8;
  }

  // ---- Terms and footer
  text(LEFT, y, `Payment by bank transfer or letter of credit within 30 days of shipment. Please quote ${v.invoiceNo} with your payment.`,
    { size: 8.5, color: GRAY });
  line(LEFT, 58, RIGHT, 58);
  text(LEFT, 44, "GarmentsOMS BD · Dhaka, Bangladesh", { size: 8, color: GRAY });
  text(RIGHT, 44, `Downloaded ${niceDate(new Date().toISOString().slice(0, 10))} · practice system, payments are simulated`,
    { size: 8, color: GRAY, align: "right" });

  pdfSave(ops, `${v.invoiceNo}.pdf`);
}

// The surplus-shop invoice of a paid order (the order from GET /api/shop/orders/{id}, with order.invoice)
function downloadShopInvoicePdf(o) {
  const { LEFT, RIGHT } = PDF_PAGE;
  const { SLATE, CAMEL, GRAY } = PDF_COLOR;
  const { ops, text, line, box } = pdfDrawer();
  let y = PDF_PAGE.H - 60;

  // ---- Header
  text(LEFT, y, "GarmentsOMS BD", { size: 20, bold: true, color: SLATE });
  text(LEFT, y - 16, "Surplus Shop · Dhaka, Bangladesh", { size: 9, color: GRAY });
  text(RIGHT, y, "INVOICE", { size: 13, bold: true, align: "right", color: CAMEL });
  text(RIGHT, y - 17, o.invoice.invoiceNo, { size: 12, bold: true, align: "right" });
  text(RIGHT, y - 31, "PAID", { size: 9, bold: true, align: "right", color: "0.25 0.42 0.31" });
  y -= 48;
  line(LEFT, y, RIGHT, y, SLATE, 1.5);

  // ---- Bill to (left) and the invoice facts (right)
  y -= 22;
  const top = y;
  text(LEFT, y, "BILL TO", { size: 8, bold: true, color: GRAY });
  y -= 15;
  text(LEFT, y, o.recipientName, { size: 11, bold: true });
  for (const part of [o.phone, o.address, o.district]) {
    if (!String(part || "").trim()) continue;
    y -= 13;
    text(LEFT, y, String(part).trim(), { size: 9.5, color: GRAY });
  }
  let fy = top;
  for (const [label, value] of [["Invoice date", niceDate(o.invoice.issuedAt)], ["Order no.", o.number],
                                ["Order date", niceDate(o.orderedAt)], ["Delivery", o.deliveryType]]) {
    text(360, fy, label, { size: 9.5, color: GRAY });
    text(RIGHT, fy, value, { size: 9.5, bold: true, align: "right" });
    fy -= 15;
  }
  y = Math.min(y, fy) - 26;

  // ---- The pieces: the same product, size, grade and price make one line
  const groups = [];
  for (const l of o.lines.filter((x) => x.active)) {
    const name = productName(l);
    const found = groups.find((g) => g.name === name && g.size === l.size && g.grade === l.grade && g.price === l.price);
    if (found) found.count++;
    else groups.push({ name, size: l.size, grade: l.grade, price: l.price, count: 1 });
  }
  const COL_PCS = 350, COL_PRICE = 450, COL_AMOUNT = RIGHT - 6;
  box(LEFT, y - 6, RIGHT - LEFT, 20, SLATE);
  text(LEFT + 6, y, "DESCRIPTION", { size: 8, bold: true, color: "1 1 1" });
  text(COL_PCS, y, "PCS", { size: 8, bold: true, color: "1 1 1", align: "right" });
  text(COL_PRICE, y, "UNIT PRICE", { size: 8, bold: true, color: "1 1 1", align: "right" });
  text(COL_AMOUNT, y, "AMOUNT", { size: 8, bold: true, color: "1 1 1", align: "right" });
  y -= 24;
  const shown = groups.slice(0, 18);
  for (const g of shown) {
    text(LEFT + 6, y, g.name, { size: 9.5 });
    text(LEFT + 6, y - 11, `Size ${g.size} · grade ${g.grade} (${gradeInfo(g.grade).label})`, { size: 8.5, color: GRAY });
    text(COL_PCS, y, String(g.count), { size: 9.5, align: "right" });
    text(COL_PRICE, y, pdfMoney(g.price, "BDT"), { size: 9.5, align: "right" });
    text(COL_AMOUNT, y, pdfMoney(g.price * g.count, "BDT"), { size: 9.5, align: "right" });
    y -= 20;
    line(LEFT, y + 5, RIGHT, y + 5);
    y -= 6;
  }
  if (groups.length > shown.length) {
    const rest = groups.slice(shown.length);
    const pieces = rest.reduce((n, g) => n + g.count, 0);
    text(LEFT + 6, y, `${rest.length} more lines (${pieces} pieces)`, { size: 9.5, color: GRAY });
    text(COL_PCS, y, String(pieces), { size: 9.5, align: "right" });
    text(COL_AMOUNT, y, pdfMoney(rest.reduce((sum, g) => sum + g.price * g.count, 0), "BDT"), { size: 9.5, align: "right" });
    y -= 20;
    line(LEFT, y + 5, RIGHT, y + 5);
    y -= 6;
  }

  // ---- Totals
  y -= 6;
  const totals = [["Items", o.subtotal], ["VAT (7.5%)", o.vat], ["Delivery", o.deliveryCharge]];
  if (o.expressFee > 0) totals.push(["Express fee", o.expressFee]);
  for (const [label, amount] of totals) {
    text(COL_PRICE, y, label, { size: 9.5, color: GRAY, align: "right" });
    text(COL_AMOUNT, y, pdfMoney(amount, "BDT"), { size: 9.5, align: "right" });
    y -= 15;
  }
  y -= 5;
  box(330, y - 7, RIGHT - 330, 22, "0.965 0.937 0.898");
  text(COL_PRICE, y, "Total paid", { size: 10.5, bold: true, align: "right" });
  text(COL_AMOUNT, y, pdfMoney(o.total, "BDT"), { size: 10.5, bold: true, align: "right" });
  y -= 34;

  // ---- How it was paid
  const paid = (o.payments || []).filter((p) => p.status === "Success");
  if (paid.length) {
    text(LEFT, y, "PAYMENT", { size: 8, bold: true, color: GRAY });
    y -= 14;
    for (const p of paid) {
      const how = p.method === "COD" ? "Cash on delivery" : p.method;
      const when = p.paidAt || p.createdAt;
      text(LEFT, y, `${niceDate(when)} · ${how}${p.accountHint ? " · " + p.accountHint : ""}${p.txnRef ? " · transaction " + p.txnRef : ""}`, { size: 9 });
      text(COL_AMOUNT, y, pdfMoney(p.amount, "BDT"), { size: 9, align: "right" });
      y -= 13;
    }
    y -= 8;
  }

  // ---- Footer
  text(LEFT, y, "Thank you for shopping with us. Keep this invoice for returns or questions about your order.", { size: 8.5, color: GRAY });
  line(LEFT, 58, RIGHT, 58);
  text(LEFT, 44, "GarmentsOMS BD Surplus Shop · Dhaka, Bangladesh", { size: 8, color: GRAY });
  text(RIGHT, 44, `Downloaded ${niceDate(new Date().toISOString().slice(0, 10))} · practice system, payments are simulated`,
    { size: 8, color: GRAY, align: "right" });

  pdfSave(ops, `${o.invoice.invoiceNo}.pdf`);
}
