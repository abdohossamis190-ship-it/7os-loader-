
#!/usr/bin/env python3
"""7OSML: add searchable mod library and manager diagnostics."""

PATH = "payload/screen/page.html"

with open(PATH, encoding="utf-8") as f:
    s = f.read()


def replace_once(old, new, label):
    global s
    count = s.count(old)
    if count != 1:
        raise SystemExit(
            "customize_library.py: expected one match for "
            + label + ", found " + str(count)
        )
    s = s.replace(old, new)


# 1. Add the new view and library controls.
replace_once(
    '[data-view="mods"] .mods, [data-view="usb"] .usb, [data-view="ask"] .ask, [data-view="work"] .work { opacity: 1; visibility: visible; }',
    '[data-view="mods"] .mods, [data-view="usb"] .usb, [data-view="ask"] .ask, [data-view="work"] .work, [data-view="diagnostics"] .diagnostics { opacity: 1; visibility: visible; }',
    "view visibility"
)

replace_once(
    '    <div class="list" id="modsList"></div><p class="empty" id="modsEmpty"></p></section>',
    '''    <div class="library-tools">
      <input id="librarySearch" type="text" placeholder="Search mods" aria-label="Search mods">
      <select id="libraryType" aria-label="Filter by type">
        <option value="all">All types</option>
        <option value="code">Code</option>
        <option value="models">Models</option>
        <option value="other">Other</option>
        <option value="zip">Archives</option>
      </select>
      <select id="libraryStatus" aria-label="Filter by status">
        <option value="all">All status</option>
        <option value="enabled">Enabled</option>
        <option value="disabled">Disabled</option>
        <option value="problem">Problems</option>
      </select>
    </div>
    <div class="list" id="modsList"></div><p class="empty" id="modsEmpty"></p></section>''',
    "library controls"
)

replace_once(
    '  <section class="view ask"><div class="trouble"><h1 id="askTitle"></h1><p id="askText"></p></div><div class="actions" id="askButtons"></div></section>',
    '''  <section class="view diagnostics">
    <h1>Diagnostics</h1>
    <p class="soft">Manager checks and recent operation results</p>
    <p class="diag-summary" id="diagSummary"></p>
    <div class="diag-list" id="diagList"></div>
    <button class="corner" id="diagBack">Back</button>
  </section>
  <section class="view ask"><div class="trouble"><h1 id="askTitle"></h1><p id="askText"></p></div><div class="actions" id="askButtons"></div></section>''',
    "diagnostics view"
)

# 2. Style the controls and diagnostics using the existing theme.
replace_once(
    '::selection { background: #e00024; color: #fff; }',
    '''::selection { background: #e00024; color: #fff; }

.library-tools {
  position: absolute;
  left: var(--margin);
  top: 15.1rem;
  display: flex;
  align-items: center;
  gap: 1rem;
  width: 91rem;
}
.library-tools input, .library-tools select {
  height: 3.2rem;
  min-width: 0;
  border: .12rem solid #a9001b;
  border-radius: .5rem;
  background: #111;
  color: #f4f4f4;
  padding: 0 .8rem;
  font: inherit;
  font-size: 1.55rem;
}
.library-tools input { flex: 1 1 30rem; }
.library-tools select { flex: 0 1 18rem; }
.library-tools input:focus, .library-tools select:focus {
  outline: .25rem solid #e00024;
  outline-offset: .15rem;
}
.mods .list { top: 19.1rem; }
.diag-summary {
  position: absolute;
  left: var(--margin);
  top: 16rem;
  width: 88rem;
  font-size: 2rem;
  line-height: 1.5;
  white-space: pre-line;
}
.diag-list {
  position: absolute;
  left: var(--margin);
  top: 23rem;
  width: 88rem;
  height: 24rem;
  overflow-y: auto;
  font-size: 1.8rem;
  line-height: 1.5;
}
.diag-list div {
  padding: .55rem 0;
  border-bottom: .1rem solid rgba(255,255,255,.12);
  overflow-wrap: anywhere;
}
.diag-list .problem { color: #ff5267; }
.diag-list .healthy { color: #f4f4f4; }''',
    "library and diagnostics styling"
)

