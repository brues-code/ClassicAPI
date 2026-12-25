// ClassicAPI documentation viewer. Reads api.json, which the in-game console
// command `ExportAPIDocumentation` writes: an array of systems in Blizzard's
// APIDocumentation shape (the tables C_APIDocumentation.GetSystem returns).
// The same command writes cvars.json beside it, every cvar ClassicAPI adds;
// tools/Update-CVarList.ps1 writes cvar-docs.json, the docs/api section that
// explains each one. Those two make the cvar view (#/CVars). The event view
// (#/Events) lists the events of every system in api.json.
// Names are shown the way the in-game /classicapi browser shows them
// (src/embed/AddOns/!!!ClassicAPI/APIDocumentation).
'use strict';

// Where docs/api is. The Pages build names the repository and branch it
// deployed from in meta.json; without it (served from a checkout) the links
// are relative, since site/ sits beside docs/.
let docsFolder = '../docs/api';
let docsFile = '../docs/api/';
const MAX_RESULTS = 200;

const state = {
  systems: [],
  bySystem: new Map(), // system Name -> system
  tables: new Map(),   // Structure / Enumeration / Constants Name -> { system, table }
  events: [],          // { sys, ev } of every system, sorted by event name
  items: [],           // search index
  cvars: [],           // cvars.json: { Name, Default, Help?, Character }, sorted by name
  cvarDocs: {},        // cvar-docs.json: Name -> [page title, "Page.md#anchor"]
};

// The cvar and event views have routes of their own, in the place of a system.
const CVARS = { Name: 'CVars' };
const EVENTS = { Name: 'Events' };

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

// A cvar default as the docs write it: a control character as its Lua escape ("\002").
function cvarDefault(value) {
  if (value === '') return '<span class="opt">(empty)</span>';
  const shown = value.replace(/[\x00-\x1f\x7f]/g, (c) => '\\' + String(c.charCodeAt(0)).padStart(3, '0'));
  return `<code>${esc(shown)}</code>`;
}

function renderCVars() {
  const perCharacter = state.cvars.filter((c) => c.Character).length;
  const rows = state.cvars.map((c) => {
    const doc = state.cvarDocs[c.Name];
    const link = doc ? `<a href="${esc(docsFile + doc[1])}">${esc(doc[0])}</a>` : '';
    return `<tr id="${esc(anchorId('c', c.Name))}">` +
      `<td class="name"><a href="${href(CVARS.Name, 'c', c.Name)}"><code>${esc(c.Name)}</code></a></td>` +
      `<td>${cvarDefault(c.Default)}</td><td>${c.Character ? 'Yes' : ''}</td>` +
      `<td>${esc(c.Help || '')}</td><td>${link}</td></tr>`;
  }).join('');
  $('content').innerHTML = '<h1>Console variables</h1>' +
    `<p class="meta">${state.cvars.length} cvars · ${perCharacter} per character</p>` +
    '<p>Each console variable (cvar) that ClassicAPI adds to the game, with its default value and ' +
    'its help text in the console. The last column links to the section of docs/api that explains ' +
    'the cvar. To change a cvar, use <code>SetCVar</code> in Lua, or type ' +
    '<code>/console &lt;name&gt; &lt;value&gt;</code> in the chat box. A per-character cvar has a ' +
    'value for each character. The game saves the other cvars in <code>WTF\\Config.wtf</code>, ' +
    'for all characters.</p>' +
    '<div class="scroll"><table class="fields cvars"><thead><tr><th>Name</th><th>Default</th><th>Per character</th>' +
    `<th>Help</th><th>Explained in</th></tr></thead><tbody>${rows}</tbody></table></div>` +
    footer('the cvars');
}

function renderEvents() {
  const rows = state.events.map(({ sys, ev }) => {
    const payload = list(ev.Payload).map(fieldArg).join(', ');
    return `<tr><td class="name"><a href="${href(sys.Name, 'e', ev.Name)}">` +
      `<code>${esc(ev.LiteralName)}</code></a></td>` +
      `<td><a href="${href(sys.Name)}">${esc(sys.Name)}</a></td>` +
      `<td>${payload ? `<code>${esc(payload)}</code>` : ''}</td>` +
      `<td>${esc(docs(ev).join(' '))}</td></tr>`;
  }).join('');
  $('content').innerHTML = '<h1>Events</h1>' +
    `<p class="meta">${state.events.length} events</p>` +
    '<p>Each event that ClassicAPI adds to the game, with its payload: the values that the event ' +
    'gives to a handler. To get an event, register it with <code>frame:RegisterEvent</code>. ' +
    'The name of an event links to its full entry, in the system that has the event.</p>' +
    '<p>ClassicAPI also changes some events that the game already has. For example, ' +
    '<code>PLAYER_ENTERING_WORLD</code> gets a payload. This list does not show those events. ' +
    `<a href="${esc(docsFile + 'Events.md')}">docs/api/Events.md</a> explains the changes.</p>` +
    '<div class="scroll"><table class="fields events"><thead><tr><th>Event</th><th>System</th><th>Payload</th>' +
    `<th>Description</th></tr></thead><tbody>${rows}</tbody></table></div>` +
    footer();
}

