<p align="center"><img src="assets/logo/logo.png" width="320" alt="VIModLoader"></p>

<h1 align="center">VIModLoader for PS5</h1>
<p align="center">Beta 0.36.1 fork · GTA VI 01.003.001 · PS5 14.42</p>
<p align="center">
  <a href="#controller">Controls</a> ·
  <a href="MODS.md">Mod guide</a> ·
  <a href="#build">Build</a> ·
  <a href="#ru">По-русски</a> ·
  <a href="README.es.md">Español</a>
</p>

Manage single-player GTA VI mods from the PS5 browser with a DualSense. This fork of [flashierpeak/VIModLoader](https://github.com/flashierpeak/VIModLoader) brings installation, controller settings, mod presets and save recovery into one interface.

> [!WARNING]
> **Experimental software for single player only.** This fork targets the versions shown above. A successful build does not verify console compatibility. Mods can crash the game or console. Keep an independent backup of your saves. Close the game before changing files or PC key mapping.

## Beta 0.36.1 and Leonida Menu

The base is [flashierpeak's experimental beta-0.36.1](https://github.com/flashierpeak/VIModLoader/releases/tag/beta-0.36.1) (commit `2aa644d`). The author tested that release on firmware **13.42** with GTA VI **01.003.001**. **14.42** is a target for this fork and still needs a console test.

1. With the game closed, start **Leonida Menu v0.8** first. In **Plugin Loader Menu → PC mods**, switch off Leonida's PC mod loader.
2. Start **VIModLoader** separately. Leave only one PC mod loader enabled. Wait for any model preparation to finish, then open the game.
3. Go to **Pause → VIModLoader** to view the list. Ordinary on/off changes take effect the next time you launch the game.

**Experimental reload** — save first. Select a mod, press **□** and resume the game. The loader reads the current file from disk. Reloading can crash the game. It does not support Homestead, VISE mods or mods that were off when the game started.

This base also fixes loose VISE scripts and a spurious model warning, adds Windows API implementations, and reports required and available memory when mods do not fit. The log identifies stalls and the mod active at a crash. An active mod alone does not establish the cause.

## Using the manager

| Tab | What you can do |
| --- | --- |
| **Mods** | Filter by state, inspect a mod and turn it on or off. The switch responds immediately and rolls back if the disk operation fails. Resource folders stay out of the list. |
| **Settings** | Choose English or Russian, switch themes, save a set of enabled mods, restore the latest backup or configure the controller. |
| **Logs** | Read the last 150 lines. Errors, warnings and successful operations use distinct colors. |
| **Catalog** | Open a mod to read the author's original README or release notes, check the size and install, update or remove it. |

**Themes** include VIModLoader Dark (default), PlayStation Blue and Vice City Neon. The browser remembers language, theme and presets locally. The first two presets appear directly in Settings. Larger collections fold into a list.

### Catalog and runtimes

The catalog covers **Homestead, Kerosene, Fight Club VI, SuperGTA, VI Emotes, GTAmari, VICEHUSTLING** and **Real Vehicles Pack**. See the [file layouts and mod controls](MODS.md) for manual installation.

The browser talks to the local manager. The C++ worker checks GitHub and Git GTAHub releases on first use and every 15 minutes while the page is active. **A blue dot means an update is available.** Choose **Update** and confirm to replace the files. Checks are automatic. Installation requires your approval. The worker follows approved HTTPS redirects, verifies packages and preserves the enabled or disabled state.

The build bundles VISE Runner 1.2.5 and the ViceLua component from ViceHook 0.38.1. On startup, missing files in `VISE/plugins/vise-luau.asi` and `VISE/scripts/lib/` are restored without overwriting existing copies. The catalog places `ViceLua.asi` in `GTAmari/mods/` when installing GTAmari. Downloads of individual gameplay mods are separate.

<a id="controller"></a>
## Controller

Use **L2 / R2** to change tabs, the **D-pad** to move, **✕** to select and **○** to go back. Left and right also change tabs when the top bar has focus. Scroll a README with the D-pad or right stick.

**Settings → Controls → PC Key Mapping** is **OFF** on a fresh install. Enable it before starting the game for mods that poll `GetAsyncKeyState`. The loader reads the setting at game launch. The original touchpad shortcuts remain available.

| Hold L1 and press | ↑ | → | ↓ | ← | ✕ |
| --- | --- | --- | --- | --- | --- |
| PC key | F4 | F5 | Insert | H | E |

Both buttons still reach the game. A mod with its own binding can respond too. For example, GTAmari also uses **L1 + ↓**. Turn mapping off if a shortcut conflicts.

### Windows compatibility

The fork adds 14 typed fallbacks for optional window, sound, console and device queries from `user32.dll`, `kernel32.dll` and `winmm.dll`. They report zero or a null handle and log their first use. The existing fallback for unresolved static imports now identifies both the DLL and symbol. Native `Nt*` failures retain their error status. A fallback cannot provide functionality a mod requires. Unknown dynamic lookups can still report a missing export.

## Long conversions

When preparing a vehicle pack, wait for the **Mods ready** notice before opening the game. The loader reports progress every ten seconds. After 180 seconds without progress it warns in the log and keeps the writer alive. A large pack can take more than three minutes in total.

## Files and recovery

All locations below are relative to **`/data/GTAVI-MODS/`**.

| Path | Purpose |
| --- | --- |
| `homestead.dll` and `Homestead/` | Example of a plugin and resources placed side by side |
| `VIModLoader.log` | Loader messages and compatibility diagnostics |
| `.vimodloader/saves/` | Current mod saves |
| `.vimodloader/saves-backup-1/` through `saves-backup-3/` | Three most recent startup snapshots, newest first |
| `.vimodloader/catalog_installed.json` | Installed catalog versions |
| `.vimodloader/lista.txt` | Mod list for the pause menu |
| `.vimodloader/tmp/` | Temporary downloads and staging |
| `.vimodloader/pc-key-mapping` | Console setting shared across browser sessions |

Progress is flushed and synced to a temporary file before it replaces the previous save. The loader also requests a directory sync. A forced exit can still lose changes that have not yet reached the loader. On startup, logs over 512 KiB retain the latest 1,000 lines in the new session, capped at 2 MiB for unusually long lines. The previous session is rotated into `VIModLoader.log.anterior.log`.

The manager saves a snapshot on startup when the mod save folder contains files. **Restore last backup** replaces current mod saves with the newest snapshot after confirmation. **Reset saves** clears the current set. These operations only affect the loader's mod saves.

<a id="build"></a>
## Build

GitHub Actions runs on a branch push, a tag push or a manual dispatch. Find **VIModLoader-PS5** in the run's **Artifacts**. A pushed tag beginning with `v`, such as `v0.36.1-ps5`, also attaches the ELF, checksum, notices and source reference to a GitHub Release. New releases are marked as prereleases.

For a local Linux build, use LLVM 18, GNU Make, Python 3, Git, curl, unzip and an installed [PS5 SDK with 14.42 support](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0) including libc++. The [workflow](.github/workflows/build.yml) pins the SDK revision and shows the complete setup.

```sh
export PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
export LLVM=/usr/lib/llvm-18/bin
export LLVM_CONFIG=/usr/bin/llvm-config-18
sh ./dependencies.sh
make
```

The output is `out/consola/vimodloader/VImodloader-beta-0.36.1.elf`. For a downloaded build, run `sha256sum -c SHA256SUMS` in the directory containing the ELF and checksum.

---

<a id="ru"></a>
## По-русски

Этот форк VIModLoader Beta 0.36.1 рассчитан на одиночную игру в GTA VI версии **01.003.001** на PS5 с прошивкой **14.42**. Перед изменениями закройте игру и сохраните отдельную копию данных. Даже при успешной сборке возможны сбои игры и консоли.

Основой служит [экспериментальная версия beta-0.36.1](https://github.com/flashierpeak/VIModLoader/releases/tag/beta-0.36.1), коммит `2aa644d`. Автор проверял её на прошивке **13.42** с GTA VI **01.003.001**. Работу этой версии форка на **14.42** ещё предстоит проверить на консоли.

### Совместный запуск с Leonida Menu v0.8

1. Закройте игру. Сначала запустите **Leonida Menu v0.8**. В меню **Plugin Loader Menu → PC mods** отключите встроенный загрузчик ПК-модов Leonida.
2. После этого отдельно запустите **VIModLoader**. Дождитесь окончания подготовки моделей и откройте игру.
3. В меню **Пауза → VIModLoader** можно посмотреть список и включить или выключить моды. Изменения вступят в силу при следующем запуске игры.

**Перезагрузка через □ работает в экспериментальном режиме.** Сначала сохраните игру. Выберите мод, нажмите **□** и выйдите из паузы. Загрузчик заново прочитает файл с диска. Игра может вылететь. Перезагрузка недоступна для Homestead, модов на VISE и модов, отключённых при запуске игры.

Версия 0.36.1 исправляет запуск скриптов VISE из корня папки модов и ложное предупреждение о моделях. Добавлены функции Windows. Если памяти не хватает, в уведомлении указано, сколько нужно и сколько доступно. В журнале видны задержки и мод, работавший в момент сбоя. Это помогает искать причину, но само по себе её не доказывает.

### Веб-интерфейс

- **Моды.** Включайте и выключайте моды, смотрите версию, размер и состояние сохранений. Если запись на диск не удалась, переключатель вернётся в прежнее положение.
- **Настройки.** Выберите язык и тему, сохраните набор включённых модов как пресет или восстановите последнюю копию сохранений. Доступны VIModLoader Dark, PlayStation Blue и Vice City Neon.
- **Логи.** Последние 150 строк с подсветкой ошибок, предупреждений и успешных операций. Полный журнал лежит в `/data/GTAVI-MODS/VIModLoader.log`.
- **Каталог.** Менеджер проверяет версии через GitHub и Git GTAHub при открытии и затем каждые 15 минут, пока страница активна. Синяя точка означает, что есть обновление. Откройте карточку, прочитайте изменения и подтвердите установку. README модов показаны на языке оригинала.

Переключайте вкладки кнопками **L2 / R2**. Крестовина перемещает фокус, **✕** выбирает действие, **○** возвращает назад. Текст в карточке можно листать правым стиком.

В разделе **Настройки → Управление → Эмуляция клавиш ПК** есть дополнительный режим для модов, использующих `GetAsyncKeyState`. По умолчанию он выключен. Выбор сохраняется на консоли и применяется при следующем запуске игры. Удерживайте **L1** и нажмите **↑** для F4, **→** для F5, **↓** для Insert, **←** для H или **✕** для E. Обе кнопки по-прежнему работают в игре. Например, **L1 + ↓** также включает GTAmari.

Складывайте моды в **`/data/GTAVI-MODS/`**. Для Homestead положите рядом `homestead.dll` и папку `Homestead/`. Загрузчик сам добавит недостающие файлы VISE. Служебные данные хранятся в скрытой папке `.vimodloader/`. При старте загрузчик копирует непустую папку `saves/` и хранит три последние копии. Самая свежая находится в `saves-backup-1/`.

При конвертации паков машин дождитесь сообщения о готовности. Прогресс попадает в лог каждые 10 секунд. Если 180 секунд нет изменений, загрузчик выдаст предупреждение и продолжит ждать. При запуске журнал больше 512 КиБ ротируется, в новый файл переносятся последние 1000 строк в пределах 2 МиБ.

Сначала загрузчик записывает данные во временный файл, сбрасывает буфер и лишь затем заменяет прежнее сохранение. При принудительном закрытии ещё можно потерять изменения, которые игра не успела передать загрузчику.

Для 14 дополнительных функций Windows предусмотрены заглушки с записью в лог. Если моду требуется полноценная реализация функции, он всё ещё может не запуститься.

Сборки доступны во вкладке **Actions** в артефакте **VIModLoader-PS5**. Для тегов вида `v0.36.1-ps5` файлы также публикуются в **Releases**. [Инструкция по сборке](#build) и [список файлов модов](MODS.md).

## Credits and licensing

Original VIModLoader © 2026 [flashierpeak](https://github.com/flashierpeak/VIModLoader). This independent fork is based on Beta 0.36.1 (`2aa644d`). Changes cover the browser interface, storage, catalog, controller mapping, compatibility reporting and build automation.

[GPL-3.0](LICENSE) · [Third-party notices](THIRD-PARTY.md) · [Artwork and README sources](payload/screen/ARTWORK.md). The mod authors retain credit for their work. This project is independent of Rockstar Games, Take-Two and Sony.
