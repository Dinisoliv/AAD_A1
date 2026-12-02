// AAD_A1 presentation: builds presentation/AAD_A1.pptx from presentation/data.json (native, editable charts)
// usage (from the repository root):  python3 presentation/make_data.py && node presentation/build_deck.js
// needs pptxgenjs (npm install pptxgenjs@3.12.0)
const pptxgen = require("pptxgenjs");
const fs = require("fs");
const D = JSON.parse(fs.readFileSync("presentation/data.json", "utf8"));

// ---- look: dark slate + amber ("the hit") + teal; Cambria titles, Calibri body
const COL = { ink: "1B2A34", body: "33424D", mute: "6B7B86", line: "D5DCE1", tint: "F1F4F6", white: "FFFFFF",
              amber: "E8A33D", teal: "2A9D8F", slate: "4B5D67", red: "C8553D", blue: "5B7DB1", grey: "9AA7B0" };
const SERIES = [COL.slate, COL.teal, COL.amber, COL.blue, COL.red];
const W = 13.333, H = 7.5, MX = 0.6;

const pres = new pptxgen();
pres.layout = "LAYOUT_WIDE";
pres.title = "AAD A1: SHA1 hashes ending in 32 zero bits";
pres.theme = { headFontFace: "Cambria", bodyFontFace: "Calibri" };

pres.defineSlideMaster({
  title: "CONTENT", background: { color: COL.white },
  objects: [{ placeholder: { options: { name: "title", type: "title", x: MX, y: 0.35, w: W - 2 * MX, h: 0.8,
              fontFace: "Cambria", fontSize: 30, bold: true, color: COL.ink, valign: "middle", margin: 0 }, text: "" } }],
  slideNumber: { x: W - 1.0, y: H - 0.45, w: 0.5, h: 0.3, fontSize: 10, color: COL.mute, align: "right" },
});
pres.defineSlideMaster({ title: "DARK", background: { color: COL.ink } });

// ---- helpers
const e = (x, d = 2) => (x == null ? "–" : Number(x).toExponential(d).replace("e+", "e"));
const pct = (x, d = 0) => `${(100 * x).toFixed(d)} %`;
const x2 = (x) => `${x.toFixed(2)}×`;
const chartText = { catAxisLabelColor: COL.body, valAxisLabelColor: COL.body, catAxisLabelFontSize: 11, valAxisLabelFontSize: 10,
  catAxisLabelFontFace: "Calibri", valAxisLabelFontFace: "Calibri", dataLabelFontFace: "Calibri", dataLabelFontSize: 10,
  dataLabelColor: COL.body, legendFontFace: "Calibri", legendFontSize: 11, legendColor: COL.body,
  titleFontFace: "Calibri", titleFontSize: 13, titleColor: COL.ink };
const grid = () => ({ valGridLine: { color: COL.line, size: 0.5 }, catGridLine: { style: "none" } });

function slide(title, notes) {
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText(title, { placeholder: "title" });
  if (notes) s.addNotes(notes);
  return s;
}
function text(s, items, opt) {  // items: strings or [boldLead, rest]
  const runs = items.map((it, i) => {
    const last = i === items.length - 1;
    if (Array.isArray(it)) return [{ text: it[0], options: { bold: true } },
                                   { text: it[1], options: { breakLine: !last } }];
    return [{ text: it, options: { breakLine: !last } }];
  }).flat();
  s.addText(runs, Object.assign({ isTextBox: true, fontFace: "Calibri", fontSize: 15, color: COL.body, valign: "top",
    paraSpaceAfter: 8, margin: 0.05 }, opt));
}
function caption(s, t, opt) {
  s.addText(t, Object.assign({ isTextBox: true, fontFace: "Calibri", fontSize: 11, italic: true, color: COL.mute,
    x: MX, y: H - 0.55, w: W - 2 * MX - 0.8, h: 0.35, margin: 0 }, opt));
}
function table(s, head, rows, opt, colW) {
  const hdr = head.map((h) => ({ text: h, options: { bold: true, color: COL.white, fill: { color: COL.slate } } }));
  const body = rows.map((r, i) => r.map((c) => (typeof c === "object" && c !== null && c.text !== undefined ? c
    : { text: String(c), options: { fill: { color: i % 2 ? COL.white : COL.tint } } })));
  s.addTable([hdr, ...body], Object.assign({ fontFace: "Calibri", fontSize: 13, color: COL.body,
    border: { type: "solid", pt: 0.5, color: COL.line }, valign: "middle", margin: 0.06, colW }, opt));
}
function stat(s, x, y, w, big, small, color = COL.amber) {
  s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w, h: 1.25, fill: { color: COL.tint }, line: { color: COL.tint }, rectRadius: 0.08 });
  s.addText(big, { isTextBox: true, x: x + 0.15, y: y + 0.08, w: w - 0.3, h: 0.65, fontFace: "Cambria", fontSize: 28, bold: true, color, margin: 0 });
  s.addText(small, { isTextBox: true, x: x + 0.15, y: y + 0.72, w: w - 0.3, h: 0.45, fontFace: "Calibri", fontSize: 12, color: COL.body, margin: 0, valign: "top" });
}

