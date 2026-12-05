// ClassicAPI documentation viewer. Reads api.json, which the in-game console
// command `ExportAPIDocumentation` writes: an array of systems in Blizzard's
// APIDocumentation shape (the tables C_APIDocumentation.GetSystem returns).
// Names are shown the way the in-game /classicapi browser shows them
// (src/embed/AddOns/!!!ClassicAPI/APIDocumentation).
'use strict';

const REPO_DOCS = 'https://github.com/brues-code/ClassicAPI/tree/master/docs/api';
const MAX_RESULTS = 200;

const state = {
  systems: [],
  bySystem: new Map(), // system Name -> system
  tables: new Map(),   // Structure / Enumeration / Constants Name -> { system, table }
  items: [],           // search index
};

const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
// An empty Lua table serializes as [], and a missing list is absent.
const list = (v) => (Array.isArray(v) ? v : []);
const docs = (o) => list(o.Documentation);

// ---- Names, as the in-game browser prints them ----------------------------------

const isOptional = (f) => f.Default !== undefined || f.Nilable;
const fieldArg = (f) => (isOptional(f) ? 'optional ' : '') + f.Name;
const functionName = (sys, fn) => (sys.Namespace ? sys.Namespace + '.' : '') + fn.Name;
const tableName = (t) => (t.Type === 'Enumeration' ? 'Enum.' + t.Name : t.Name);
const eventName = (sys, ev) => 'Event.' + sys.Name + '.' + ev.Name;

const ENVIRONMENT = { All: 'In game and on the login screen', Game: 'In game', Glue: 'Login screen only' };

function href(system, kind, name) {
  return '#/' + encodeURIComponent(system) + (kind ? '/' + kind + '/' + encodeURIComponent(name) : '');
}
const anchorId = (kind, name) => kind + '-' + name;
const count = (sys) => list(sys.Functions).length + list(sys.Events).length + list(sys.Tables).length;

// ---- Rendering ----------------------------------------------------------------------

function typeHtml(type) {
  const t = state.tables.get(type);
  const code = `<code>${esc(type)}</code>`;
  return t ? `<a href="${href(t.system.Name, 't', t.table.Name)}">${code}</a>` : code;
}

function defaultText(v) {
  return typeof v === 'string' ? JSON.stringify(v) : String(v);
}

function docsHtml(o) {
  return docs(o).map((d) => `<p class="doc">${esc(d)}</p>`).join('');
}

function fieldsTable(caption, fields, numbered) {
  if (!fields.length) return '';
  const rows = fields.map((f, i) => {
    let opt = '';
    if (f.Default !== undefined) opt = `<span class="opt">default ${esc(defaultText(f.Default))}</span>`;
    else if (f.Nilable) opt = '<span class="opt">optional</span>';
    return `<tr>${numbered ? `<td>${i + 1}</td>` : ''}<td class="name"><code>${esc(f.Name)}</code></td>` +
      `<td class="type">${typeHtml(f.Type)}</td><td>${opt}</td><td>${esc(docs(f).join(' '))}</td></tr>`;
  }).join('');
  return `<table class="fields"><caption>${esc(caption)}</caption><thead><tr>${numbered ? '<th>#</th>' : ''}` +
    `<th>Name</th><th>Type</th><th></th><th>Description</th></tr></thead><tbody>${rows}</tbody></table>`;
}

function valuesTable(rows) {
  if (!rows.length) return '';
  return '<table class="fields"><caption>Values</caption><thead><tr><th>Name</th><th>Value</th></tr></thead><tbody>' +
    rows.map(([name, value]) => `<tr><td class="name"><code>${esc(name)}</code></td><td><code>${esc(value)}</code></td></tr>`).join('') +
    '</tbody></table>';
}

function section(kind, cls, sys, name, sigHtml, body) {
  return `<section class="api ${cls}" id="${esc(anchorId(kind, name))}">` +
    `<div class="sig"><a href="${href(sys.Name, kind, name)}">${sigHtml}</a></div>${body}</section>`;
}

