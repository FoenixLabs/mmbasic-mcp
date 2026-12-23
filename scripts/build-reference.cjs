const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");
const { Marked, Renderer } = require("marked");

let srcDir = path.resolve(__dirname, "../references/manual");
let workDir = path.resolve(__dirname, "../build/manual");
let outPdf = path.resolve(__dirname, "../output/pdf/MMBasic-Language-Reference-Foenix-MCP.pdf");
let samplesOnly = false;
for (let i = 2; i < process.argv.length; i++) {
  const arg = process.argv[i];
  if (arg === "--samples-only") samplesOnly = true;
  else if (arg === "--src") srcDir = path.resolve(process.argv[++i]);
  else if (arg === "--work") workDir = path.resolve(process.argv[++i]);
  else outPdf = path.resolve(arg);
}
const read = filename => fs.readFileSync(path.join(srcDir, filename), "utf8");
const styleHref = pathToFileURL(path.join(srcDir, "style.css")).href;
const h = text => String(text).replace(/[&<>"']/g, char => (
  { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[char]
));
const slug = text => text.toLowerCase().replaceAll("$", "-s").replace(/[^a-z0-9]+/g, "-").replace(/-$/, "");
const renderer = new Renderer();
const pattern = /("[^"\r\n]*")|('[^\r\n]*)|\b(OPTION|CONST|DIM|PRINT|OPEN|FOR|TO|STEP|NEXT|END|IF|THEN|ELSEIF|ELSE|ENDIF|SELECT|CASE|CLOSE|DO|WHILE|LOOP|AS|READ|DATA|RESTORE|LET|RETURN|GOSUB|GOTO|FUNCTION|SUB|ON|ERROR|QUIT|PAUSE|TIMER|SAVE|LOAD|NEW|APPEND|REM|RANDOMIZE|FM|CHAIN|PLAY|TYPE|LENGTH|LIST|LOCAL|STATIC|INC|SORT|REDIM|PRESERVE|BOUND|LONGSTRING|LINPUT|LMID|AND|OR|XOR|MOD|POKE|TRACE|FILES|CLS|CHDIR|COLOR|COLOUR|SEEK|MODE|PAGE|FRAMEBUFFER|BLIT|PALETTE|PIXEL|LINE|BOX|CIRCLE|TRIANGLE|TEXT|TILEMAP|LAYER|SPRITE|RANDOM|SOCKET|ACCEPT)\b/gi;
const renderCode = (text, lang) => {
  let result = "";
  let offset = 0;
  if (lang === "basic") {
    for (const match of text.matchAll(pattern)) {
      result += h(text.slice(offset, match.index));
      const className = match[1] ? "string" : match[2] ? "comment" : "keyword";
      result += '<span class="' + className + '">' + h(match[0]) + "</span>";
      offset = match.index + match[0].length;
    }
  }
  return "<pre><code>" + result + h(text.slice(offset)) + "</code></pre>\n";
};
renderer.code = ({ text, lang }) => renderCode(text, lang);
const md = new Marked({ renderer, gfm: true, breaks: false });
const old = new Map([...read("previous.md").matchAll(/^<!--page ([\w-]+)-->\s*^# ([^\n]+)\n([\s\S]*?)(?=^<!--page|$\n?(?![\s\S]))/gm)]
  .map(([, id, title, body]) => [id, { title: title.replace(/^(?:\d+|Appendix [A-Z]) \| /, ""), body }]));
const fragments = ["program-data.ref", "flow-storage.ref", "numbers-text.ref", "buffers-system.ref", "audio.ref", "graphics.ref", "networking.ref"];
const topics = new Map();
const registry = { C: new Map(), F: new Map() };
for (const filename of fragments) {
  const pieces = read(filename).split(/^@@ ([\w-]+) \| (.+)\r?$/m);
  for (let i = 1; i < pieces.length; i += 3) {
    const [id, title, body] = pieces.slice(i, i + 3);
    const entries = body.trim().split(/(?=^@ [CFX] )/m).map((block, index) => {
      const [head, ...lines] = block.trimEnd().split("\n");
      const [, role, names, syntax, summary] = head.match(/^@ ([CFX]) (.*?) \| (.*) \| (.*)$/);
      const aliases = names.split(", ");
      const ids = aliases.map(alias => (role === "C" ? "cmd-" : role === "F" ? "fn-" : "form-") + slug(alias));
      const examples = lines.join("\n").split(/^= /m);
      const usage = examples.shift().trim();
      if (!usage || !examples.length) throw new Error("Missing usage or example " + names);
      const samples = examples.map(example => {
        const [label, ...contents] = example.trimEnd().split("\n");
        const result = contents.findIndex(line => line.startsWith("~ "));
        const basic = contents.slice(0, result < 0 ? contents.length : result).join("\n").trimEnd();
        if (!basic.trim()) throw new Error("Empty example " + names);
        return { label, basic, result: result < 0 ? "" : contents.slice(result).join("\n").replace(/^~ /, "") };
      });
      const disambiguate = ["DATE$", "TIME$", "TIMER", "PEER$"].includes(aliases[0]);
      const label = disambiguate ? '<span class="continued">' + (
        aliases[0] === "PEER$"
          ? (role === "C" ? "target update" : "query")
          : (role === "C" ? "assignment" : "read-only value")
      ) + "</span>" : "";
      const title = aliases.map(h).join(", ") + label;
      const allAnchors = ids.slice(1).map(anchor => '<span id="' + anchor + '"></span>').join("");
      const html = '<article class="ref-entry" id="' + ids[0] + '">' + allAnchors + "<h2>" + title + "</h2>" + md.parse(usage) +
        samples.map(sample => '<p class="example-label">' + h(sample.label) + "</p>" +
          renderCode(sample.basic, "basic") + (sample.result === "" ? "" : md.parse(sample.result))).join("") + "</article>";
      const entry = { aliases, ids, role, topic: id, syntax, summary, html, samples };
      if (registry[role]) {
        for (const [i, alias] of aliases.entries()) {
          if (registry[role].has(alias)) throw new Error("Duplicate " + role + " token " + alias);
          registry[role].set(alias, { entry, anchor: ids[i] });
        }
      }
      return entry;
    });
    topics.set(id, { id, title, entries });
  }
}
const inventory = JSON.parse(read("inventory.json"));
for (const [role, expected] of [["C", inventory.command], ["F", inventory.token]]) {
  const missing = Object.keys(expected).filter(name => !registry[role].has(name));
  const extras = [...registry[role].keys()].filter(name => !(name in expected));
  if (missing.length || extras.length) throw new Error(JSON.stringify({ role, missing, extras }));
}

const chapters = [
  { id: "start", n: "1", title: "Getting started", sequence: ["start", "runtime", "language", "expressions"], toc: ["runtime", "language", "expressions"] },
  { id: "editor", n: "2", title: "Programs and editing", sequence: ["editor", "editor-keys", "editor-files", "entry", "program-files", "execute", "launch-arguments", "chain"], toc: ["editor-files", "entry", "execute"] },
  { id: "variables", n: "3", title: "Variables, arrays and records", sequence: ["declarations", "array-tools", "array-operations", "array-resizing", "sort", "records-ref", "records", "record-arrays", "literal-data"], toc: ["declarations", "array-tools", "records-ref"] },
  { id: "control-flow", n: "4", title: "Control flow and routines", sequence: ["decisions", "loops", "branches", "user-routines", "diagnostic"], toc: ["decisions", "loops", "user-routines"] },
  { id: "storage", n: "5", title: "Files, streams and networking", sequence: ["file-manager", "file-manager-ref", "file-manager-usage", "directories", "disk-changes", "text-io", "numbered-streams", "file-io", "uart", "networking", "networking-tcp-loops", "networking-udp", "networking-events", "networking-events-client", "networking-ref"], toc: ["file-manager-ref", "numbered-streams", "uart", "networking", "networking-ref"] },
  { id: "numbers", n: "6", title: "Numbers and conversions", sequence: ["numeric-order", "angle-units", "numeric-eval", "base-conversions"], toc: ["angle-units", "numeric-eval", "base-conversions"] },
  { id: "text", n: "7", title: "Text and byte buffers", sequence: ["string-basics", "string-parts", "binary", "long-buffer", "long-slices", "long-functions", "long-transfer", "longstring-io"], toc: ["string-parts", "long-buffer", "long-transfer"] },
  { id: "console-hardware", n: "8", title: "Console, clock and hardware", sequence: ["console-display", "fonts", "rtc", "timing", "system-info", "access", "platform"], toc: ["console-display", "timing", "platform"] },
  { id: "sound", n: "9", title: "Audio playback", sequence: ["audio-sources", "audio-transport"], toc: ["audio-transport"] },
  { id: "graphics", n: "10", title: "Graphics and game layers", sequence: ["graphics-modes", "graphics-drawing", "graphics-images", "graphics-game", "graphics-hardware"], toc: ["graphics-drawing", "graphics-images", "graphics-game"] },
  { id: "limits", n: "A", title: "Limits and troubleshooting", sequence: ["limits"], toc: [] },
  { id: "provenance", n: "B", title: "References and attribution", sequence: ["provenance"], toc: [] },
  { id: "compatibility", n: "C", title: "Cross-port compatibility", sequence: ["compatibility"], toc: [] },
  { id: "command-index", n: "D", title: "Command index", sequence: ["command-index"], toc: [] },
  { id: "function-index", n: "E", title: "Function and value index", sequence: ["function-index"], toc: [] },
];
const replacedLinks = new Map([
  ["arrays", "declarations"], ["data-errors", "diagnostic"], ["display-tools", "rtc"], ["fs-management", "disk-changes"],
  ["longstring-edit", "long-slices"], ["longstring-use", "long-buffer"],
]);
const removeTables = new Set(["chain", "sort", "records"]);
for (const [id, item] of old) {
  if (removeTables.has(id)) item.body = item.body.split("\n").filter(line => !line.startsWith("|")).join("\n");
  item.body = item.body.replace(/\]\(#([\w-]+)\)/g, (link, id) => replacedLinks.has(id) ? "](#" + replacedLinks.get(id) + ")" : link);
}
old.get("editor").body = old.get("editor").body.replace(/\n\| Syntax \| Action \|\n(?:\|[^\n]*\n)+/, "\n");
old.get("provenance").body = old.get("provenance").body.replace(/## Revision record[\s\S]*?(?=## Attribution and license)/, "")
  .replace("[alphabetical index](#index)", "[command index](#command-index), [function and value index](#function-index)");
old.get("platform").body = old.get("platform").body.replace(/## MCP timing[\s\S]*?(?=## Board interfaces)/, "");
old.get("start").body = old.get("start").body.replace("## Build from source",
  "## Using this reference\n\nEach reference topic starts with a syntax summary, followed by usage and BASIC examples. Syntax in brackets is optional. Use the [contents](#contents), [command index](#command-index), or [function and value index](#function-index) to find a topic. Run examples independently unless the text calls for an earlier file or program.\n\n## Build from source");
const buildStart = old.get("start").body.indexOf("## Build from source");
old.get("start").body = old.get("start").body.slice(0, buildStart) +
  "## Building from source\n\nRun `make` for both ports, or `make mcp-gen1` or `make mcp-gen2` for one. The default build uses GCC 15.2.0 from the Foenix MCP SDK, with 68040/68060-compatible code and 68060 scheduling. Set `SDK=/path/to/sdk` for a custom install. The binaries, distribution ZIPs, ELF files and maps go under `build/`.\n";
const footer = number => '<footer class="footer"><span>MMBasic for Foenix/MCP · Version 1.0</span><b>' + number + "</b></footer>";
const cover = '<section class="sheet cover" id="cover"><div class="cover-content"><div class="cover-brand">MMBasic for Foenix/MCP</div>' +
  '<h1 class="cover-title">Language Reference</h1>' +
  '<p class="cover-description">A guide to writing, editing and running BASIC on the A2560K K25 and A2560Me, with syntax and worked examples for commands, functions and read-only values.</p>' +
  '<dl class="cover-meta"><dt>Document version</dt><dd>1.0</dd><dt>Language base</dt><dd>MMBasic 5.05.05</dd><dt>Date</dt><dd>2026-12-12</dd><dt>Build targets</dt><dd>mcp-gen1 · mcp-gen2</dd></dl>' +
  '<p class="cover-credit">Foenix/MCP edition of the language reference. Adapted from Geoff Graham’s <em>MMBasic Language Manual</em>, version 4.5.<br>Copyright 2011–2021 Geoff Graham. All Rights Reserved.<br>Foenix/MCP port Copyright 2026–2027 Jesus Garcia.</p></div></section>';
const names = new Set(["command-index", "function-index"]);
const pageIds = new Map();
const num = letter => '<span class="num">' + h(letter) + "</span>";
const sectionNote = chapter => '<div class="chapter-name">' + h(chapter.n + " · " + chapter.title) + "</div>";
const heading = (chapter, title, flags) => (!flags.open && !flags.lookup ? sectionNote(chapter) : "") +
  "<h1>" + (flags.open ? num(chapter.n) : "") + h(title) + (flags.continued ? '<span class="continued">continued</span>' : "") + "</h1>";
const summary = topic => '<div class="ref-summary"><table><thead><tr><th scope="col">Syntax</th><th scope="col">Use</th></tr></thead><tbody>' +
  topic.entries.map(entry => "<tr><td>" + entry.syntax.split(/; (?=[A-Z?])/).map(form =>
    '<div class="syntax-line"><a href="#' + entry.ids[0] + '" aria-label="' + h(entry.aliases[0] + " usage") + '"><code>' +
    h(form) + "</code></a></div>").join("") + "</td><td>" + h(entry.summary) + "</td></tr>").join("") + "</tbody></table></div>";
// Syntax uses an explicit separator only between forms. A PRINT semicolon stays in its form.
const useCards = entries => '<div class="ref-entries">' + entries.map(entry => entry.html).join("") + "</div>";
const subtitle = title => '<p class="chapter-subtitle">' + h(title) + "</p>";
const refPage = (chapter, topic, selection, { open = false, first = false, id = topic.id, measure = "" } = {}) => ({
  id, chapter, title: topic.title, className: "topic" + (open ? "" : " continuation"), topic, entries: selection,
  content: heading(chapter, open ? chapter.title : topic.title, { open, continued: !first }) + (open ? subtitle(topic.title) : "") +
    '<div class="reference-layout" data-measure="' + measure + '">' + (first ? summary(topic) : "") +
    useCards(selection) + "</div>",
});
const guidePage = (chapter, id, open) => {
  if (names.has(id)) return { id, chapter, title: chapter.title, className: "lookup", entries: [], lookup: id };
  const item = old.get(id);
  if (!item) throw new Error("Unknown page " + id);
  const title = open ? chapter.title : item.title;
  return { id, chapter, title, className: open ? "guide" : "guide continuation", entries: [],
    content: heading(chapter, title, { open }) + (open && id === "file-manager" ? subtitle(item.title) : "") + md.parse(item.body) };
};
const htmlSheet = (p, number) => '<section class="sheet ' + p.className + '" id="' + p.id + '"><main>' +
  p.content + "</main>" + footer(number) + "</section>";
const addFollowing = (first, later) => ({
  ...first,
  content: first.content + '<section class="following-section ' + later.className + '" id="' + later.id + '">' + later.content + "</section>",
  parts: [first, later],
});
const htmlDoc = contents => '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>MMBasic Language Reference for Foenix/MCP</title><link rel="stylesheet" href="' + styleHref + '"></head><body>' + contents + "</body></html>";
const slots = (chapter, topic) => [
  refPage(chapter, topic, topic.entries, { open: chapter.sequence[0] === topic.id, first: true, measure: topic.id + "-first" }),
  refPage(chapter, topic, topic.entries, { id: topic.id + "-measure", measure: topic.id + "-continuation" }),
];
function paginate(chapter, topic, sizes) {
  const result = [];
  const [first, next] = [sizes[topic.id + "-first"], sizes[topic.id + "-continuation"]];
  let i = 0;
  while (i < topic.entries.length) {
    const initial = i === 0;
    const { available, cards, gap } = initial ? first : next;
    let count = 0;
    let used = 0;
    while (i + count < topic.entries.length) {
      const height = cards[i + count] + (count ? gap : 0);
      if (count && used + height > available) break;
      if (!count && height > available) {
        if (initial) break;
        throw new Error("Oversized entry " + topic.entries[i].aliases[0]);
      }
      used += height;
      count++;
    }
    if (!count && initial) {
      result.push(refPage(chapter, topic, [], { open: chapter.sequence[0] === topic.id, first: true, id: topic.id }));
      Object.assign(first, next);
      continue;
    }
        const pageFirst = result.length === 0;
    result.push(refPage(chapter, topic, topic.entries.slice(i, i + count), {
      open: pageFirst && chapter.sequence[0] === topic.id,
      first: pageFirst,
      id: pageFirst ? topic.id : topic.id + "-" + (result.length + 1),
    }));
    i += count;
  }
  return result;
}
function indexContent(p, anchorPages) {
  const code = p.id === "command-index" ? "C" : "F";
  const other = code === "C" ? "function-index" : "command-index";
  const intro = code === "C" ? "Look up a statement or keyword spelling. The page number points to its syntax topic’s detailed example." :
    "Look up an expression function or read-only value. Entries such as <code>TIMER</code> also have a write form in the command index.";
  const links = [...registry[code]].sort(([a], [b]) => a < b ? -1 : a > b ? 1 : 0).map(([name, target]) =>
    '<a href="#' + target.anchor + '">' + h(name) + "<span>" + anchorPages.get(target.anchor) + "</span></a>");
  return heading(p.chapter, p.title, { open: true, lookup: true }) + "<p>" + intro + "</p>" +
    '<p><a href="#' + other + '">' + (code === "C" ? "Function and value index" : "Command index") + "</a></p>" +
    '<div class="index-grid" style="--rows:' + Math.ceil(links.length / 4) + '">' + links.join("") + "</div>";
}
function contents() {
  return '<section class="sheet toc" id="contents"><main><h1>Contents</h1>' +
    '<p class="toc-guide">Read the chapters in order, choose a subject, or find a name in either alphabetical index.</p>' +
    chapters.map(chapter => {
      const start = pageIds.get(chapter.sequence[0]);
      const prefix = /^[A-Z]$/.test(chapter.n) ? "Appendix " + chapter.n + " · " : "";
      return '<a class="toc-row" href="#' + chapter.id + '"><span class="chapter">' + chapter.n + "</span><span>" +
        h(prefix + chapter.title) + '</span><span class="pn">' + start.number + "</span></a>" +
        (chapter.toc.length ? '<div class="toc-sub">' + chapter.toc.map(id => {
          const page = pageIds.get(id);
          return '<a href="#' + id + '">' + h(page.title) + " · " + page.number + "</a>";
        }).join("") + "</div>" : "");
    }).join("") + "</main>" + footer(2) + "</section>";
}
async function main() {
  fs.mkdirSync(workDir, { recursive: true });
  fs.writeFileSync(path.join(workDir, "samples.json"), JSON.stringify([...topics.values()].flatMap(
    topic => topic.entries.map(({ aliases, role, samples }) => ({ topic: topic.id, aliases, role, samples }))), null, 2));
  if (samplesOnly) return;
  const executablePath = process.env.CHROMIUM_PATH || (fs.existsSync("/usr/bin/chromium") ? "/usr/bin/chromium" : undefined);
  const browser = await chromium.launch({...(executablePath ? { executablePath } : {}), headless:true, args:["--no-sandbox","--disable-dev-shm-usage"]});
  const load = async (page, name, body) => {
    const filename = path.join(workDir, name);
    fs.writeFileSync(filename, htmlDoc(body));
    await page.goto(pathToFileURL(filename).href);
    await page.evaluate(() => document.fonts.ready);
  };
  try {
    const page = await browser.newPage({viewport:{width:794,height:1123}});
    const probes = chapters.flatMap(chapter => chapter.sequence.flatMap(
      id => topics.has(id) ? slots(chapter, topics.get(id)) : []));
    await load(page, "measure.html", probes.map(p => htmlSheet(p, 0)).join(""));
    const sizes = await page.evaluate(() => Object.fromEntries([...document.querySelectorAll("[data-measure]")].map(layout => {
      const entries = layout.querySelector(".ref-entries");
      const children = [...entries.children];
      const foot = layout.closest(".sheet").querySelector("footer");
      const borderDelta = children.length > 1 ? parseFloat(getComputedStyle(children[1]).paddingTop) +
        parseFloat(getComputedStyle(children[1]).borderTopWidth) : 0;
      const cards = children.map((card, i) => card.getBoundingClientRect().height - (i ? borderDelta : 0));
      return [layout.dataset.measure, {
        available: foot.getBoundingClientRect().top - entries.getBoundingClientRect().top - 43,
        cards, borderDelta, gap: parseFloat(getComputedStyle(entries).rowGap),
      }];
    })));
    // Each non-leading card has the same top rule and spacing as the second card.
    for (const size of Object.values(sizes)) size.gap += size.borderDelta;
    for (const size of Object.values(sizes)) size.borderDelta = 0;
    const standalone = chapters.flatMap(chapter => chapter.sequence.flatMap((id, i) =>
      topics.has(id) ? paginate(chapter, topics.get(id), sizes) : guidePage(chapter, id, i === 0)));
    for (const chapter of chapters) {
      const first = standalone.find(p => p.id === chapter.sequence[0]);
      if (first.id !== chapter.id) first.content = '<span id="' + chapter.id + '"></span>' + first.content;
    }
    const pairs = new Map();
    for (const [i, first] of standalone.entries()) {
      const later = standalone[i + 1];
      if (later?.chapter === first.chapter && !(first.topic && first.topic === later.topic))
        pairs.set(i, addFollowing(first, later));
    }
    await load(page, "merge.html", [...pairs].map(([i, p]) => htmlSheet({ ...p, id: "merge-" + i }, 0)).join(""));
    const mergeable = new Set(await page.evaluate(() => [...document.querySelectorAll("main")].filter(main => {
      const foot = main.parentElement.querySelector("footer").getBoundingClientRect();
      return foot.top - main.getBoundingClientRect().bottom >= 37 && main.scrollWidth - main.clientWidth <= 2;
    }).map(main => Number(main.parentElement.id.split("-").at(-1)))));
    const pages = [];
    for (let i = 0; i < standalone.length; i++) {
      pages.push(mergeable.has(i) ? pairs.get(i++) : standalone[i]);
    }
    const anchorPages = new Map();
    pages.forEach((p, i) => {
      p.number = i + 3;
      for (const part of p.parts ?? [p]) {
        pageIds.set(part.id, { ...part, number: p.number });
        for (const entry of part.entries) for (const anchor of entry.ids) anchorPages.set(anchor, p.number);
      }
    });
    for (const p of pages) if (p.lookup) p.content = indexContent(p, anchorPages);
    await load(page, "reference.html", cover + contents() + pages.map(p => htmlSheet(p, p.number)).join(""));
    const check = await page.evaluate(() => {
      const ids = [...document.querySelectorAll("[id]")].map(node => node.id);
      const dup = ids.filter((id, i) => ids.indexOf(id) !== i);
      const links = [...document.querySelectorAll('a[href^="#"]')];
      const broken = [...new Set(links.map(link => link.hash.slice(1)).filter(id => !ids.includes(id)))];
      const gaps = [...document.querySelectorAll(".sheet main")].map(main => [
        main.parentElement.id,
        Math.round(main.parentElement.querySelector("footer").getBoundingClientRect().top - main.getBoundingClientRect().bottom),
        Math.round(main.scrollWidth - main.clientWidth),
      ]);
      return { dup, broken, gaps };
    });
    fs.writeFileSync(path.join(workDir, "layout.json"), JSON.stringify({ ...check, pages: pages.map(({ id, title, number }) => ({ id, title, number })) }, null, 2));
    const overflows = check.gaps.filter(([, gap, width]) => gap < 24 || width > 2);
    if (check.dup.length || check.broken.length || overflows.length) throw new Error(JSON.stringify({ ...check, gaps: overflows }));
    fs.mkdirSync(path.dirname(outPdf), { recursive: true });
    await page.pdf({path: outPdf, preferCSSPageSize: true, printBackground: true, tagged: true, outline: true});
    console.log(`Rendered ${pages.length + 2} pages, ${registry.C.size} command spellings, ${registry.F.size} functions/values.`);
  } finally { await browser.close(); }
}
main().catch(error => { console.error(error); process.exitCode = 1; });
