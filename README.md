# Grab для Premiere

Панель, которая скачивает видео с YouTube, Instagram и TikTok прямо в проект Premiere. Качает [grab-engine](https://github.com/evyz/grab-engine), панель только показывает прогресс и ставит файл на таймлайн. Это прототип, работает только на Windows x64.

Скачивайте только то, на что у вас есть права.

## Что нужно

| | |
| --- | --- |
| Premiere | 26.2 или новее. Перетаскивание из панели на таймлайн работает с 27.0, в 26.x есть кнопка |
| Creative Cloud Desktop | ставит файл `.ccx` |
| Программы | grab-engine, yt-dlp, FFmpeg, FFprobe и Deno. Их скачает скрипт из шага 1 |

## Установка

Скачайте `Grab-Premiere.ccx` и `install-tools.ps1` со страницы [Releases](https://github.com/evyz/grab-premier/releases).

### 1. Программы

Откройте PowerShell в папке, куда скачали файлы, и выполните:

```powershell
powershell -ExecutionPolicy Bypass -File .\install-tools.ps1
```

Скрипт положит недостающие программы в `%LOCALAPPDATA%\MediaTools` и сверит SHA-256 каждого скачанного файла. Права администратора не нужны, скачается до 350 МБ. В конце должно быть зелёное `Done`.

| Программа | Зачем |
| --- | --- |
| `grab-engine.exe` | выполняет задание от начала до конца |
| `yt-dlp.exe` | получает видео с сайта |
| `ffmpeg.exe`, `ffprobe.exe` | склеивают видео со звуком, режут, конвертируют, проверяют кодеки |
| `deno.exe` | нужен yt-dlp для YouTube |

### 2. Плагин

1. Запустите Premiere хотя бы один раз и закройте его.
2. Дважды щёлкните `Grab-Premiere.ccx`. Creative Cloud предупредит, что плагин не из магазина: нажмите «Установить». Windows может спросить права администратора, потому что в плагине есть нативный модуль.
3. Откройте Premiere, меню **Window → UXP Plugins → Grab**.

Если файл не открывается, установите его командой из папки с `.ccx`:

```powershell
& "$env:CommonProgramFiles\Adobe\Adobe Desktop Common\RemoteComponents\UPI\UnifiedPluginInstallerAgent\UnifiedPluginInstallerAgent.exe" /install "$PWD\Grab-Premiere.ccx"
```

## Как пользоваться

1. Сохраните проект. Файлы попадут в папку `Downloads` рядом с ним, а у несохранённого проекта в обычные «Загрузки».
2. Вставьте ссылку, выберите формат и нажмите «Скачать». Для части ролика включите «Фрагмент» и укажите время как `ЧЧ:ММ:СС`.
3. Когда появится «Готово»:
   - **На таймлайн** вставляет клип на плейхед, дорожки V1 и A1. Клипы правее сдвигаются, как при обычной вставке. Отмена: Ctrl+Z.
   - **В проект** только импортирует файл.
   - В Premiere 27 карточку можно перетащить на таймлайн или в панель проекта.

Формат «Premiere» берёт готовый H.264 до 1080p без перекодирования. Если такого нет, включите «Разрешить конвертацию». С ней фрагмент режется точно по времени, без неё начало может сдвинуться к ближайшему ключевому кадру.

## Если не работает

| Сообщение | Что делать |
| --- | --- |
| Не найден grab-engine.exe, yt-dlp или FFmpeg | Повторите шаг 1 |
| Сайт перестал скачиваться, HTTP 403 | Обновите программы: добавьте `-Update` к команде из шага 1 |
| Аддон не загрузился | Проверьте, что Premiere 26.2 или новее, и переустановите плагин |
| Панели нет в меню | Проверьте, что Grab включён в Creative Cloud → Plugins → Manage plugins, и перезапустите Premiere |

Удалить: Creative Cloud → **Plugins → Manage plugins → Grab → Uninstall**. Папку `%LOCALAPPDATA%\MediaTools` удаляйте, только если ей не пользуются другие программы.

## Сборка

Нужны Node.js, Visual Studio с «Desktop development with C++» и `grab-engine.exe` из [релиза движка](https://github.com/evyz/grab-engine/releases). Тесты:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Engine C:\path\grab-engine.exe
```

Для самого плагина нужен ещё **UXP Hybrid Plugin SDK**. Adobe отдаёт его после входа в [Developer Console](https://developer.adobe.com/console). Распакуйте его в папку `sdk` (в Git она не попадёт) и добавьте `-Sdk .\sdk`. Результат появится в `dist`.

SDK нельзя скачать без входа, поэтому GitHub Actions только проверяет код, а `.ccx` собирается локально.

Выпуск новой версии:

1. Поднимите `version` в `plugin/manifest.json`, соберите плагин и проверьте его в Premiere.
2. Скопируйте `dist/Grab-Premiere.ccx` в папку `release` и закоммитьте.
3. Запушьте тег с той же версией, например `v0.1.1`. GitHub сверит пакет с исходниками панели и опубликует релиз.

| Папка | Что внутри |
| --- | --- |
| `plugin` | панель. `core.js` не зависит от Premiere |
| `native` | `job.cpp` запускает движок без окна консоли, `addon.cpp` связывает его с панелью |
| `scripts` | сборка, выпуск и установка программ |
| `release` | собранный `.ccx`, который публикует тег |
