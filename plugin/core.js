// Everything that works without Premiere, so Node can test it.
const ERRORS = {
  unsupported_url: "Нужна ссылка на видео YouTube, Instagram или TikTok",
  missing_folder: "Не удалось определить папку для загрузки",
  invalid_time: "Время должно быть в формате ЧЧ:ММ:СС",
  invalid_range: "Проверьте начало и конец фрагмента",
  missing_tools: "Не найдены yt-dlp или FFmpeg. Запустите install-tools.ps1",
  conversion_required: "Нет готового H.264. Включите «Разрешить конвертацию» и скачайте снова",
  no_audio: "В видео нет звука",
  no_video: "В файле нет видео",
  cancelled: "Отменено",
};
const STAGES = {
  reading_info: "Получаю сведения",
  downloading: "Загрузка",
  processing: "Объединение дорожек",
  full_download: "Сайт не отдаёт фрагмент, качаю целиком",
  cutting: "Нарезка",
  converting: "Конвертация",
  remuxing: "Упаковка без перекодирования",
};
// Types that Premiere accepts in a drop.
const TYPES = { mp4: "video/mp4", wav: "audio/wav", mp3: "audio/mpeg" };

const plainPath = (path) => path.replace(/^\\\\\?\\(?!UNC\\)/, "");

// "Downloads" beside the project, or the user's Downloads while the project is not saved.
function folderFor(projectPath, home) {
  const path = plainPath(projectPath || "");
  const base = /^([A-Za-z]:\\|\\\\)/.test(path) ? path.replace(/\\[^\\]*$/, "") : home.replace(/\\+$/, "");
  return `${base}\\Downloads`;
}

function request(form, folder) {
  const result = { url: form.url.trim(), folder, format: form.format, allow_convert: form.convert };
  if (form.format === "mp4") Object.assign(result, { height: 0, codec: "h264" });
  if (form.clip) result.clip = { start: form.start.trim(), end: form.end.trim(), accurate: form.convert };
  return result;
}

// Applies one line of the engine to a job.
function apply(job, line) {
  let e;
  try {
    e = JSON.parse(line);
  } catch (_) {
    return;
  }
  if (e.event === "title") job.title = e.title;
  else if (e.event === "stage") {
    const details = [e.speed, e.eta && `осталось ${e.eta}`].filter(Boolean);
    job.state = [STAGES[e.stage] || e.stage, ...details].join(" · ");
    job.progress = e.progress;
  } else if (e.event === "done") Object.assign(job, { path: e.path, state: "Готово", progress: null, ended: true });
  else if (e.event === "error")
    Object.assign(job, { state: ERRORS[e.code] || `Ошибка: ${e.message}`, progress: null, ended: true });
}

const nameOf = (path) => path.split(/[\\/]/).pop();

// Text of an HTML drag that Premiere 27 understands.
function dragPayload(path) {
  const name = nameOf(path);
  const uri = encodeURI(`/${plainPath(path).replace(/\\/g, "/")}`).replace(/#/g, "%23").replace(/\?/g, "%3F");
  const content_type = TYPES[name.split(".").pop().toLowerCase()];
  return JSON.stringify({ version: "1.0.0", items: [{ name, content_type, uri: `file://${uri}` }] });
}

function samePath(a, b) {
  const key = (p) => plainPath(p || "").replace(/\//g, "\\").toLowerCase();
  return key(a) === key(b);
}

const canDrag = (version) => parseInt(version, 10) >= 27;

module.exports = { folderFor, request, apply, dragPayload, samePath, canDrag, nameOf };