// =========================================================================================== 0. title
{
  const s = pres.addSlide({ masterName: "DARK" });
  s.addText("c8577147ed9038976bfa23b9fba717f6", { isTextBox: true, x: MX, y: 1.5, w: 9.2, h: 0.6, fontFace: "Courier New", fontSize: 26, color: COL.grey, margin: 0 });
  s.addText("00000000", { isTextBox: true, x: MX + 6.75, y: 1.5, w: 3, h: 0.6, fontFace: "Courier New", fontSize: 26, bold: true, color: COL.amber, margin: 0 });
  s.addText("Finding files whose SHA1 ends in 32 zero bits", { isTextBox: true, x: MX, y: 2.4, w: 11.5, h: 1.6, fontFace: "Cambria", fontSize: 44, bold: true, color: COL.white, margin: 0 });
  s.addText("From one CPU core to GPUs, browsers and phones: speed, energy and what we learned", { isTextBox: true, x: MX, y: 4.05, w: 11.5, h: 0.6, fontFace: "Calibri", fontSize: 20, color: COL.line, margin: 0 });
  s.addText("AAD 2026, assignment A1  ·  Dinis, André, Rafael, Guilherme", { isTextBox: true, x: MX, y: 6.3, w: 11.5, h: 0.5, fontFace: "Calibri", fontSize: 16, color: COL.grey, margin: 0 });
  s.addNotes("The hash on the slide is the SHA1 of our final PPM file (counter 1150101451).");
}

// =========================================================================================== 1. problem and design
{
  const s = slide("The problem and our design",
    "One engine interface for everything: front-ends prepare the job, every engine searches counters, distribution splits the counter range.");
  text(s, [
    ["Goal: ", "change a file so that its SHA1 ends in 32 zero bits, and the file stays valid"],
    ["Cost: ", "about 4.3 billion (2^32) attempts per hit on average"],
    ["Trick: ", "only the last 64-byte chunk changes, so the rest of the hash is computed once"],
  ], { x: MX, y: 1.3, w: W - 2 * MX, h: 1.4 });
  const boxes = [
    { t: "File front-ends", d: "PPM · PDF · PNG · GZIP", c: COL.slate },
    { t: "Job", d: "midstate + last chunk + where the counter digits go", c: COL.slate },
    { t: "Engines", d: "scalar · AVX/AVX2/AVX-512 · NEON · SHA-NI · ARM SHA · OpenMP · CUDA · Metal · WebAssembly", c: COL.teal },
    { t: "Distribution", d: "server + clients · MPI", c: COL.slate },
    { t: "Hit", d: "SHA1 …00000000, file checked", c: COL.amber },
  ];
  const bw = 2.15, gap = 0.33, y = 3.25;
  boxes.forEach((b, i) => {
    const x = MX + i * (bw + gap);
    s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w: bw, h: 2.6, fill: { color: b.c }, line: { color: b.c }, rectRadius: 0.1 });
    s.addText(b.t, { isTextBox: true, x: x + 0.15, y: y + 0.15, w: bw - 0.3, h: 0.6, fontFace: "Cambria", fontSize: 18, bold: true, color: COL.white, margin: 0 });
    s.addText(b.d, { isTextBox: true, x: x + 0.15, y: y + 0.8, w: bw - 0.3, h: 1.7, fontFace: "Calibri", fontSize: 14, color: COL.white, margin: 0, valign: "top" });
    if (i < boxes.length - 1) s.addShape(pres.shapes.RIGHT_TRIANGLE, { x: x + bw + 0.08, y: y + 1.15, w: 0.17, h: 0.3, fill: { color: COL.grey }, line: { color: COL.grey }, rotate: 90 });
  });
  caption(s, "Every engine is checked against the scalar engine by the same tests (search_tests).");
}