# 3. Add library filtering and diagnostics logic.
replace_once(
    'function render() {',
    '''function libraryItems() {
  if (!mods) return [];
  var query = clean($('librarySearch').value).toLowerCase();
  var type = $('libraryType').value;
  var status = $('libraryStatus').value;

  return mods.mods.filter(function (m) {
    var name = nameOf(m).toLowerCase();
    var matchesName = !query || name.indexOf(query) >= 0;
    var matchesType = type === 'all' || m.kind === type;
    var enabled = !!m.on && m.kind !== 'zip';
    var matchesStatus =
      status === 'all' ||
      (status === 'enabled' && enabled && !m.why) ||
      (status === 'disabled' && !enabled && !m.why) ||
      (status === 'problem' && !!m.why);

    return matchesName && matchesType && matchesStatus;
  });
}

function renderDiagnostics() {
  if (!mods) return;

  var installedProblems = mods.mods.filter(function (m) {
    return !!m.why;
  });
  var usbProblems = mods.usb.filter(function (m) {
    return !!m.why;
  });
  var enabled = mods.mods.filter(function (m) {
    return !!m.on && m.kind !== 'zip';
  }).length;
  var disabled = mods.mods.filter(function (m) {
    return !m.on && m.kind !== 'zip';
  }).length;
  var op = mods.op;
  var summary =
    'Installed entries: ' + mods.mods.length +
    '\\\\nEnabled: ' + enabled +
    ' · Disabled: ' + disabled +
    '\\\\nInstalled warnings: ' + installedProblems.length +
    ' · USB warnings: ' + usbProblems.length;

  say('diagSummary', summary);

  var list = $('diagList');
  list.textContent = '';

  function addLine(text, problem) {
    var line = document.createElement('div');
    line.className = problem ? 'problem' : 'healthy';
    line.textContent = text;
    list.appendChild(line);
  }

  if (op && op.verb) {
    if (op.stage === 'failed') {
      addLine(
        'Latest operation failed: ' + clean(op.verb) +
        ' · ' + clean(op.name) + ' · ' +
        because(op.why, op.what),
        true
      );
    } else if (op.stage === 'done') {
      addLine(
        'Latest operation completed: ' + clean(op.verb) +
        ' · ' + clean(op.name),
        false
      );
    } else if (op.stage === 'run' || op.stage === 'wait') {
      addLine(
        'Latest operation is still running: ' +
        clean(op.verb) + ' · ' + clean(op.name),
        false
      );
    }
  } else {
    addLine('No manager operation has been recorded yet.', false);
  }

  installedProblems.forEach(function (m) {
    addLine(
      'Installed warning · ' + nameOf(m) + ': ' +
      because(m.why, m.what),
      true
    );
  });

  usbProblems.forEach(function (m) {
    addLine(
      'USB warning · ' + nameOf(m) + ': ' +
      because(m.why, m.what),
      true
    );
  });

  if (!installedProblems.length && !usbProblems.length &&
      (!op || op.stage !== 'failed')) {
    addLine('No catalog or dependency warnings were detected.', false);
  }

  addLine(
    'Note: these are manager checks. They do not prove that a plugin ran successfully inside the game.',
    false
  );
}

function render() {''',
    "library and diagnostics functions"
)

# 4. Use the filtered collection in the existing mod list.
replace_once(
    "  showList('modsList', mods.mods, [pressMod, erase], showMod);",
    "  var visibleMods = libraryItems();\\n"
    "  showList('modsList', visibleMods, [pressMod, erase], showMod);",
    "filtered mod list"
)

replace_once(
    "  empty('modsEmpty', mods.ready && !mods.mods.length ? T.noMods : null);",
    "  empty('modsEmpty', mods.ready && !mods.mods.length ? T.noMods : "
    "(mods.ready && !visibleMods.length ? ['No matching mods', "
    "'Change the search or filters to see other mods.'] : null));\\n"
    "  if (wanted === 'diagnostics') renderDiagnostics();",
    "filtered empty state"
)

# 5. Wire up controls and navigation.
replace_once(
    "press('usbBack', goHome);",
    """press('usbBack', goHome);
press('diagBack', goHome);
press('toUsb', function () { open('usb'); request('POST', '/do', 'look 0', function () {}); });""",
    "diagnostics navigation"
)

# Remove the earlier toUsb handler so it is not registered twice.
replace_once(
    "press('toUsb', function () { open('usb'); request('POST', '/do', 'look 0', function () {}); });\\npress('usbBack', goHome);",
    "press('usbBack', goHome);",
    "duplicate USB navigation handler"
)

replace_once(
    "press('workStop', function () { request('POST', '/do', 'stop 0', function () {}); });",
    """press('workStop', function () { request('POST', '/do', 'stop 0', function () {}); });
press('diagBack', goHome);
$('librarySearch').addEventListener('input', render);
$('libraryType').addEventListener('change', render);
$('libraryStatus').addEventListener('change', render);
var diagButton = button('Diagnostics', function () { open('diagnostics'); }, '');
diagButton.className = 'corner';
diagButton.style.right = '20rem';
diagButton.style.top = '9.6rem';
$('toUsb').parentNode.insertBefore(diagButton, $('toUsb'));""",
    "control event handlers"
)

with open(PATH, "w", encoding="utf-8") as f:
    f.write(s)

print("7OSML library and diagnostics UI ready")
