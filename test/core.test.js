const test = require("node:test");
const assert = require("node:assert/strict");
const core = require("../plugin/core.js");

test("folder", () => {
  const home = "C:\\Users\\u";
  assert.equal(core.folderFor("D:\\Work\\Фильм\\a.prproj", home), "D:\\Work\\Фильм\\Downloads");
  assert.equal(core.folderFor("\\\\?\\D:\\Work\\a.prproj", home), "D:\\Work\\Downloads");
  assert.equal(core.folderFor("\\\\nas\\video\\a.prproj", home), "\\\\nas\\video\\Downloads");
  for (const unsaved of ["", undefined, "Untitled.prproj"])
    assert.equal(core.folderFor(unsaved, `${home}\\`), "C:\\Users\\u\\Downloads");
});

test("request", () => {
  const form = { url: " https://youtu.be/a ", format: "premiere", clip: false, start: "", end: "", convert: false };
  assert.deepEqual(core.request(form, "D:\\x"), {
    url: "https://youtu.be/a",
    folder: "D:\\x",
    format: "premiere",
    allow_convert: false,
  });
  const clip = { format: "mp4", clip: true, start: "00:00:01", end: "00:00:05 ", convert: true };
  const r = core.request({ ...form, ...clip }, "D:\\x");
  assert.deepEqual([r.height, r.codec], [0, "h264"]);
  assert.deepEqual(r.clip, { start: "00:00:01", end: "00:00:05", accurate: true });
});

test("events", () => {
  const job = { progress: null };
  core.apply(job, '{"event":"title","title":"T"}');
  core.apply(job, '{"event":"stage","stage":"downloading","speed":"2MiB/s","eta":"00:12","progress":0.5}');
  assert.deepEqual([job.title, job.state, job.progress], ["T", "Загрузка · 2MiB/s · осталось 00:12", 0.5]);
  core.apply(job, "not json");
  core.apply(job, '{"event":"done","path":"D:\\\\a.mp4"}');
  assert.deepEqual([job.path, job.ended, job.progress], ["D:\\a.mp4", true, null]);
  const failed = {};
  core.apply(failed, '{"event":"error","code":"tool_failed","message":"HTTP 403"}');
  assert.equal(failed.state, "Ошибка: HTTP 403");
  assert.ok(failed.ended && !failed.path);
});

test("drag", () => {
  const item = JSON.parse(core.dragPayload("D:\\Мой фильм\\100% #1 [a].mp4")).items[0];
  assert.equal(item.name, "100% #1 [a].mp4");
  assert.equal(item.content_type, "video/mp4");
  assert.ok(!/[ #]/.test(item.uri));
  assert.equal(decodeURIComponent(item.uri), "file:///D:/Мой фильм/100% #1 [a].mp4");
  assert.ok(core.canDrag("27.0.0") && !core.canDrag("26.5.2"));
  assert.ok(core.samePath("\\\\?\\D:\\A.mp4", "d:/a.mp4"));
});