// =========================================================================================== 2. deliverables
{
  const s = slide("Deliverables: a 32-bit hit in every format",
    "All four made with omp on the i7-12700H (20 threads). The PDF search starts at 5e9: from 0 it finds the teacher's counter first.");
  table(s, ["File", "Counter", "SHA1", "Checked with"], [
    ["deti_4_2_37_original_final.pdf", "7403127615", "9638c226c330706a88e5354f6e5c90eb00000000", "pdfinfo; only a comment line added"],
    ["example_frame_001_original_final.png", "10817045105", "6abe4da4fab4b2f0562583793bba243b00000000", "every chunk CRC; 0 pixels differ"],
    ["example_frame_001_final.ppm", "1150101451", "c8577147ed9038976bfa23b9fba717f600000000", "bit 0 of 20 colour bytes; opens fine"],
    ["example_frame_001_final.ppm.gz", "11648341971", "b7ae6f2a147d456d68a0bd350531f0f300000000", "gzip -t; zcat output identical"],
  ], { x: MX, y: 1.35, w: W - 2 * MX, fontSize: 12 }, [3.4, 1.3, 4.1, 3.33]);
  text(s, [["Movie (the \"awesome\" item): ", "a 4 s clip, 96 frames, every frame's SHA1 ends in 00000000 (Metal on the Apple M5, about 8 min in total)"]],
    { x: MX, y: 4.6, w: W - 2 * MX, h: 0.8 });
}

// =========================================================================================== 3. file-format tricks
{
  const s = slide("File formats: put the counter as late as possible",
    "SHA1 rounds before the first changing byte are the same for every attempt, so they are computed once. Later digits = fewer rounds per attempt.");
  const x0 = MX + 0.9, y0 = 1.6, cw = (W - MX - x0) / 64;
  s.addText("last 64-byte chunk of the file (byte 0 … 63); coloured = where the 12 counter digits are", { isTextBox: true, x: x0, y: y0 - 0.35, w: 10, h: 0.3, fontFace: "Calibri", fontSize: 12, color: COL.mute, margin: 0 });
  [[16, "PDF", COL.slate], [27, "PNG", COL.teal], [32, "GZIP", COL.amber]].forEach(([b, t, c], k) => {
    const y = y0 + k * 0.4;
    s.addText(t, { isTextBox: true, x: MX, y, w: 0.8, h: 0.3, fontFace: "Calibri", fontSize: 13, bold: true, color: c, margin: 0, valign: "middle" });
    s.addShape(pres.shapes.RECTANGLE, { x: x0, y, w: 64 * cw, h: 0.3, fill: { color: COL.tint }, line: { color: COL.line, width: 0.5 } });
    s.addShape(pres.shapes.RECTANGLE, { x: x0 + b * cw, y, w: 12 * cw, h: 0.3, fill: { color: c }, line: { color: c } });
    s.addText(`byte ${b}`, { isTextBox: true, x: x0 + (b + 12) * cw + 0.1, y, w: 1.2, h: 0.3, fontFace: "Calibri", fontSize: 12, color: c, margin: 0, valign: "middle" });
  });
  text(s, [
    ["PNG: ", "a tEXt chunk before IEND; its CRC is updated with one table entry per changed digit"],
    ["GZIP: ", "an extra, empty member appended; its header comment holds the digits (zcat output unchanged)"],
    ["PDF / PPM: ", "a comment before startxref / the lowest bit of the last colour bytes"],
  ], { x: MX, y: 3.0, w: 6.3, h: 2.5, fontSize: 14 });
  table(s, ["Effect of the tricks", "Before", "After", "Gain"],
    D.late_digits.map((r) => [r.what, e(r.before), e(r.after), "+" + pct(r.after / r.before - 1, 1)]),
    { x: 7.2, y: 3.0, w: W - MX - 7.2 }, [2.6, 0.95, 0.95, 1.03]);
  caption(s, "Attempts per minute.");
}

