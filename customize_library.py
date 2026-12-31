#!/usr/bin/env python3
"""7OSML: searchable mod library and diagnostics."""
from pathlib import Path
PAGE = Path("payload/screen/page.html")
def replace_once(source, old, new, label):
    count = source.count(old)
    if count != 1:
        raise SystemExit(
            f"customize_library.py: expected one match for {label}, found {count}"
        )
    return source.replace(old, new, 1)
html = PAGE.read_text(encoding="utf-8")
# Add the new screens using the real page structure.
html = replace_once(
    html,
    '<section class="view ask">',
    """
  <section class="view library">
    <h1>Mod Library</h1>
    <button class="corner" id="libraryBack">Back</button>
    <input id="librarySearch" type="search" placeholder="Search mods">
    <div class="list" id="libraryList"></div>
    <p class="empty" id="libraryEmpty"></p>
  </section>
  <section class="view diagnostics">
    <h1>Diagnostics</h1>
    <button class="corner" id="diagBack">Back</button>
    <div class="list" id="diagnosticsList"></div>
  </section>
  <section class="view ask">""",
    "new screens",
)
# Make the new screens visible through the existing view system.
html = replace_once(
    html,
    "</style>",
    """
[data-view="library"] .library,
[data-view="diagnostics"] .diagnostics {
  opacity: 1;
  visibility: visible;
}
[data-view="library"] .track,
[data-view="diagnostics"] .track {
  visibility: hidden;
}
.library input {
  position: absolute;
  left: var(--margin);
  top: 14.8rem;
  width: 55rem;
  height: 3.8rem;
  padding: 0 1rem;
  border: .15rem solid #a9001b;
  border-radius: .6rem;
  background: #111;
  color: #fff;
  font-size: 1.8rem;
}
.library .list,
.diagnostics .list {
  top: 19.1rem;
}
</style>""",
    "style closing tag",
)
# Add the library and diagnostics rendering functions.
html = replace_once(
    html,
    "function render() {",
    r"""
function renderLibrary() {
  var list = $('libraryList');
  var emptyBox = $('libraryEmpty');
  if (!list || !mods) return;
  list.textContent = '';
  var query = $('librarySearch').value.toLowerCase().trim();
  var items = mods.mods.filter(isMod).filter(function (m) {
    return !query || nameOf(m).toLowerCase().indexOf(query) !== -1;
  });
  if (!items.length) {
    empty('libraryEmpty', ['No matching mods', 'Try another search.']);
    return;
  }
  empty('libraryEmpty', null);
  sorted(items).forEach(function (m) {
    var row = document.createElement('div');
    row.className = 'row' + (m.why && m.why !== 'nothing' ? ' warn' : '');
    var info = document.createElement('div');
    var title = document.createElement('b');
    var detail = document.createElement('span');
    title.textContent = nameOf(m);
    detail.textContent =
      (T.kinds[m.kind] || 'Other') + ' · ' +
      (m.on ? 'Enabled' : 'Disabled') +
      (m.version ? ' · v' + m.version : '');
    info.appendChild(title);
    info.appendChild(detail);
    row.appendChild(info);
    list.appendChild(row);
  });
}
function renderDiagnostics() {
  var list = $('diagnosticsList');
  if (!list || !mods) return;
  list.textContent = '';
  function add(titleText, detailText, warning) {
    var row = document.createElement('div');
    row.className = 'row' + (warning ? ' warn' : '');
    var info = document.createElement('div');
    var title = document.createElement('b');
    var detail = document.createElement('span');
    title.textContent = titleText;
    detail.textContent = detailText;
    info.appendChild(title);
    info.appendChild(detail);
    row.appendChild(info);
    list.appendChild(row);
  }
  var warnings = mods.mods.filter(function (m) {
    return m.why && m.why !== 'nothing';
  });
  add('Catalog scan', warnings.length
    ? warnings.length + ' item(s) need attention.'
    : 'No catalog warnings reported.', !!warnings.length);
  warnings.forEach(function (m) {
    add(nameOf(m), because(m.why, m.what), true);
  });
  if (mods.op) {
    add(
      'Latest operation',
      String(mods.op.verb || 'Unknown') + ' · ' +
      String(mods.op.name || '') + ' · ' +
      String(mods.op.stage || 'Unknown') +
      (mods.op.why ? ' · ' + String(mods.op.what || mods.op.why) : ''),
      mods.op.stage === 'failed'
    );
  }
}
function render() {""",
    "render function",
)
# Keep the existing mod list unchanged and refresh the new screens.
html = replace_once(
    html,
    "  showList('modsList', mods.mods.filter(isMod), [pressMod, erase], showMod);",
    """  showList('modsList', mods.mods.filter(isMod), [pressMod, erase], showMod);
  renderLibrary();
  renderDiagnostics();""",
    "filtered mod list",
)
# Add navigation and controls without replacing existing handlers.
html = replace_once(
    html,
    "press('usbBack', goHome);",
    """press('usbBack', goHome);
press('libraryBack', goHome);
press('diagBack', goHome);
$('librarySearch').addEventListener('input', renderLibrary);
var libraryButton = button('Mod Library', function () {
  open('library');
}, '');
libraryButton.className = 'corner';
libraryButton.style.right = '22rem';
$('toUsb').parentNode.insertBefore(libraryButton, $('toUsb'));
var diagnosticsButton = button('Diagnostics', function () {
  open('diagnostics');
}, '');
diagnosticsButton.className = 'corner';
diagnosticsButton.style.right = '39rem';
$('toUsb').parentNode.insertBefore(diagnosticsButton, $('toUsb'));""",
    "navigation controls",
)
PAGE.write_text(html, encoding="utf-8")
print("7OSML library and diagnostics ready")