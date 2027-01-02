// Regression tests for the Plugins dialog.
// Run: node resources/web/dialog/PluginsDialog/index.test.js
"use strict";

const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const { test } = require("node:test");
const assert = require("node:assert/strict");

// index.js is a browser script, not a module. Load it the way the page does, with just enough of
// the host globals present for its top-level declarations.
function loadPluginDialog() {
  const context = {
    console,
    T: (_key, fallback) => (fallback === undefined ? _key : fallback)
  };
  context.window = context;
  vm.createContext(context);
  vm.runInContext(fs.readFileSync(path.join(__dirname, "index.js"), "utf8"), context);
  return context;
}

test("update control stays disabled while the plugin is loading", () => {
  const dialog = loadPluginDialog();
  const button = { hidden: true, disabled: false };

  dialog.ApplyDetailUpdateButton(button, { status: "Loading", update_status: "update_available" });

  assert.equal(button.hidden, false, "an available update is shown while loading");
  assert.equal(button.disabled, true, "the update must not be startable during a load");
});

test("update control is enabled once loading finishes", () => {
  const dialog = loadPluginDialog();
  const button = { hidden: true, disabled: true };

  dialog.ApplyDetailUpdateButton(button, { status: "Activated", update_status: "update_available" });

  assert.equal(button.hidden, false);
  assert.equal(button.disabled, false);
});

test("update control stays hidden when no update is available, even while loading", () => {
  const dialog = loadPluginDialog();
  const button = { hidden: false, disabled: true };

  dialog.ApplyDetailUpdateButton(button, { status: "Loading", update_status: "normal" });

  assert.equal(button.hidden, true);
});

test("a permission source's boolean switches reach the draft with their values", () => {
  const dialog = loadPluginDialog();
  const draft = { values: {}, edits: {}, additions: {} };

  dialog.MergePermissionSource(draft, { threading: true, tools: false, full_access: false, fs_read: ["/a"] });

  assert.equal(draft.values.threading, true);
  assert.equal(draft.values.tools, false, "the OrcaSlicer tools switch shows its stored value");
  assert.deepEqual(Array.from(draft.values.fs_read), ["/a"]);
  assert.equal(draft.values.full_access, undefined, "full access is its own control, not a permission row");

  dialog.MergePermissionSource(draft, { threading: true, tools: true, fs_read: [] });
  assert.equal(draft.values.tools, true);
});

test("the install menu exposes only OrcaCloud and local files", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const items = [...html.matchAll(/<button\b[^>]*role="menuitem"[^>]*>/g)];
  const actions = items.map(([tag]) => tag.match(/data-install-action="([^"]+)"/)?.[1]);
  assert.deepEqual(actions, ["explore", "install-local"]);
});

for (const [action, command, label] of [
  ["install-local", "install_local_plugin", "Install local plugin"],
  ["explore", "open_plugin_hub", "Install plugin"]
]) {
  test("selecting " + action + " runs once and preserves the main button action", () => {
    const dialog = loadPluginDialog();
    const messages = [];
    function control() {
      const clicks = [];
      return {
        addEventListener(type, fn) { if (type === "click") clicks.push(fn); },
        click(event) { clicks.forEach(fn => fn(event)); },
        setAttribute() {}
      };
    }
    const menu = control();
    const main = control();
    const controls = { exploreMenu: menu, explore_btn: main, explore_menu_btn: control() };
    dialog.document = {
      body: control(),
      getElementById: id => controls[id],
      querySelector: () => null,
      querySelectorAll: () => [],
      addEventListener() {}
    };
    dialog.addEventListener = dialog.TranslatePage = dialog.OrcaWatchThemeForFrame = () => {};
    dialog.wx = { postMessage() {} };
    dialog.SendWXMessage = raw => messages.push(JSON.parse(raw));
    dialog.OnInit();
    dialog.SetSelectedInstallAction(action === "explore" ? "install-local" : "explore", false);
    assert.deepEqual(messages.map(m => m.command), ["request_plugins"]);
    messages.length = 0;

    menu.click({
      target: { closest: () => ({ dataset: { installAction: action } }) },
      preventDefault() {}
    });
    assert.equal(menu.hidden, true);
    assert.equal(main.textContent, label);
    assert.deepEqual(messages.map(m => m.command), ["set_plugin_install_action", command]);
    assert.equal(messages[0].action, action);

    messages.length = 0;
    main.click();
    assert.deepEqual(messages.map(m => m.command), [command]);
  });
}