// =========================================================================================== 4. speed ladder
{
  const s = slide("Speed of every machine (best engine, PPM)",
    "Log scale: each step is 10x. Time per hit = 2^32 attempts / speed. Browser and phone values from docs/group2.md.");
  const L = D.ladder;
  s.addChart(pres.charts.BAR, [{ name: "attempts/min", labels: L.map((r) => r.name), values: L.map((r) => r.apm) }],
    Object.assign({ x: MX, y: 1.25, w: 8.6, h: 5.7, barDir: "bar", chartColors: [COL.teal], valAxisLogScaleBase: 10,
      valAxisMinVal: 1e9, valAxisMaxVal: 1e13, valAxisLabelFormatCode: "0E+0", showValue: true, dataLabelFormatCode: "0.00E+00",
      dataLabelPosition: "outEnd", showLegend: false, showTitle: true, title: "Attempts per minute (log scale)" }, chartText, grid()));
  table(s, ["Machine", "Time per hit"], L.slice().reverse().map((r) => [r.name.replace(/ \(.*\)/, ""),
    r.sec_per_hit < 1 ? `${r.sec_per_hit.toFixed(2)} s` : `${r.sec_per_hit.toFixed(0)} s`]),
    { x: 9.5, y: 1.35, w: W - MX - 9.5, fontSize: 12 }, [2.15, 1.08]);
  caption(s, "From 67 s per hit in a phone browser to 0.1 s on the RTX 4090: about 650x.");
}

// =========================================================================================== 5. one core
{
  const s = slide("One core: SIMD and SHA instructions (PPM)",
    "Best SIMD and best SHA engine per CPU, one core. P-core for hybrid CPUs. The i9-10940X has no SHA instructions.");
  const O = D.one_core;
  const cats = O.cpus.map((c, i) => `${c}\n${O.simd_name[i]} / ${O.sha[i] ? O.sha_name[i] : "no SHA"}`);
  s.addChart(pres.charts.BAR, [
    { name: "scalar", labels: cats, values: O.scalar },
    { name: "best SIMD", labels: cats, values: O.simd },
    { name: "SHA instructions", labels: cats, values: O.sha.map((v) => v || 0) },
  ], Object.assign({ x: MX, y: 1.25, w: 8.4, h: 5.6, barDir: "col", barGrouping: "clustered", chartColors: [COL.grey, COL.teal, COL.amber],
    valAxisLabelFormatCode: "0.0E+0", showLegend: true, legendPos: "t", showTitle: true, title: "Attempts per minute, 1 core" }, chartText, grid()));
  text(s, [
    ["SIMD: ", `AVX2 is ${x2(Math.min(...[0, 1, 2].map((i) => O.simd[i] / O.scalar[i]), O.i9_avx2 / O.scalar[3]))}–${x2(Math.max(...[0, 1, 2].map((i) => O.simd[i] / O.scalar[i]), O.i9_avx2 / O.scalar[3]))} scalar`],
    ["AVX-512 ", `only ${x2(O.simd[3] / O.i9_avx2)} AVX2 (the core clocks down)`],
    ["ARM SHA1 ", `${x2(O.sha[4] / O.simd[4])} NEON on the M5`],
    ["SHA-NI on a P-core ", `loses to AVX2 (${x2(O.sha[0] / O.simd[0])} on the i7-1355U)`],
  ], { x: 9.3, y: 1.5, w: W - MX - 9.3, h: 4.5 });
}

