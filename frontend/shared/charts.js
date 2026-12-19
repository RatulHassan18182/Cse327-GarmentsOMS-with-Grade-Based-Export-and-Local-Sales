// =========================================================
// GarmentsOMS: charts, drawn by hand as SVG (no library)
//   chartHtml(chart)   one chart card. chart = { title, note, type: columns|bars|donut, palette, unit, link,
//                      stacked, labels: [], series: [ { name, values: [] } ], emptyText }
// The staff dashboards get their charts from GET /api/dashboard; the admin overview builds its own.
// Styles: shared/dashboard.css (chart-*, dash-card).
// =========================================================

function chartSafe(text) {
  return String(text ?? "").replace(/[&<>"']/g, (c) =>
    ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
}

// Colours were checked for colour-blind readers (blue/amber pair, one-hue brown ramp for ordered things).
const CHART_COLORS = {
  single: ["#9a7140"],
  pair:   ["#2f6fb0", "#c27a26"],                        // in / out
  stages: ["#c9a26f", "#9a7140", "#5c3f1d"],             // cut → sewn → finished (light → dark)
  grades: ["#4f3618", "#7c5a31", "#a67d4a", "#c9a26f"],  // A1 (dark) → C (light)
  money:  ["#2f6fb0", "#c27a26", "#c2185b"],             // paid, due later, overdue
  stock:  ["#2f6fb0", "#c27a26", "#c2185b"],             // enough, low, none left
  lines:  ["#c27a26", "#2f6fb0", "#d9d4ca"],             // busy, planned, free
};

function chartValue(value, unit) {
  if (unit === "৳") return "৳" + Math.round(value).toLocaleString("en-IN");
  if (unit === "%") return Math.round(value) + "%";
  return Number.isInteger(value) ? String(value) : value.toFixed(1);
}

// A round number just above the biggest value, so the grid lines are 0, half and full
function niceMax(value) {
  if (value <= 2) return 2;
  const power = 10 ** Math.floor(Math.log10(value));
  for (const step of [1, 2, 2.5, 5, 10]) if (step * power >= value) return step * power;
  return 10 * power;
}

// A bar with only its data end rounded (the base sits flat on the axis)
function barPath(x, y, w, h, r) {
  r = Math.min(r, w / 2, h);
  return `M${x},${y + h}V${y + r}Q${x},${y} ${x + r},${y}H${x + w - r}Q${x + w},${y} ${x + w},${y + r}V${y + h}Z`;
}

function legendHtml(chart, colors) {
  if (chart.type !== "donut" && chart.series.length < 2) return "";   // one series: the title names it
  const names = chart.type === "donut" ? chart.labels : chart.series.map((s) => s.name);
  return `<ul class="chart-legend">${names.map((n, i) =>
    `<li><i style="background:${colors[i % colors.length]}"></i>${chartSafe(n)}</li>`).join("")}</ul>`;
}

function tableHtml(chart) {
  const head = chart.type === "donut" || chart.series.length === 1
    ? `<tr><th></th><th>${chartSafe(chart.series[0].name)}</th></tr>`
    : `<tr><th></th>${chart.series.map((s) => `<th>${chartSafe(s.name)}</th>`).join("")}</tr>`;
  const rows = chart.labels.map((label, i) =>
    `<tr><th>${chartSafe(label)}</th>${chart.series.map((s) => `<td>${chartValue(s.values[i], chart.unit)}</td>`).join("")}</tr>`);
  return `<details class="chart-table"><summary>Show as a table</summary><table>${head}${rows.join("")}</table></details>`;
}

function tipAttr(text) {
  return `data-tip="${chartSafe(text)}"`;
}

// Columns: one group per day; several series side by side, or stacked
function columnsSvg(chart, colors) {
  const W = 360, H = 190, left = 30, right = 4, top = 8, bottom = 22;
  const plotW = W - left - right, plotH = H - top - bottom;
  const n = chart.labels.length, k = chart.series.length;
  const totals = chart.labels.map((_, i) => chart.stacked
    ? chart.series.reduce((sum, s) => sum + s.values[i], 0)
    : Math.max(...chart.series.map((s) => s.values[i])));
  const max = niceMax(Math.max(...totals));
  const y = (v) => top + plotH - (v / max) * plotH;
  const groupW = plotW / n;

  let out = "";
  for (const v of [0, max / 2, max]) {
    out += `<line x1="${left}" x2="${W - right}" y1="${y(v)}" y2="${y(v)}" class="grid${v === 0 ? " base" : ""}"/>`;
    out += `<text x="${left - 6}" y="${y(v) + 3.5}" class="axis" text-anchor="end">${chartValue(v, chart.unit === "৳" ? "" : chart.unit === "%" ? "%" : "")}</text>`;
  }
  const every = Math.ceil(n / 7);
  chart.labels.forEach((label, i) => {
    const gx = left + i * groupW;
    if ((n - 1 - i) % every === 0)   // count back from today, so the newest day is always labelled
      out += `<text x="${gx + groupW / 2}" y="${H - 6}" class="axis" text-anchor="middle">${chartSafe(label)}</text>`;
    if (chart.stacked) {
      const w = Math.min(20, groupW * 0.62), x = gx + (groupW - w) / 2;
      let base = 0;
      const parts = chart.series.map((s, j) => ({ v: s.values[i], j })).filter((p) => p.v > 0);
      parts.forEach((p, idx) => {
        const y0 = y(base), y1 = y(base + p.v);
        const gap = idx > 0 ? 2 : 0;   // a 2px gap between stacked parts
        const isTop = idx === parts.length - 1;
        const h = Math.max(1, y0 - y1 - gap);
        out += isTop ? `<path d="${barPath(x, y1, w, h, 4)}" fill="${colors[p.j]}"/>`
                     : `<rect x="${x}" y="${y1}" width="${w}" height="${h}" fill="${colors[p.j]}"/>`;
        base += p.v;
      });
    } else {
      const w = Math.min(18, (groupW * 0.72 - (k - 1) * 2) / k);
      const start = gx + (groupW - (w * k + (k - 1) * 2)) / 2;
      chart.series.forEach((s, j) => {
        const v = s.values[i];
        if (v <= 0) return;
        const h = Math.max(1, y(0) - y(v));
        out += `<path d="${barPath(start + j * (w + 2), y(v), w, h, 4)}" fill="${colors[j % colors.length]}"/>`;
      });
    }
    // Hover target: the whole day's column (bigger than the bars)
    const lines = chart.series.map((s) => `${s.name}: ${chartValue(s.values[i], chart.unit)}`).join("\n");
    out += `<rect x="${gx}" y="${top}" width="${groupW}" height="${plotH}" class="hit" ${tipAttr(label + "\n" + lines)}/>`;
  });
  return `<svg viewBox="0 0 ${W} ${H}" class="chart-svg" role="img" aria-label="${chartSafe(chart.title)}">${out}</svg>`;
}

// Bars: one row per label, one series (drawn with HTML so long labels wrap nicely)
function barsHtml(chart, colors) {
  const values = chart.series[0].values;
  const max = Math.max(...values, 1);
  return `<div class="chart-bars">${chart.labels.map((label, i) => `
    <div class="chart-bar" ${tipAttr(label + "\n" + chartValue(values[i], chart.unit) + (chart.unit === "%" ? "" : " " + chart.unit))}>
      <span class="chart-bar-label">${chartSafe(label)}</span>
      <span class="chart-bar-track">${values[i] > 0
        ? `<b style="width:${Math.max(2, (values[i] / (chart.unit === "%" ? 100 : max)) * 100)}%;background:${colors[0]}"></b>` : ""}</span>
      <strong>${chartValue(values[i], chart.unit)}</strong>
    </div>`).join("")}</div>`;
}

// Donut: the parts of a whole, with the total in the middle
function donutHtml(chart, colors) {
  const values = chart.series[0].values;
  const total = values.reduce((a, b) => a + b, 0);
  const R = 52, C = 2 * Math.PI * R;
  let offset = 0, arcs = "";
  const shown = values.filter((v) => v > 0).length;
  values.forEach((v, i) => {
    if (v <= 0) return;
    const len = (v / total) * C;
    const gap = shown > 1 ? Math.min(2, len / 2) : 0;   // a 2px gap between parts
    arcs += `<circle cx="70" cy="70" r="${R}" fill="none" stroke="${colors[i % colors.length]}" stroke-width="20"
      stroke-dasharray="${len - gap} ${C - len + gap}" stroke-dashoffset="${-offset}" transform="rotate(-90 70 70)"
      ${tipAttr(chart.labels[i] + "\n" + chartValue(v, chart.unit) + (chart.unit === "৳" ? "" : " " + chart.unit) + " · " + Math.round((v / total) * 100) + "%")} class="arc"/>`;
    offset += len;
  });
  const centre = chart.unit === "৳" ? chartValue(total, "৳") : chartValue(total, "");
  const centreSize = centre.length > 8 ? 12 : centre.length > 5 ? 14 : 18;   // long taka amounts must fit the hole
  return `
    <div class="chart-donut">
      <svg viewBox="0 0 140 140" role="img" aria-label="${chartSafe(chart.title)}">
        ${arcs}
        <text x="70" y="72" class="donut-total" text-anchor="middle" style="font-size:${centreSize}px">${centre}</text>
        <text x="70" y="88" class="axis" text-anchor="middle">${chartSafe(chart.unit === "৳" ? "in total" : chart.unit)}</text>
      </svg>
      <ul class="donut-legend">${chart.labels.map((label, i) => `
        <li><i style="background:${colors[i % colors.length]}"></i><span>${chartSafe(label)}</span>
          <strong>${chartValue(values[i], chart.unit)}</strong><small>${total ? Math.round((values[i] / total) * 100) : 0}%</small></li>`).join("")}
      </ul>
    </div>`;
}

function chartHtml(chart) {
  const colors = CHART_COLORS[chart.palette] || CHART_COLORS.single;
  const empty = chart.series.every((s) => s.values.every((v) => !v));
  let body;
  if (empty) body = `<p class="dash-empty chart-empty">${chartSafe(chart.emptyText)}</p>`;
  else if (chart.type === "donut") body = donutHtml(chart, colors);
  else if (chart.type === "bars") body = barsHtml(chart, colors);
  else body = legendHtml(chart, colors) + columnsSvg(chart, colors);
  return `
    <section class="dash-card chart-card">
      <h3><span>${chartSafe(chart.title)}<small class="chart-note">${chartSafe(chart.note)}</small></span>
        ${chart.link ? `<a href="${chartSafe(chart.link)}">Open →</a>` : ""}</h3>
      ${body}
      ${empty ? "" : tableHtml(chart)}
    </section>`;
}

// One tooltip for every chart: follows the mouse over anything with data-tip
const chartTip = document.createElement("div");
chartTip.className = "chart-tip";
chartTip.hidden = true;
document.body.appendChild(chartTip);
document.addEventListener("mousemove", (event) => {
  const target = event.target.closest("[data-tip]");
  if (!target) { chartTip.hidden = true; return; }
  const [head, ...rest] = target.dataset.tip.split("\n");
  chartTip.innerHTML = `<strong>${chartSafe(head)}</strong>${rest.map((line) => `<span>${chartSafe(line)}</span>`).join("")}`;
  chartTip.hidden = false;
  const x = Math.min(event.clientX + 14, window.innerWidth - chartTip.offsetWidth - 8);
  chartTip.style.left = x + "px";
  chartTip.style.top = event.clientY + 14 + "px";
});