function renderFunction(sys, fn) {
  const args = list(fn.Arguments);
  const rets = list(fn.Returns);
  let sig = `${esc(functionName(sys, fn))}(<span class="args">${esc(args.map(fieldArg).join(', '))}</span>)`;
  if (rets.length) sig += ` → <span class="rets">${esc(rets.map(fieldArg).join(', '))}</span>`;
  return section('f', 'function', sys, fn.Name, sig,
    docsHtml(fn) + fieldsTable('Arguments', args, true) + fieldsTable('Returns', rets, true));
}

function renderEvent(sys, ev) {
  return section('e', 'event', sys, ev.Name, esc(ev.LiteralName),
    `<div class="alias">${esc(eventName(sys, ev))}</div>` + docsHtml(ev) + fieldsTable('Payload', list(ev.Payload), true));
}

function renderTable(sys, t) {
  let body = docsHtml(t);
  if (t.Type === 'Enumeration') body += valuesTable(list(t.Fields).map((f) => [f.Name, f.EnumValue]));
  else if (t.Type === 'Constants') body += valuesTable(list(t.Values).map((v) => [v.Name, v.Value]));
  else body += fieldsTable('Fields', list(t.Fields), false);
  return section('t', 'table', sys, t.Name, `${esc(tableName(t))} <span class="opt">${esc(t.Type.toLowerCase())}</span>`, body);
}

function renderSystem(sys) {
  const badges = [];
  if (sys.Namespace) badges.push(`<span class="badge">${esc(sys.Namespace)}</span>`);
  if (sys.Type === 'ScriptObject') badges.push('<span class="badge">Widget API</span>');
  badges.push(`<span class="badge">${esc(ENVIRONMENT[sys.Environment] || sys.Environment)}</span>`);
  const part = (title, items, render) =>
    items.length ? `<h2>${title}</h2>` + items.map((x) => render(sys, x)).join('') : '';
  $('content').innerHTML = `<h1>${esc(sys.Name)}</h1><div class="meta">${badges.join('')}</div>` +
    part('Functions', list(sys.Functions), renderFunction) +
    part('Events', list(sys.Events), renderEvent) +
    part('Tables', list(sys.Tables), renderTable) +
    footer();
}

function renderHome() {
  const fns = state.systems.reduce((n, s) => n + list(s.Functions).length, 0);
  const evs = state.systems.reduce((n, s) => n + list(s.Events).length, 0);
  const tbs = state.systems.reduce((n, s) => n + list(s.Tables).length, 0);
  $('content').innerHTML = '<h1>ClassicAPI API Reference</h1>' +
    `<p class="meta">${state.systems.length} systems · ${fns} functions · ${evs} events · ${tbs} tables</p>` +
    '<p>Every function, event and table ClassicAPI adds to the WoW 1.12.1 Lua environment, with its ' +
    'arguments, return values and types. Pick a system, or search with the box on the left. ' +
    `The long-form reference, with notes and examples, is in <a href="${REPO_DOCS}">docs/api</a>.</p>` +
    '<div class="overview">' +
    state.systems.map((s) => `<a href="${href(s.Name)}">${esc(s.Name)}</a>`).join('') +
    '</div>' + footer();
}

let exportedOn = null;
function footer() {
  return '<footer>Generated from the API descriptions ClassicAPI registers in game' +
    (exportedOn ? `, exported ${esc(exportedOn)}` : '') + '.</footer>';
}

// ---- Sidebar: system list, or search results -------------------------------------------

function renderNav(current) {
  const group = (title, type) => {
    const items = state.systems.filter((s) => s.Type === type);
    if (!items.length) return '';
    return `<h4>${title}</h4><ul>` + items.map((s) =>
      `<li><a href="${href(s.Name)}"${s === current ? ' class="current"' : ''}>${esc(s.Name)}<span class="count">${count(s)}</span></a></li>`
    ).join('') + '</ul>';
  };
  $('nav').innerHTML = group('Systems', 'System') + group('Widget API', 'ScriptObject');
}