function renderHome() {
  const fns = state.systems.reduce((n, s) => n + list(s.Functions).length, 0);
  const tbs = state.systems.reduce((n, s) => n + list(s.Tables).length, 0);
  $('content').innerHTML = '<h1>ClassicAPI API Reference</h1>' +
    `<p class="meta">${state.systems.length} systems · ${fns} functions · ` +
    `<a href="${href(EVENTS.Name)}">${state.events.length} events</a> · ${tbs} tables</p>` +
    '<p>Every function, event and table ClassicAPI adds to the WoW 1.12.1 Lua environment, with its ' +
    'arguments, return values and types. Pick a system, or search with the box on the left. ' +
    `The long-form reference, with notes and examples, is in <a href="${esc(docsFolder)}">docs/api</a>.</p>` +
    (state.cvars.length
      ? `<p>ClassicAPI also adds ${state.cvars.length} <a href="${href(CVARS.Name)}">console variables</a>.</p>` : '') +
    '<div class="overview">' +
    state.systems.map((s) => `<a href="${href(s.Name)}">${esc(s.Name)}</a>`).join('') +
    '</div>' + footer();
}

let exportedOn = null;
function footer(source = 'the API descriptions') {
  return `<footer>Generated from ${source} ClassicAPI registers in game` +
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
  const view = (v, title, n) =>
    `<li><a href="${href(v.Name)}"${current === v ? ' class="current"' : ''}>${title}<span class="count">${n}</span></a></li>`;
  const lists = '<h4>Lists</h4><ul>' + view(EVENTS, 'Events', state.events.length) +
    (state.cvars.length ? view(CVARS, 'Console variables', state.cvars.length) : '') + '</ul>';
  $('nav').innerHTML = lists + group('Systems', 'System') + group('Widget API', 'ScriptObject');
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
  for (const c of state.cvars) {
    state.items.push({ kind: 'c', sys: CVARS, obj: c, label: c.Name, key: c.Name.toLowerCase(), text: (c.Help || '').toLowerCase() });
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

const KIND_NAME = { f: 'function', e: 'event', t: 'table', c: 'cvar' };

function renderResults(query) {
  const results = search(query);
  if (!results.length) {
    $('nav').innerHTML = '<p class="more">No matches.</p>';
    return results;
  }
  $('nav').innerHTML = results.slice(0, MAX_RESULTS).map((x) =>
    `<a class="result" href="${href(x.sys.Name, x.kind, x.obj.Name)}">${esc(x.label)}` +
    `<small>${x.kind === 'c' ? 'console variable' : `${esc(x.sys.Name)} · ${KIND_NAME[x.kind]}`}</small></a>`
  ).join('') + (results.length > MAX_RESULTS ? `<p class="more">${results.length - MAX_RESULTS} more; refine the search.</p>` : '');
  return results;
}

// ---- Routing: #/System or #/System/kind/Name; #/CVars or #/CVars/c/Name; #/Events -------

let currentSystem = null;

function route() {
  const parts = location.hash.replace(/^#\/?/, '').split('/').map(decodeURIComponent);
  const sys = parts[0] === CVARS.Name && state.cvars.length ? CVARS
    : parts[0] === EVENTS.Name ? EVENTS
    : parts[0] ? state.bySystem.get(parts[0]) : null;
  if (sys !== currentSystem || !sys) {
    currentSystem = sys;
    // The list views are one wide table each, so they take the width of the window.
    $('content').classList.toggle('wide', sys === CVARS || sys === EVENTS);
    if (sys === CVARS) renderCVars();
    else if (sys === EVENTS) renderEvents();
    else if (sys) renderSystem(sys);
    else renderHome();
    if (!$('search').value.trim()) renderNav(sys);
  }
  const target = sys && parts[1] && parts[2] ? document.getElementById(anchorId(parts[1], parts[2])) : null;
  document.querySelectorAll('.target').forEach((el) => el.classList.remove('target'));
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
    for (const ev of list(sys.Events)) state.events.push({ sys, ev });
  }
  // Ordinal, so that the order is the same in each browser and locale.
  state.events.sort((a, b) => (a.ev.LiteralName < b.ev.LiteralName ? -1 : a.ev.LiteralName > b.ev.LiteralName ? 1 : 0));
  // Without cvars.json there is no cvar view; without cvar-docs.json, no links in it.
  try {
    const [cvars, cvarDocs] = await Promise.all([fetch('cvars.json'), fetch('cvar-docs.json')]);
    if (cvars.ok) state.cvars = list(await cvars.json());
    if (cvarDocs.ok) state.cvarDocs = await cvarDocs.json();
  } catch (_) { /* optional */ }
  buildIndex();
  // meta.json is written by the Pages build (the date api.json last changed, the
  // repository and branch); absent locally.
  try {
    const res = await fetch('meta.json');
    if (res.ok) {
      const meta = await res.json();
      exportedOn = meta.exported || null;
      if (meta.repository && meta.branch) {
        docsFolder = `${meta.repository}/tree/${meta.branch}/docs/api`;
        docsFile = `${meta.repository}/blob/${meta.branch}/docs/api/`;
      }
    }
  } catch (_) { /* optional */ }
  wireSearch();
  window.addEventListener('hashchange', route);
  route();
}

main();
