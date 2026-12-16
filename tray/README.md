# nexus-tray

Windows system-tray resident launcher for NEXUS (`nexus-tray.exe`).
Win32 API only, no external dependencies. Built only on Windows
(`NEXUS_BUILD_TRAY`, on by default) and shipped next to `nexus.exe` and
`nexus-server.exe` in `bin\`, with the Web GUI in `bin\gui\`.

## Behavior

- **Single instance.** A named mutex (`Local\NEXUS-Tray-SingleInstance`)
  prevents duplicates; launching again just opens the GUI in the browser
  and exits.
- **Server startup.** Starts `nexus-server.exe` from the same directory
  with no console window (`CREATE_NO_WINDOW`), passing
  `--host 127.0.0.1 --port 8080` and `--gui-dir <exe-dir>\gui` when that
  directory contains `index.html`. It polls `GET /health` until the
  server answers (120 s timeout, because the server loads the remembered
  model before it starts listening). Server stdout/stderr go to
  `%LOCALAPPDATA%\NEXUS\logs\nexus-server.log`.
- **Already running.** If a NEXUS server already answers on
  `127.0.0.1:8080`, it is used as-is and is *not* terminated when the
  tray quits. If another application owns port 8080, that is reported
  with a balloon notification (and a dialog on manual launch) instead of
  failing silently.
- **Tray menu** (right click): open the GUI, open **設定** (the GUI
  settings dialog, via the `#settings` hash), server/model status
  (model name from `GET /v1/models`, `未ロード` when nothing is loaded,
  `状態不明` when it cannot be determined), **サーバーを再起動** /
  **サーバーを停止** (one click, also while running; when stopped the
  item becomes **サーバーを起動**; an externally started server cannot
  be stopped or restarted from here and the items are greyed out with
  that note), **アップデートを確認** (`GET /v1/update/check`, result
  as a balloon), **今すぐ更新** (confirmation dialog, then
  `POST /v1/update/apply` with progress polled from
  `/v1/update/status`; disabled while an update is in progress or the
  server is not running), **サーバーログを開く**, toggle
  **Windowsログイン時に自動起動**, and quit. Left click / double
  click opens the GUI (or starts the server first when it is stopped).
- **Autostart.** The toggle writes/removes the `NEXUS` value under
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` as
  `"<path>\nexus-tray.exe" --autostart`. With `--autostart` the tray
  starts the server quietly without opening the browser; a manual launch
  opens the GUI once the server is ready.
- **Shutdown.** Quitting terminates the child server. The child also
  runs inside a Job Object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, so
  it cannot outlive the tray process even if the tray is killed. The
  job also sets `JOB_OBJECT_LIMIT_BREAKAWAY_OK` so the server can
  launch the in-app-update installer outside the job; without that,
  the installer (which stops the tray first) would be terminated by
  the job closing before it replaced any file.
- **Server log.** `%LOCALAPPDATA%\NEXUS\logs\nexus-server.log` is
  appended across restarts (8 MiB cap, with a timestamped separator
  per start) so update and restart diagnostics survive the restart
  they describe.
- **Unexpected exit.** If the child server dies, a balloon notification
  is shown and it is auto-restarted up to 3 times with backoff; after
  that the menu's **サーバーを起動** restarts it manually.