function buildIndex() {
  for (const sys of state.systems) {
    const add = (kind, obj, label, names, fields) => {
      const text = [docs(obj).join(' ')].concat(fields.map((f) => f.Name + ' ' + docs(f).join(' '))).join(' ');
      state.items.push({ kind, sys, obj, label, key: names.toLowerCase(), text: text.toLowerCase() });
    };
    for (const fn of list(sys.Functions)) {
      const label = functionName(sys, fn);
      add('f', fn, label, label, list(fn.Arguments).concat(list(fn.Returns)));
    }
    for (const ev of list(sys.Events)) add('e', ev, ev.LiteralName, ev.LiteralName + ' ' + eventName(sys, ev), list(ev.Payload));
    for (const t of list(sys.Tables)) add('t', t, tableName(t), tableName(t), list(t.Fields).concat(list(t.Values)));
  }
}

function search(query) {
  const q = query.trim().toLowerCase();
  const rank = (item) => {
    const i = item.key.indexOf(q);
    if (i >= 0) {
      const tail = item.key.slice(item.key.lastIndexOf('.', i) + 1);
      return tail === q ? 0 : tail.startsWith(q) ? 1 : 2;
    }
    return item.text.includes(q) ? 3 : -1;
  };
  return state.items
    .map((item) => ({ item, r: rank(item) }))
    .filter((x) => x.r >= 0)
    .sort((a, b) => a.r - b.r || a.item.label.localeCompare(b.item.label))
    .map((x) => x.item);
}

const KIND_NAME = { f: 'function', e: 'event', t: 'table' };

function renderResults(query) {
  const results = search(query);
  if (!results.length) {
    $('nav').innerHTML = '<p class="more">No matches.</p>';
    return results;
  }
  $('nav').innerHTML = results.slice(0, MAX_RESULTS).map((x) =>
    `<a class="result" href="${href(x.sys.Name, x.kind, x.obj.Name)}">${esc(x.label)}` +
    `<small>${esc(x.sys.Name)} · ${KIND_NAME[x.kind]}</small></a>`
  ).join('') + (results.length > MAX_RESULTS ? `<p class="more">${results.length - MAX_RESULTS} more; refine the search.</p>` : '');
  return results;
}

// ---- Routing: #/System or #/System/kind/Name ---------------------------------------------

let currentSystem = null;

function route() {
  const parts = location.hash.replace(/^#\/?/, '').split('/').map(decodeURIComponent);
  const sys = parts[0] ? state.bySystem.get(parts[0]) : null;
  if (sys !== currentSystem || !sys) {
    currentSystem = sys;
    if (sys) renderSystem(sys);
    else renderHome();
    if (!$('search').value.trim()) renderNav(sys);
  }
  const target = sys && parts[1] && parts[2] ? document.getElementById(anchorId(parts[1], parts[2])) : null;
  document.querySelectorAll('.api.target').forEach((el) => el.classList.remove('target'));
  if (target) {
    target.classList.add('target');
    target.scrollIntoView();
  } else {
    window.scrollTo(0, 0);
  }
}

function wireSearch() {
  const box = $('search');
  box.addEventListener('input', () => {
    if (box.value.trim()) renderResults(box.value);
    else renderNav(currentSystem);
  });
  box.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      const first = $('nav').querySelector('a');
      if (first) location.hash = first.getAttribute('href');
    } else if (e.key === 'Escape') {
      box.value = '';
      renderNav(currentSystem);
    }
  });
  document.addEventListener('keydown', (e) => {
    if (e.key === '/' && document.activeElement !== box) {
      e.preventDefault();
      box.focus();
    }
  });
}

async function main() {
  try {
    const res = await fetch('api.json');
    if (!res.ok) throw new Error('api.json: HTTP ' + res.status);
    state.systems = await res.json();
  } catch (err) {
    $('content').innerHTML = `<p class="status">Could not load the API data (${esc(err.message)}).</p>`;
    return;
  }
  for (const sys of state.systems) {
    state.bySystem.set(sys.Name, sys);
    for (const t of list(sys.Tables)) state.tables.set(t.Name, { system: sys, table: t });
  }
  buildIndex();
  // meta.json is written by the Pages build (the date api.json last changed); absent locally.
  try {
    const meta = await fetch('meta.json');
    if (meta.ok) exportedOn = (await meta.json()).exported || null;
  } catch (_) { /* optional */ }
  wireSearch();
  window.addEventListener('hashchange', route);
  route();
}

main();
