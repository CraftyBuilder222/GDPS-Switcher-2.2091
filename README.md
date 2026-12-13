# GDPS Switcher 2.2091 (Beta Port)

> **Beta port for Geometry Dash 2.2091 on Android and Windows.**
> Community port of the original GDPS Switcher mod, updated for GD 2.2091 and Geode 6.1.0 with universal Android and Windows support. Expect rough edges. Back up your save data before using a beta build.

GDPS Switcher adds a menu to Geometry Dash where you can add, edit, and switch between private servers (GDPSes). Each server gets its own save-data folder, so progress stays separate per server.

Version: **2.1.1** (`km7dev.gdps-switcher`)

## Requirements

- Geometry Dash **2.2091**
- Geode **6.1.0**
- [Server API 2.2091 v4.1.1](https://github.com/hutchingd/Server-API-2.2091) (separate repo, required dependency)
- Android **ARM32 or ARM64**, or **Windows x64**: the `.geode` in `finished-mod/` is one universal build containing `android32.so`, `android64.so`, and the Windows `.dll`, and the loader picks the right binary for your platform

## Installation

1. Install [Server API v4.1.1](https://github.com/hutchingd/Server-API-2.2091/releases) first.
2. Download `km7dev.gdps-switcher.geode` from `finished-mod/` in this repo or from the Releases page and install it.
3. Open GDPS Switcher from the main menu (green switch icon), add your private server, and select it.

> **Upgrading from the earlier build?** Re-select your server once after installing this version, then restart the game. Older builds could lose the selected server across restarts. That is fixed in this release.

Server URLs should point at the server database endpoint, for example `https://your-gdps.example.com/database/`. A trailing slash is added automatically if missing.

## Switching servers

Switching servers always requires a restart. Built-in save filenames are bound at game start, and GDPS Switcher keeps a separate save folder per server (`gdpses/<id>/`). Select a server in the list, then choose **Restart now** when going back. Closing and reopening the game also works.

## Fixes in this beta

- The selected server is now persisted and flushed to disk immediately on select and on save (`saveData()`), so it survives Android restarts where the process is killed before Geode's normal save flush.
- Fixed the server selection being saved inside the node loop in `onSelect`: a missing or empty node list meant nothing was saved.
- Registration with Server API is now verified and retried (`ensureServerRegistered()`) at mod load and at menu creation. If Server API's current server does not match the saved GDPS, it is re-registered or updated, and the result is logged.
- Saved current-server IDs are validated on startup. A missing server falls back to the built-in servers instead of registering an empty server.
- Startup and registration log under the `GDPS Switcher:` prefix. If switching still fails, those log lines show whether the saved server was loaded and registered.

## Building from source

Requires the Geode CLI and SDK 6.1.0, the Android NDK, and Server API v4.1.1 installed as a Geode mod first (build it from the [Server API repo](https://github.com/hutchingd/Server-API-2.2091) and run `geode package install` on its `.geode`).

```sh
geode build -p android32 --config Minisizerel
geode build -p android64 --config Minisizerel
geode build -p windows --config Minisizerel

# Merge all platform builds into one universal .geode
geode package merge <android32.geode> <android64.geode> <windows.geode>
```

The sources in this repo are the exact ones used to build the `.geode` file in `finished-mod/`.

## Credits

- **Original authors:** Alphii and km7dev (GDPS Switcher).
- **2.2091 porting work:** community port contributors, plus the restart-persistence and registration fixes in this beta.
- **RGDPS Dev Team**: testing, feedback, and porting support.
- **RGDPS Community**: everyone who reported issues and helped test server switching on Android.
- Server API (required dependency): https://github.com/hutchingd/Server-API-2.2091
- Geode SDK and bindings maintainers.

This is an unofficial community beta port, not affiliated with RobTop Games.

## License

Eclipse Public License 2.0. See `LICENSE`.

## Disclaimer

Beta software: things may break, saves may be lost, and servers may change. Use at your own risk and keep backups of your GD saves. Private servers are third-party services with their own rules. Connecting to one is at your own discretion.
