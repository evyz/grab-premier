const core = require("./core.js");
const ppro = require("premierepro");
const uxp = require("uxp");
const os = require("os");

const $ = (id) => document.getElementById(id);
const draggable = core.canDrag(uxp.host.version);
let addon = null;

const message = (e) => String((e && e.message) || e);
const note = (text) => ($("note").textContent = text || "");

async function engine() {
  if (!addon) addon = await require("grab.uxpaddon");
  return addon;
}

async function download() {
  note();
  try {
    const native = await engine();
    const project = await ppro.Project.getActiveProject();
    const form = {
      url: $("url").value || "",
      format: $("format").value || "premiere",
      clip: $("clip").checked,
      start: $("start").value,
      end: $("end").value,
      convert: $("convert").checked,
    };
    const request = core.request(form, core.folderFor(project && project.path, os.homedir()));
    const id = native.start("download", JSON.stringify(request));
    const job = { id, title: request.url, state: "Запуск", progress: null, path: null, ended: false };
    show(job);
    watch(native, job);
  } catch (e) {
    const text = message(e);
    // Windows errors 2 and 3: no such file or folder.
    note(/error [23]$/.test(text) ? "Не найден grab-engine.exe. Запустите install-tools.ps1" : text);
  }
}

function watch(native, job) {
  const timer = setInterval(() => {
    let alive = false;
    try {
      alive = native.running(job.id);
      for (const line of native.poll(job.id).split("\n")) if (line) core.apply(job, line);
    } catch (e) {
      Object.assign(job, { state: `Ошибка: ${message(e)}`, progress: null, ended: true });
    }
    if (!alive) {
      clearInterval(timer);
      if (!job.ended) Object.assign(job, { state: "Движок неожиданно завершился", progress: null, ended: true });
      native.close(job.id);
    }
    refresh(job, alive);
  }, 250);
}

// The project item with the given file, including nested bins.
async function findClip(folder, path) {
  for (const item of await folder.getItems()) {
    // cast fails when the item has another type.
    try {
      const clip = ppro.ClipProjectItem.cast(item);
      if (clip && core.samePath(await clip.getMediaFilePath(), path)) return item;
    } catch (_) {}
    try {
      const bin = ppro.FolderItem.cast(item);
      const found = bin && (await findClip(bin, path));
      if (found) return found;
    } catch (_) {}
  }
  return null;
}

async function importClip(path) {
  const project = await ppro.Project.getActiveProject();
  if (!project) throw new Error("Откройте проект");
  const root = await project.getRootItem();
  let item = await findClip(root, path);
  if (!item) {
    if (!(await project.importFiles([path], true, null, false))) throw new Error("Premiere не принял файл");
    item = await findClip(root, path);
  }
  if (!item) throw new Error("Файл импортирован, но не найден в проекте");
  return { project, item };
}

// An insert edit at the playhead on V1 and A1. Ctrl+Z undoes it.
async function insertClip(path) {
  const { project, item } = await importClip(path);
  const sequence = await project.getActiveSequence();
  if (!sequence) throw new Error("Файл уже в проекте. Откройте секвенцию, чтобы вставить его на таймлайн");
  const time = await sequence.getPlayerPosition();
  const editor = ppro.SequenceEditor.getEditor(sequence);
  let ok = false;
  project.lockedAccess(() => {
    ok = project.executeTransaction(
      (actions) => actions.addAction(editor.createInsertProjectItemAction(item, time, 0, 0, false)),
      "Grab: вставка"
    );
  });
  if (!ok) throw new Error("Premiere не вставил клип");
}

function button(parent, text, action) {
  const b = document.createElement("button");
  b.textContent = text;
  b.addEventListener("click", async () => {
    note();
    try {
      await action();
    } catch (e) {
      note(message(e));
    }
  });
  parent.appendChild(b);
  return b;
}

function show(job) {
  const box = document.createElement("div");
  box.className = "job";
  box.innerHTML =
    '<div class="title"></div><div class="state"></div><div class="bar"><div class="fill"></div></div><div class="row"></div>';
  job.box = box;
  job.cancel = button(box.querySelector(".row"), "Отмена", () => addon.cancel(job.id));
  box.addEventListener("dragstart", (event) => {
    if (!job.path) return;
    event.dataTransfer.setData("text/plain", core.dragPayload(job.path));
    event.dataTransfer.effectAllowed = "copyMove";
    event.dataTransfer.dropEffect = "copy";
  });
  $("jobs").insertBefore(box, $("jobs").firstChild);
  refresh(job, true);
}

function refresh(job, alive) {
  const part = (name) => job.box.querySelector(name);
  part(".title").textContent = job.path ? core.nameOf(job.path) : job.title;
  part(".state").textContent = job.state + (job.path && draggable ? " · перетащите на таймлайн" : "");
  part(".bar").className = job.progress == null ? "bar hidden" : "bar";
  part(".fill").style.width = `${Math.round((job.progress || 0) * 100)}%`;
  if (alive) return;
  job.cancel.remove();
  if (!job.path) return;
  const row = part(".row");
  button(row, "На таймлайн", () => insertClip(job.path));
  button(row, "В проект", () => importClip(job.path));
  if (draggable) {
    job.box.setAttribute("draggable", "true");
    job.box.classList.add("ready");
  }
}

$("download").addEventListener("click", download);
engine().catch((e) => note(`Аддон не загрузился: ${message(e)}`));