// =========================================================================================== 6. OpenMP scaling
{
  const s = slide("OpenMP scaling (omp, PPM)",
    "Speed-up over 1 thread. Laptops hit their power limit (i7-1355U ~24 W); the i9 scales almost linearly up to its 14 cores, then hyper-threading adds ~15 %.");
  const names = Object.keys(D.scaling);
  const xs = [...new Set(names.flatMap((n) => D.scaling[n].map((p) => p.t)))].sort((a, b) => a - b);
  const data = [{ name: "threads", values: xs }].concat(names.map((n) => ({ name: n,
    values: xs.map((t) => { const p = D.scaling[n].find((q) => q.t === t); return p ? p.speedup : null; }) })));
  s.addChart(pres.charts.SCATTER, data, Object.assign({ x: MX, y: 1.25, w: 8.6, h: 5.6, chartColors: SERIES, lineSize: 2,
    lineDataSymbol: "circle", lineDataSymbolSize: 6, displayBlanksAs: "span", showLegend: true, legendPos: "b",
    valAxisTitle: "speed-up over 1 thread", showValAxisTitle: true, catAxisTitle: "threads", showCatAxisTitle: true,
    valAxisTitleFontSize: 11, catAxisTitleFontSize: 11, valAxisMinVal: 0, catAxisMinVal: 0, catAxisMaxVal: 28 }, chartText, grid()));
  const last = (n) => D.scaling[n][D.scaling[n].length - 1];
  text(s, names.map((n) => [n.replace(/ \(.*/, "") + ": ", `${x2(last(n).speedup)} with ${last(n).t} threads`]),
    { x: 9.5, y: 1.5, w: W - MX - 9.5, h: 3 });
  text(s, ["Hybrid laptops: P-cores first, then slower E-cores and a fixed power budget"], { x: 9.5, y: 4.4, w: W - MX - 9.5, h: 1.5, fontSize: 14 });
}

// =========================================================================================== 7. SHA-NI vs AVX2 per core type
{
  const s = slide("SHA-NI vs AVX2 by core type",
    "P-core: wide AVX2 units, slow SHA unit. E-core: AVX2 split into 128-bit halves, efficient SHA unit. omp_hybrid uses AVX2 on P-cores and SHA-NI on E-cores.");
  const C = D.core_types, cats = C.map((r) => `${r.cpu} ${r.type}`);
  s.addChart(pres.charts.BAR, [{ name: "avx2", labels: cats, values: C.map((r) => r.avx2) },
                               { name: "shani_x2", labels: cats, values: C.map((r) => r.sha) }],
    Object.assign({ x: MX, y: 1.25, w: 6.6, h: 5.6, barDir: "col", barGrouping: "clustered", chartColors: [COL.teal, COL.amber],
      valAxisLabelFormatCode: "0.0E+0", showLegend: true, legendPos: "t", showTitle: true, title: "One core of each type (P, E, LP E-core), attempts/min" }, chartText, grid()));
  table(s, ["All cores, vs omp", "omp_shani", "omp_hybrid", "attempts/J"],
    D.all_cores.map((r) => [r.cpu, x2(r.omp_shani / r.omp), x2(r.omp_hybrid / r.omp), x2(Math.max(r.J_shani, r.J_hybrid) / r.J_omp)]),
    { x: 7.45, y: 1.35, w: W - MX - 7.45, fontSize: 11 }, [1.95, 1.05, 1.15, 1.13]);
  text(s, [
    ["P-core: ", "SHA-NI 0.48–0.85× AVX2"],
    ["E-core: ", "SHA-NI 1.7–3.0× AVX2"],
    ["All cores: ", "up to 1.8× faster and 1.7–2.4× the attempts per joule"],
  ], { x: 7.45, y: 3.6, w: W - MX - 7.45, h: 2.5, fontSize: 14 });
}

// =========================================================================================== 8. formats
{
  const s = slide("Does the file format matter?",
    "Speed of each format relative to PPM, same machine and engine. PDF digits are at byte 16, so SHA-NI and ARM SHA take the generic path. PNG pays for the CRC update.");
  const shade = (r) => (r >= 1.03 ? "CFE8E4" : r <= 0.8 ? "F3C9BF" : r <= 0.95 ? "F8E3C4" : COL.tint);
  const rows = D.formats.map((f) => [f.name].concat(f.rel.map((r) => ({ text: pct(r), options: { fill: { color: shade(r) }, align: "center" } }))));
  table(s, ["Machine, engine", "PPM", "PDF", "PNG", "GZIP"], rows, { x: MX, y: 1.35, w: 8.4 }, [3.6, 1.2, 1.2, 1.2, 1.2]);
  text(s, [
    ["PDF + SHA instructions: ", "the slowest case (67 % on the i7-1355U)"],
    ["PNG: ", "up to −26 %: the chunk CRC changes with every attempt"],
    ["GZIP: ", "≥ PPM everywhere: digits latest in the chunk, no CRC"],
    ["GPUs: ", "within 7 % on every format"],
  ], { x: 9.35, y: 1.45, w: W - MX - 9.35, h: 4.5, fontSize: 14 });
  caption(s, "Green: faster than PPM · amber: 5–20 % slower · red: more than 20 % slower.");
}

// =========================================================================================== 9. CUDA
{
  const s = slide("CUDA on the RTX 4090: tuning and power",
    "Steps measured back to back on the PPM. The biggest step: the changing digits kept as a 128-bit register counter (C window). Power sweep with nvidia-smi -pl, v4 kernel.");
  s.addChart(pres.charts.BAR, [{ name: "attempts/min", labels: D.cuda_steps.map((r) => r[0]), values: D.cuda_steps.map((r) => r[1]) }],
    Object.assign({ x: MX, y: 1.25, w: 6.1, h: 3.9, barDir: "col", chartColors: [COL.teal], valAxisMinVal: 0,
      valAxisLabelFormatCode: "0.0E+0", showValue: true, dataLabelFormatCode: "0.00E+00", dataLabelPosition: "outEnd",
      showLegend: false, showTitle: true, title: "Kernel versions: +40 % in total (attempts/min)" }, chartText, grid()));
  const P = D.power_sweep;
  s.addChart(pres.charts.LINE, [{ name: "speed", labels: P.map((p) => `${p.W} W`), values: P.map((p) => p.speed_pct) },
                                { name: "attempts per joule", labels: P.map((p) => `${p.W} W`), values: P.map((p) => p.J_pct) }],
    Object.assign({ x: 6.9, y: 1.25, w: W - MX - 6.9, h: 3.9, chartColors: [COL.teal, COL.amber], lineSize: 2, lineDataSymbol: "circle",
      lineDataSymbolSize: 6, valAxisMinVal: 60, valAxisMaxVal: 160, showLegend: true, legendPos: "t", showTitle: true,
      title: "Power limit: % of the 450 W result" }, chartText, grid()));
  stat(s, MX, 5.4, 2.9, "96 %", "integer ALU busy (ncu): compute-bound");
  stat(s, MX + 3.1, 5.4, 2.9, "557", "instructions per attempt (PPM)");
  stat(s, MX + 6.2, 5.4, 2.9, "0 %", "memory traffic: all in registers");
  stat(s, MX + 9.3, 5.4, 2.83, "250 W", "85 % of the speed, 1.44× attempts/J", COL.teal);
}

// =========================================================================================== 10. energy
{
  const s = slide("Energy: attempts per joule and joules per hit",
    "PPM. CPU = RAPL package energy, GPU = NVML board energy (the GPU numbers leave out the host CPU). Joules per hit = 2^32 / attempts per joule.");
  const E = D.energy;
  s.addChart(pres.charts.BAR, [{ name: "attempts/J", labels: E.map((r) => `${r.name} (${r.meter})`), values: E.map((r) => r.apj) }],
    Object.assign({ x: MX, y: 1.25, w: 7.4, h: 5.7, barDir: "bar", chartColors: [COL.amber], valAxisLogScaleBase: 10,
      valAxisMinVal: 1e6, valAxisMaxVal: 1e9, valAxisLabelFormatCode: "0E+0", showValue: true, dataLabelFormatCode: "0.0E+00",
      dataLabelPosition: "outEnd", showLegend: false, showTitle: true, title: "Attempts per joule (log scale)" }, chartText, grid()));
  table(s, ["PPM", "Joules per hit"], E.slice().reverse().map((r) => [r.name, r.J_per_hit >= 10 ? r.J_per_hit.toFixed(0) + " J" : r.J_per_hit.toFixed(0) + " J"]),
    { x: 8.3, y: 1.35, w: W - MX - 8.3, fontSize: 11 }, [2.9, 1.53]);
  table(s, ["i7-1355U omp", "attempts/min", "W", "attempts/J"],
    D.power_modes.map((m) => [m.mode, e(m.apm), m.W.toFixed(1), e(m.apj)]), { x: 8.3, y: 5.2, w: W - MX - 8.3, fontSize: 10.5 }, [1.55, 1.05, 0.6, 1.23]);
}

// =========================================================================================== 11. distribution
{
  const s = slide("Distribution: MPI and server + clients",
    "MPI on one machine: rank 0 = cuda, rank 1 = omp (all CPU cores). Both bars of a machine are % of its GPU alone. Server + clients: 2 clients reach 96–99 % of their summed speed.");
  const M = D.mpi, cats = [];
  const gpu = [], cpu = [];
  M.forEach((m) => { cats.push(`${m.machine}\nGPU alone`, `${m.machine}\nMPI GPU + CPU`);
    gpu.push(100, 100 * m.gpu_rank / m.alone); cpu.push(0, 100 * m.cpu_rank / m.alone); });
  s.addChart(pres.charts.BAR, [{ name: "GPU (cuda rank)", labels: cats, values: gpu }, { name: "CPU (omp rank)", labels: cats, values: cpu }],
    Object.assign({ x: MX, y: 1.25, w: 7.6, h: 5.6, barDir: "col", barGrouping: "stacked", chartColors: [COL.teal, COL.amber],
      valAxisMinVal: 0, valAxisMaxVal: 110, valAxisLabelFormatCode: "0", showValue: true, dataLabelFormatCode: "0.0;;;",
      dataLabelPosition: "ctr", showLegend: true, legendPos: "t", showTitle: true, title: "% of the GPU alone (PPM)" }, chartText, grid()));
  M.forEach((m, i) => stat(s, 8.6, 1.4 + i * 1.5, W - MX - 8.6, (m.total / m.alone >= 1 ? "+" : "") + pct(m.total / m.alone - 1, 1),
    `${m.machine}: MPI total vs GPU alone`, m.total >= m.alone ? COL.teal : COL.red));
  stat(s, 8.6, 4.4, W - MX - 8.6, "96–99 %", "server + 2 clients: share of the clients' summed speed (also across 2 real machines)", COL.teal);
  caption(s, "The CPU adds 2–7 % of a GPU, and in the laptop the GPU loses more than that (shared power and cooling).");
}

// =========================================================================================== 12. browser
{
  const s = slide("WebAssembly: the search in a browser and on phones",
    "Same SHA1 code compiled with Emscripten; one Web Worker per core. i7-1355U, Chrome, wasm_simd8. Phones measured with the same page.");
  const B = D.browser_scaling;
  const wl = B.workers.map(String);
  s.addChart(pres.charts.LINE, [{ name: "browser (wasm_simd8)", labels: wl, values: B.apm },
      { name: "native omp, 12 threads", labels: wl, values: B.workers.map(() => B.native_omp) }],
    Object.assign({ x: MX, y: 1.25, w: 6.4, h: 5.6, chartColors: [COL.amber, COL.slate], lineSize: 2, lineDataSymbol: "circle",
      lineDataSymbolSize: 6, valAxisMinVal: 0, valAxisLabelFormatCode: "0.0E+0",
      showLegend: true, legendPos: "t", catAxisTitle: "Web Workers", showCatAxisTitle: true, catAxisTitleFontSize: 11,
      showTitle: true, title: "Attempts/min vs workers (i7-1355U, Chrome)" }, chartText, grid()));
  table(s, ["Browser / phone", "scalar", "SIMD"], D.browsers.map((b) => [b[0], e(b[1]), e(b[2])]),
    { x: 7.3, y: 1.35, w: W - MX - 7.3, fontSize: 12 }, [2.85, 1.3, 1.28]);
  text(s, [
    ["68 % ", "of native omp in the browser; Chrome = Firefox on one core"],
    ["Phones: ", "a 32-bit hit on a Galaxy S24 in 18 s"],
  ], { x: 7.3, y: 4.5, w: W - MX - 7.3, h: 1.6, fontSize: 14 });
}

// =========================================================================================== 13. compilers
{
  const s = slide("Compilers: gcc vs clang, -O2 vs -O3",
    "avx2 on 1 P-core, PPM, 3 x 60 s. The makefile default is gcc -O3. Same C code for every build.");
  const Cm = D.compilers;
  s.addChart(pres.charts.BAR, [{ name: "i7-1355U", labels: Cm.map((r) => r.build), values: Cm.map((r) => r["i7-1355U"]) },
                               { name: "i7-12700H", labels: Cm.map((r) => r.build), values: Cm.map((r) => r["i7-12700H"]) }],
    Object.assign({ x: MX, y: 1.25, w: 7.6, h: 5.6, barDir: "col", barGrouping: "clustered", chartColors: [COL.slate, COL.teal],
      valAxisMinVal: 0, valAxisLabelFormatCode: "0.0E+0",
      showLegend: true, legendPos: "t", showTitle: true, title: "avx2, 1 P-core, attempts/min" }, chartText, grid()));
  const g = (cpu) => Cm[3][cpu] / Cm[1][cpu] - 1;
  stat(s, 8.6, 1.4, W - MX - 8.6, `+${pct(g("i7-1355U"))} / +${pct(g("i7-12700H"))}`, "clang -O3 over the default gcc -O3 (i7-1355U / i7-12700H)", COL.teal);
  stat(s, 8.6, 2.9, W - MX - 8.6, `+${pct(Cm[1]["i7-1355U"] / Cm[0]["i7-1355U"] - 1)}`, "-O3 over -O2 for gcc (i7-1355U); clang gains less");
  text(s, ["Small next to the engine choice: AVX2 alone is 2.5× scalar"], { x: 8.6, y: 4.6, w: W - MX - 8.6, h: 1.2, fontSize: 14 });
}

// =========================================================================================== 14. surprises
{
  const s = slide("Surprises",
    "M5 numbers: medians, started cool (m5-cool) vs inside the 2 h benchmark (m5-perf-ac). omp_armsha left out of the chart: it also has an unexplained slow mode.");
  text(s, [
    ["SHA-NI: ", "0.48× AVX2 on a P-core, 1.74× on an E-core (i7-1355U)"],
    ["AVX-512: ", "only +15 % over AVX2"],
    ["MPI GPU + CPU on one machine: ", "+1.8 % (server), −4.5 % (laptop)"],
    ["Power Saver: ", "0.43× the speed but only +8 % attempts/J"],
    ["iPhone browser: ", "~30× slower than other phones"],
    ["Fanless Apple M5: ", "under hours of load the CPU runs at a fraction of its cool speed"],
  ], { x: MX, y: 1.4, w: 6.1, h: 5.4, fontSize: 15 });
  const Hh = D.m5_heat.filter((r) => !r.engine.startsWith("omp_armsha"));
  s.addChart(pres.charts.BAR, [{ name: "started cool", labels: Hh.map((r) => r.engine), values: Hh.map(() => 100) },
                               { name: "inside a 2 h run", labels: Hh.map((r) => r.engine), values: Hh.map((r) => 100 * r.hot / r.cool) }],
    Object.assign({ x: 7.0, y: 1.25, w: W - MX - 7.0, h: 5.6, barDir: "col", barGrouping: "clustered", chartColors: [COL.grey, COL.red],
      valAxisMinVal: 0, valAxisMaxVal: 110, valAxisLabelFormatCode: "0", showValue: true, dataLabelFormatCode: "0",
      dataLabelPosition: "outEnd", showLegend: true, legendPos: "t", showTitle: true, title: "Apple M5 (MacBook Air, no fan): % of the cool speed" }, chartText, grid()));
}

// =========================================================================================== 15. how the work was done
{
  const s = slide("How the work was done",
    "Design decisions are written down with IDs in docs/ (CU1…, WA1…, SA…, MPA…). docs/activity.md has one row per commit.");
  text(s, [
    ["Defined by us: ", "the tasks and their order (a step-by-step plan per part), every design decision, who does what"],
    ["Done with AI (Claude): ", "mostly writing the code to our specifications, and the tests: every engine checked against scalar (124 checks native, 87 in WebAssembly)"],
    ["Led by us: ", "reviewing the results, re-planning, and every measurement on our own machines"],
  ], { x: MX, y: 1.4, w: 6.0, h: 5.2, fontSize: 15 });
  const Cc = D.commits, wk = Cc.weeks.map((w) => "week " + w.split("W")[1]);
  s.addChart(pres.charts.BAR, Cc.people.map((p) => ({ name: p, labels: wk, values: Cc.counts[p] })),
    Object.assign({ x: 6.9, y: 1.25, w: W - MX - 6.9, h: 5.6, barDir: "col", barGrouping: "stacked", chartColors: SERIES,
      valAxisMinVal: 0, showLegend: true, legendPos: "t", showTitle: true, title: "Commits per week (merges not counted)" }, chartText, grid()));
}

// =========================================================================================== 16. not done
{
  const s = slide("Not done (team decisions)",
    "Team decisions, 2026-12-01.");
  const items = [
    ["MPI on 2 machines", "MPI was measured on one machine only (GPU + CPU)"],
    ["Raspberry Pi", "not done"],
    ["CPU energy on the GPU server", "its RAPL reading is not valid; optional"],
    ["Browser on PDF, PNG, GZIP", "the browser was measured on PPM only"],
  ];
  items.forEach((it, i) => {
    const x = MX + (i % 2) * 6.15, y = 1.5 + Math.floor(i / 2) * 2.3;
    s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w: 5.9, h: 2.0, fill: { color: COL.tint }, line: { color: COL.tint }, rectRadius: 0.08 });
    s.addText(it[0], { isTextBox: true, x: x + 0.25, y: y + 0.2, w: 5.4, h: 0.6, fontFace: "Cambria", fontSize: 20, bold: true, color: COL.ink, margin: 0 });
    s.addText(it[1], { isTextBox: true, x: x + 0.25, y: y + 0.85, w: 5.4, h: 0.9, fontFace: "Calibri", fontSize: 15, color: COL.body, margin: 0, valign: "top" });
  });
}

pres.writeFile({ fileName: "presentation/AAD_A1.pptx" }).then((f) => console.log("written", f));
