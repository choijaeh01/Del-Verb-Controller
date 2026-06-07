#pragma once

#include <Arduino.h>

static const char WEB_INDEX_HTML[] PROGMEM = R"html(
<!doctype html>
<html lang="ko">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>DelVerb Ctrl</title>
  <style>
    :root {
      color-scheme: light;
      --ink: #17201b;
      --muted: #5d6c67;
      --line: #c8ddd8;
      --panel: #f7fbf9;
      --panel-2: #eef8f6;
      --mint: #a8e6e4;
      --mint-dark: #6fb8b4;
      --brown: #a96538;
      --red: #e6001f;
      --red-dark: #b40018;
      --cream: #fff9f0;
      --bg: #eaf2ef;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font: 14px/1.4 "Noto Sans KR", "Pretendard", "Malgun Gothic", "Apple SD Gothic Neo", system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      color: var(--ink);
      background: var(--bg);
    }
    header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      padding: 14px 18px;
      border-bottom: 1px solid var(--mint-dark);
      background: var(--mint);
      position: sticky;
      top: 0;
      z-index: 2;
    }
    h1 {
      margin: 0;
      color: var(--red);
      font-size: 22px;
      letter-spacing: 0;
    }
    main {
      display: grid;
      grid-template-columns: 330px minmax(0, 1fr);
      min-height: calc(100vh - 64px);
    }
    aside {
      border-right: 1px solid var(--line);
      background: var(--panel-2);
      padding: 14px;
      overflow: auto;
    }
    section { padding: 16px; overflow: auto; }
    label, .label {
      display: block;
      font-weight: 750;
      color: var(--muted);
      margin: 10px 0 5px;
    }
    input, select, button {
      font: inherit;
      border: 1px solid var(--line);
      border-radius: 7px;
      padding: 8px 9px;
      background: #fff;
      color: var(--ink);
    }
    input, select { width: 100%; }
    button {
      cursor: pointer;
      font-weight: 750;
      min-height: 36px;
    }
    button.primary {
      border-color: var(--red);
      background: var(--red);
      color: #fff;
    }
    button.primary:active { background: var(--red-dark); }
    button.warn { color: var(--red); }
    .bar { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
    .status { color: var(--red-dark); font-size: 13px; min-width: 88px; text-align: right; }
    .mapping {
      display: grid;
      grid-template-columns: 94px minmax(0, 1fr);
      gap: 8px;
      align-items: center;
      margin-bottom: 8px;
    }
    .gesture { font-weight: 700; font-size: 13px; }
    .scene-list { display: grid; gap: 6px; margin-top: 12px; }
    .scene-list button {
      text-align: left;
      background: #fff;
      border-color: var(--line);
    }
    .scene-list button.active {
      border-color: var(--mint-dark);
      background: #d7f2ee;
    }
    .editor {
      max-width: 1040px;
      display: grid;
      gap: 12px;
    }
    .toolbar {
      display: flex;
      justify-content: space-between;
      align-items: center;
      gap: 10px;
      flex-wrap: wrap;
    }
    .top-grid {
      display: grid;
      grid-template-columns: 1fr 150px;
      gap: 10px;
      align-items: end;
    }
    .side-grid {
      display: grid;
      grid-template-columns: 1fr 126px;
      gap: 10px;
      align-items: end;
    }
    table {
      width: 100%;
      border-collapse: collapse;
      background: #fff;
      border: 1px solid var(--line);
      border-radius: 8px;
      overflow: hidden;
    }
    th, td {
      border-bottom: 1px solid var(--line);
      padding: 8px;
      text-align: left;
      vertical-align: middle;
    }
    th { background: var(--panel); font-size: 12px; color: var(--muted); }
    td button { width: 100%; }
    .footnote { color: var(--muted); font-size: 13px; }
    @media (max-width: 820px) {
      main { grid-template-columns: 1fr; }
      aside { border-right: 0; border-bottom: 1px solid var(--line); }
      .top-grid, .side-grid { grid-template-columns: 1fr; }
      table, thead, tbody, th, td, tr { display: block; }
      thead { display: none; }
      tr { border-bottom: 1px solid var(--line); padding: 8px; }
      td { border: 0; padding: 5px 0; }
      td::before { content: attr(data-label); display: block; color: var(--muted); font-size: 12px; margin-bottom: 3px; }
    }
  </style>
</head>
<body>
  <header>
    <h1>Del-Verb Ctrl</h1>
    <div class="bar">
      <button id="importConfig">Import</button>
      <button id="exportConfig">Export</button>
      <button id="runScene">Run Scene</button>
      <button id="save" class="primary">Save</button>
      <span id="status" class="status">loading</span>
      <input id="importFile" type="file" accept="application/json,.json" hidden>
    </div>
  </header>
  <main>
    <aside>
      <div class="side-grid">
        <div>
          <label for="midiChannel">MIDI Channel</label>
          <input id="midiChannel" type="number" min="1" max="16">
        </div>
        <div>
          <label for="activeLevel">DI Active</label>
          <select id="activeLevel">
            <option value="0">Low</option>
            <option value="1">High</option>
          </select>
        </div>
      </div>
      <div class="label">Switch Mapping</div>
      <div id="mappings"></div>
      <div class="toolbar">
        <div class="label" style="margin:0">BLE PC Mapping</div>
        <button id="addPcMapping">Add</button>
      </div>
      <div id="pcMappings"></div>
      <div class="toolbar">
        <div class="label" style="margin:0">Scenes</div>
        <button id="addScene">Add</button>
      </div>
      <div id="sceneList" class="scene-list"></div>
    </aside>
    <section>
      <div class="editor">
        <div class="top-grid">
          <div>
            <label for="sceneName">Scene Name</label>
            <input id="sceneName" maxlength="31">
          </div>
          <button id="addStep">Add Step</button>
        </div>
        <table>
          <thead>
            <tr><th>CC</th><th>Value</th><th>Delay</th><th></th></tr>
          </thead>
          <tbody id="steps"></tbody>
        </table>
        <div class="bar">
          <button id="reset" class="warn">Factory Reset</button>
          <span class="footnote">Delay waits after sending that CC before the next row.</span>
        </div>
      </div>
    </section>
  </main>
  <script>
    const gestures = [
      ["di0_single", "DI0 Single"],
      ["di0_double", "DI0 Double"],
      ["di0_long", "DI0 Long"],
      ["di1_single", "DI1 Single"],
      ["di1_double", "DI1 Double"],
      ["di1_long", "DI1 Long"],
      ["both_press", "Both"],
    ];
    const cc = [
      [26,"Color"],[23,"Delay Time"],[19,"Delay Bypass"],[14,"Delay Select"],[25,"Division"],
      [24,"Feedback"],[12,"FS Left"],[13,"FS Right"],[22,"Mix"],[27,"Mod"],
      [28,"Reverb"],[20,"Reverb Bypass"],[15,"Reverb Select"]
    ];
    const defaultBleName = "FootCtrlPlus";
    let config;
    let selected = 0;
    const $ = (id) => document.getElementById(id);
    const status = (text) => $("status").textContent = text;

    async function api(path, options) {
      const res = await fetch(path, options);
      if (!res.ok) throw new Error(await res.text());
      const type = res.headers.get("content-type") || "";
      return type.includes("application/json") ? res.json() : res.text();
    }

    function normalizeMapping(mapping) {
      if (Number.isInteger(mapping)) return { action: "scene", scene: mapping };
      if (!mapping || typeof mapping !== "object") return { action: "none" };
      if (mapping.action === "scene") return { action: "scene", scene: Number(mapping.scene) };
      if (mapping.action === "previous" || mapping.action === "next" || mapping.action === "none") return { action: mapping.action };
      return { action: "none" };
    }

    function mappingToValue(mapping) {
      const normalized = normalizeMapping(mapping);
      return normalized.action === "scene" ? `scene:${normalized.scene}` : normalized.action;
    }

    function valueToMapping(value) {
      if (value.startsWith("scene:")) return { action: "scene", scene: Number(value.slice(6)) };
      return { action: value };
    }

    function ensureBleConfig() {
      config.ble ||= { deviceName: defaultBleName, pcMappings: {} };
      config.ble.deviceName ||= defaultBleName;
      config.ble.pcMappings ||= {};
    }

    function render() {
      $("midiChannel").value = config.midiChannel;
      $("activeLevel").value = String(config.switchActiveLevel ?? 0);
      ensureBleConfig();
      renderMappings();
      renderPcMappings();
      renderSceneList();
      renderScene();
    }

    function renderMappings() {
      $("mappings").innerHTML = gestures.map(([id, label]) => {
        const current = mappingToValue(config.mappings[id]);
        const actionOptions = [
          ["none", "None"],
          ["previous", "Previous Scene"],
          ["next", "Next Scene"],
        ];
        return `
          <div class="mapping">
            <div class="gesture">${label}</div>
            <select data-gesture="${id}">
              ${actionOptions.map(([value, name]) => `<option value="${value}" ${current === value ? "selected" : ""}>${name}</option>`).join("")}
              ${config.scenes.map((s, i) => `<option value="scene:${i}" ${current === `scene:${i}` ? "selected" : ""}>Scene ${i + 1} - ${escapeHtml(s.name)}</option>`).join("")}
            </select>
          </div>`;
      }).join("");
      document.querySelectorAll("[data-gesture]").forEach(select => {
        select.onchange = () => config.mappings[select.dataset.gesture] = valueToMapping(select.value);
      });
    }

    function renderPcMappings() {
      ensureBleConfig();
      const entries = Object.entries(config.ble.pcMappings).sort((a, b) => Number(a[0]) - Number(b[0]));
      $("pcMappings").innerHTML = entries.map(([program, mapping]) => {
        const current = mappingToValue(mapping);
        return `
          <div class="mapping">
            <input data-pc-number="${program}" type="number" min="0" max="127" value="${program}" aria-label="BLE PC">
            <select data-pc-map="${program}">
              <option value="none" ${current === "none" ? "selected" : ""}>None</option>
              ${config.scenes.map((s, i) => `<option value="scene:${i}" ${current === `scene:${i}` ? "selected" : ""}>Scene ${i + 1} - ${escapeHtml(s.name)}</option>`).join("")}
            </select>
          </div>`;
      }).join("");
      document.querySelectorAll("[data-pc-map]").forEach(select => {
        select.onchange = () => config.ble.pcMappings[select.dataset.pcMap] = valueToMapping(select.value);
      });
      document.querySelectorAll("[data-pc-number]").forEach(input => {
        input.onchange = () => {
          const oldProgram = input.dataset.pcNumber;
          const newProgram = String(Math.max(0, Math.min(127, Number(input.value) || 0)));
          const mapping = config.ble.pcMappings[oldProgram];
          delete config.ble.pcMappings[oldProgram];
          config.ble.pcMappings[newProgram] = mapping || { action: "none" };
          renderPcMappings();
        };
      });
    }

    function renderSceneList() {
      $("sceneList").innerHTML = config.scenes.map((s, i) => `
        <button class="${i === selected ? "active" : ""}" data-scene="${i}">${i + 1}. ${escapeHtml(s.name)}</button>
      `).join("");
      document.querySelectorAll("[data-scene]").forEach(button => {
        button.onclick = () => { selected = Number(button.dataset.scene); render(); };
      });
    }

    function renderScene() {
      const scene = config.scenes[selected];
      $("sceneName").value = scene.name;
      $("steps").innerHTML = scene.steps.map((step, i) => `
        <tr>
          <td data-label="CC">
            <select data-step="${i}" data-field="cc">
              ${cc.map(([num, name]) => `<option value="${num}" ${step.cc === num ? "selected" : ""}>${num} - ${name}</option>`).join("")}
            </select>
          </td>
          <td data-label="Value"><input data-step="${i}" data-field="value" type="number" min="0" max="127" value="${step.value}"></td>
          <td data-label="Delay"><input data-step="${i}" data-field="delayMs" type="number" min="0" max="5000" value="${step.delayMs}"></td>
          <td data-label=""><button data-delete="${i}" class="warn">Delete</button></td>
        </tr>
      `).join("");
      document.querySelectorAll("[data-field]").forEach(input => {
        input.onchange = () => config.scenes[selected].steps[Number(input.dataset.step)][input.dataset.field] = Number(input.value);
      });
      document.querySelectorAll("[data-delete]").forEach(button => {
        button.onclick = () => {
          const steps = config.scenes[selected].steps;
          if (steps.length > 1) steps.splice(Number(button.dataset.delete), 1);
          renderScene();
        };
      });
    }

    function collect() {
      config.midiChannel = Number($("midiChannel").value);
      config.switchActiveLevel = Number($("activeLevel").value);
      config.scenes[selected].name = $("sceneName").value.trim() || "Scene";
      ensureBleConfig();
      for (const [id] of gestures) {
        config.mappings[id] = normalizeMapping(config.mappings[id]);
      }
      for (const [program, mapping] of Object.entries(config.ble.pcMappings)) {
        const clamped = String(Math.max(0, Math.min(127, Number(program) || 0)));
        if (clamped !== program) {
          delete config.ble.pcMappings[program];
        }
        config.ble.pcMappings[clamped] = normalizeMapping(mapping);
      }
      return config;
    }

    $("sceneName").oninput = () => {
      if (!config) return;
      config.scenes[selected].name = $("sceneName").value;
      renderSceneList();
      renderMappings();
      renderPcMappings();
    };
    $("addStep").onclick = () => {
      config.scenes[selected].steps.push({ cc: 22, value: 64, delayMs: 10 });
      renderScene();
    };
    $("addScene").onclick = () => {
      if (config.scenes.length >= 16) return status("scene limit");
      config.scenes.push({ name: "New Scene", steps: [{ cc: 22, value: 64, delayMs: 0 }] });
      selected = config.scenes.length - 1;
      render();
    };
    $("addPcMapping").onclick = () => {
      ensureBleConfig();
      for (let program = 0; program < 128; program++) {
        if (!(String(program) in config.ble.pcMappings)) {
          config.ble.pcMappings[String(program)] = { action: "scene", scene: Math.min(selected, config.scenes.length - 1) };
          break;
        }
      }
      renderPcMappings();
    };
    $("save").onclick = async () => {
      try {
        collect();
        config = await api("/api/config", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(config) });
        render();
        status("saved");
      } catch (err) { status(err.message); }
    };
    $("runScene").onclick = async () => {
      try {
        collect();
        await api(`/api/run?scene=${selected}`, { method: "POST" });
        status("sent scene " + (selected + 1));
      } catch (err) { status(err.message); }
    };
    $("reset").onclick = async () => {
      if (!confirm("Reset scenes and mappings?")) return;
      config = await api("/api/factory-reset", { method: "POST" });
      selected = 0;
      render();
      status("reset");
    };
    $("exportConfig").onclick = () => {
      collect();
      const blob = new Blob([JSON.stringify(config, null, 2)], { type: "application/json" });
      const url = URL.createObjectURL(blob);
      const a = document.createElement("a");
      a.href = url;
      a.download = "delverb-ctrl-config.json";
      a.click();
      URL.revokeObjectURL(url);
      status("exported");
    };
    $("importConfig").onclick = () => $("importFile").click();
    $("importFile").onchange = async (event) => {
      const file = event.target.files && event.target.files[0];
      if (!file) return;
      try {
        const imported = JSON.parse(await file.text());
        config = await api("/api/config", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(imported) });
        selected = 0;
        render();
        status("imported");
      } catch (err) {
        status(err.message);
      } finally {
        event.target.value = "";
      }
    };
    function escapeHtml(text) {
      return String(text).replace(/[&<>"']/g, ch => ({ "&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;" }[ch]));
    }
    async function load() {
      try {
        config = await api("/api/config");
        selected = 0;
        render();
        status("ready");
      } catch (err) { status(err.message); }
    }
    load();
  </script>
</body>
</html>
)html";
