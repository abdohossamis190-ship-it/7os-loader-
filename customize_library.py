#!/usr/bin/env python3
"""7OSML: add a searchable mod library and diagnostics view."""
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
# 1. Add library and diagnostics panels.
html = replace_once(
    html,
    '<section id="modsView"',
    '''<section id="libraryView" class="view">
  <h2>Mod Library</h2>
  <input id="librarySearch" type="search" placeholder="Search mods">
  <select id="libraryType">
    <option value="all">All types</option>
    <option value="code">Code</option>
    <option value="models">Models</option>
    <option value="zip">Archives</option>
    <option value="other">Other</option>
  </select>
  <select id="libraryStatus">
    <option value="all">All statuses</option>
    <option value="enabled">Enabled</option>
    <option value="disabled">Disabled</option>
    <option value="warning">Needs attention</option>
  </select>
  <div id="libraryList"></div>
  <button id="libraryBack">Back</button>
</section>
<section id="diagnosticsView" class="view">
  <h2>Diagnostics</h2>
  <div id="diagnosticsContent"></div>
  <button id="diagBack">Back</button>
</section>
<section id="modsView"''',
    "mods view insertion",
)
# 2. Add basic styling.
html = replace_once(
    html,
    "</style>",
    '''
#libraryView, #diagnosticsView { display:none; }
#libraryView.active, #diagnosticsView.active { display:block; }
#librarySearch, #libraryType, #libraryStatus {
  width:100%; margin:0.35rem 0; padding:0.65rem;
}
#libraryList { max-height:48vh; overflow-y:auto; }
.libraryEntry {
  padding:0.65rem; margin:0.35rem 0;
  border:1px solid #555; border-radius:6px;
}
.libraryEntry strong { display:block; }
.libraryMeta { opacity:.75; font-size:.85em; }
#diagnosticsContent { max-height:55vh; overflow-y:auto; }
.diagnosticEntry {
  padding:0.65rem; margin:0.35rem 0;
  border:1px solid #555; border-radius:6px;
}
</style>''',
    "style closing tag",
)
# 3. Add library filtering and diagnostics rendering.
html = replace_once(
    html,
    "function render() {",
    r'''
function libraryItems() {
  if (!mods || !mods.mods) return [];
  var query = $('librarySearch').value.toLowerCase().trim();
  var type = $('libraryType').value;
  var status = $('libraryStatus').value;
  return mods.mods.filter(isMod).filter(function (m) {
    var name = nameOf(m);
    var kind = String(m.kind || 'other').toLowerCase();
    var warning = !!(m.why && m.why !== 'nothing');
    var enabled = !!m.on;
    if (query && name.toLowerCase().indexOf(query) === -1) return false;
    if (type !== 'all' && kind !== type) return false;
    if (status === 'enabled' && !enabled) return false;
    if (status === 'disabled' && enabled) return false;
    if (status === 'warning' && !warning) return false;
    return true;
  });
}
function renderLibrary() {
  var list = $('libraryList');
  if (!list) return;
  list.innerHTML = '';
  var items = libraryItems();
  if (!items.length) {
    list.textContent = 'No matching mods found.';
    return;
  }
  items.forEach(function (m) {
    var entry = document.createElement('div');
    entry.className = 'libraryEntry';
    var heading = document.createElement('strong');
    heading.textContent = nameOf(m);
    var details = document.createElement('div');
    details.className = 'libraryMeta';
    details.textContent =
      String(m.kind || 'other') + ' | ' +
      (m.on ? 'Enabled' : 'Disabled');
    entry.appendChild(heading);
    entry.appendChild(details);
    if (m.why && m.why !== 'nothing') {
      var warning = document.createElement('div');
      warning.textContent = String(m.what || m.why);
      entry.appendChild(warning);
    }
    list.appendChild(entry);
  });
}
function renderDiagnostics() {
  var target = $('diagnosticsContent');
  if (!target || !mods) return;
  target.innerHTML = '';
  function addDiagnostic(title, detail) {
    var entry = document.createElement('div');
    entry.className = 'diagnosticEntry';
    var heading = document.createElement('strong');
    heading.textContent = title;
    var description = document.createElement('div');
    description.textContent = detail;
    entry.appendChild(heading);
    entry.appendChild(description);
    target.appendChild(entry);
  }
  var warnings = (mods.mods || []).filter(function (m) {
    return m.why && m.why !== 'nothing';
  });
  if (warnings.length) {
    warnings.forEach(function (m) {
      addDiagnostic(nameOf(m), String(m.what || m.why));
    });
  } else {
    addDiagnostic('Mod scan', 'No catalog warnings reported.');
  }
  if (mods.op) {
    addDiagnostic(
      'Latest operation',
      String(mods.op.verb || 'Operation') + ': ' +
      String(mods.op.name || '') + ' | ' +
      String(mods.op.stage || 'Unknown') +
      (mods.op.why ? ' | ' + String(mods.op.what || mods.op.why) : '')
    );
  }
}
function render() {''',
    "render function insertion",
)
# 4. Keep the existing filtered mod list and render the new views.
html = replace_once(
    html,
    "  showList('modsList', mods.mods.filter(isMod), [pressMod, erase], showMod);",
    """  showList('modsList', mods.mods.filter(isMod), [pressMod, erase], showMod);
  renderLibrary();
  renderDiagnostics();""",
    "filtered mod list",
)
# 5. Add navigation and search listeners after existing navigation setup.
html = replace_once(
    html,
    "press('usbBack', goHome);",
    """press('usbBack', goHome);
press('libraryBack', goHome);
press('diagBack', goHome);
$('librarySearch').addEventListener('input', renderLibrary);
$('libraryType').addEventListener('change', renderLibrary);
$('libraryStatus').addEventListener('change', renderLibrary);
var libraryButton = button('Mod Library', function () {
  open('library');
}, '');
libraryButton.className = 'corner';
libraryButton.style.right = '20rem';
libraryButton.style.top = '7.5rem';
$('toUsb').parentNode.insertBefore(libraryButton, $('toUsb'));
var diagnosticsButton = button('Diagnostics', function () {
  open('diagnostics');
}, '');
diagnosticsButton.className = 'corner';
diagnosticsButton.style.right = '20rem';
diagnosticsButton.style.top = '9.6rem';
$('toUsb').parentNode.insertBefore(diagnosticsButton, $('toUsb'));""",
    "navigation insertion",
)
PAGE.write_text(html, encoding="utf-8")
print("7OSML library and diagnostics ready")