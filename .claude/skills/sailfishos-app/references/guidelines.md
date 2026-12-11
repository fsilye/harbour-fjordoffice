# SailfishOS Guidelines & Pitfalls

## Table of Contents
1. [UX Guidelines](#ux-guidelines)
2. [Harbour Validation](#harbour-validation)
3. [UI Components (Silica)](#ui-components-silica)
4. [Navigation](#navigation)
5. [Theming](#theming)
6. [Permissions (Sailjail)](#permissions-sailjail)
7. [D-Bus Integration](#d-bus-integration)
8. [Background Services](#background-services)
9. [Notifications](#notifications)
10. [Cover Pages](#cover-pages)
11. [Pitfalls by Area](#pitfalls-by-area)
12. [Coding Conventions](#coding-conventions)
13. [Harbour Allowed APIs (extended)](#harbour-allowed-apis-extended)

---

## UX Guidelines

### Design Philosophy
- **Simple** – Make complex experiences simpler
- **Aesthetic** – Balanced and beautiful
- **Natural** – Feels truly native
- **Magical** – Positive surprise and innovation
- **Holistic** – Connect user needs, technology, and business

### Core Principles
- Interaction via gestures over the entire screen, not tiny buttons
- Reduce UI chrome to absolute minimum — let content shine
- True multitasking: apps remain alive and usable as covers
- Use `Theme.*` for all sizes, margins, and colors

### UX Framework
| Surface | How to access |
|---|---|
| Lock screen | Double-tap or power key |
| Home (covers) | Edge swipe left/right from an app |
| Events | Right swipe from Home |
| Top Menu | Top-edge swipe from anywhere |
| App Grid | Bottom-edge swipe from anywhere |

### Gesture Conventions
- **Pull down** → Pulley menu (primary actions)
- **Push up** → Push-up menu (secondary actions)
- **Horizontal swipe** → Navigate between pages
- **Long-press** → Item actions menu
- **Edge swipe** → Back / home (do NOT add back buttons)

### Critical Implementation Rules
- `PageHeader` must appear at the top of every page — never create custom title bars
- Maximum **4 actions** in a pulley menu (landscape limit); hide menu if all items disabled
- Touch targets ≥ `Theme.itemSizeSmall`; most items should be `Theme.itemSizeMedium` or larger
- Add `VerticalScrollDecorator {}` to every `SilicaListView` / `SilicaFlickable`
- Use `RemorseItem` for per-row destructive actions, `RemorsePopup` for global ones
- Use `pageStack.replace()` instead of continually pushing pages (avoid deep stacks)
- Always set `allowedOrientations: Orientation.All` on every Page

### Label Coloring
| Element type | Color property |
|---|---|
| Interactive (buttons, switches) | `Theme.primaryColor` |
| Descriptive (labels, headers) | `Theme.highlightColor` |
| Pressed state | `Theme.highlightColor` |
| Secondary text | `Theme.secondaryColor` |

### Text Editor Configuration
Always set `placeholderText`, `label`, and configure the Enter key:
```qml
TextField {
    label: qsTr("Username")
    placeholderText: qsTr("Enter username")
    EnterKey.iconSource: "image://theme/icon-m-enter-next"
    EnterKey.onClicked: passwordField.focus = true
}
```

---

## Harbour Validation

Harbour is the official SailfishOS app store. Apps must pass automated + manual checks.

### Naming
- Binary and package name **must** start with `harbour-` (e.g. `harbour-myapp`)

### Dependencies
- `Requires:` must be **unversioned** — versioned requires are rejected by the Harbour validator
- Every runtime dependency must be in the allowed `Requires` list
  ([`allowed_requires.conf`](https://github.com/sailfishos/sdk-harbour-rpmvalidator/blob/master/allowed_requires.conf))

### Allowed APIs
See [Harbour Allowed APIs (extended)](#harbour-allowed-apis-extended) below for the
library and QML import allowlists.

### Icons
- Required sizes: **86×86, 108×108, 128×128, 172×172 px** (PNG)
- Transparent background; no pre-applied rounded corners or drop shadows
- The OS applies rounding and theming itself

### Desktop File
Must include: `Type=Application`, `Exec=`, `Icon=`, `Name=`
Add the `[X-Sailjail]` section as described in [Permissions](#permissions-sailjail).

---

## UI Components (Silica)

### Core Layout
| Component | Purpose |
|---|---|
| `ApplicationWindow` | Root of every Sailfish app |
| `Page` | A single screen |
| `SilicaFlickable` | Scrollable area |
| `SilicaListView` | List with Sailfish-style scroll decorator |
| `SilicaGridView` | Grid view built on QtQuick's GridView |

### Controls (partial list)
| Component | Notes |
|---|---|
| `BackgroundItem` | Touchable item base — prefer over bare `MouseArea` |
| `ListItem` | Touchable list row with built-in highlight and menu support |
| `BusyIndicator` | Spinning wait indicator |
| `Button` | Text-labelled push button |
| `ComboBox` | Drop-down selector |
| `DatePicker` | Calendar grid |
| `IconButton` | Image-labelled push button |
| `IconTextSwitch` | Toggle with label and icon |
| `PasswordField` | Masked text input |
| `ProgressBar` | Horizontal progress |
| `RemorseItem` | Per-row destructive action with undo countdown |
| `RemorsePopup` | Global destructive action with undo countdown |
| `SectionHeader` | Visual group separator |
| `Slider` | Horizontal value selector |
| `TextSwitch` | Toggle with text label |
| `ValueButton` | Label + value display, tappable |
| `SearchField` | Search input with filter support |

---

## Navigation

```qml
// Push a new page
pageStack.push(Qt.resolvedUrl("NextPage.qml"))

// Push with properties
pageStack.push("NextPage.qml", { itemId: model.id })

// Go back
pageStack.pop()

// Replace current page (no back entry)
pageStack.replace(Qt.resolvedUrl("OtherPage.qml"))

// Attach a side page (swipe right from current)
onStatusChanged: {
    if (status === PageStatus.Active)
        pageStack.pushAttached(Qt.resolvedUrl("Details.qml"))
}
```

### PageStatus lifecycle
```qml
onStatusChanged: {
    if (status === PageStatus.Active)       { /* load data, start animations */ }
    if (status === PageStatus.Deactivating) { /* save state */ }
}
```
Load data only after `PageStatus.Active` — never in `Component.onCompleted` for pushed pages.

---

## Theming

### Color palette
| Property | Use |
|---|---|
| `Theme.primaryColor` | Active / interactive elements |
| `Theme.secondaryColor` | Less prominent UI areas |
| `Theme.highlightColor` | Non-interactive text, press highlights |
| `Theme.secondaryHighlightColor` | Less prominent highlighted areas |
| `Theme.highlightDimmerColor` | Dimming overlay |
| `Theme.highlightBackgroundColor` | Translucent highlight backgrounds |

### Icon sizes
| Property | Context |
|---|---|
| `Theme.iconSizeExtraSmall` | Home status area icons |
| `Theme.iconSizeSmall` | Cover actions, Events screen |
| `Theme.iconSizeMedium` | Common list item icons (default) |
| `Theme.iconSizeLarge` | Buttons, larger displays |
| `Theme.iconSizeLauncher` | App Grid icons |

### Font sizes
| Property | Context |
|---|---|
| `Theme.fontSizeTiny` | Severely space-constrained labels |
| `Theme.fontSizeSmall` | Secondary / paragraph text |
| `Theme.fontSizeMedium` | Default (Label, most controls) |
| `Theme.fontSizeLarge` | PageHeader, ViewPlaceholder |
| `Theme.fontSizeHuge` | Dominant text (keypad digits) |

### Rules
- **Never hardcode hex colors** — always use `Theme.*`
- Test with both dark and light ambience; use `Theme.colorScheme` to detect
- Semi-transparent overlay: `Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity)`

---

## Permissions (Sailjail)

Declare in the `[X-Sailjail]` section of the `.desktop` file:

```ini
[X-Sailjail]
Permissions=Internet;Location
OrganizationName=org.example
ApplicationName=harbour-myapp
# ExecDBus=/usr/bin/harbour-myapp   # only if the app provides a D-Bus service
```

Harbour accepts only four keys here: `Permissions`, `OrganizationName`,
`ApplicationName`, and `ExecDBus`. `ExecDBus` must match the `Exec=` value.

### Harbour-allowed permissions

These are the only tokens accepted by the Harbour validator. The authoritative list is
[`allowed_permissions.conf`](https://github.com/sailfishos/sdk-harbour-rpmvalidator/blob/master/allowed_permissions.conf):

| Token | Access granted |
|---|---|
| `Audio` | Audio playback and recording |
| `Bluetooth` | Bluetooth hardware |
| `Camera` | Camera hardware |
| `Internet` | Data connection / internet |
| `Location` | GPS and positioning |
| `MediaIndexing` | Tracker media index (list files on device) |
| `Microphone` | Microphone recording |
| `NFC` | NFC hardware |
| `RemovableMedia` | Memory cards and USB sticks |
| `UserDirs` | Documents, Downloads, Music, Pictures, Public, Videos combined |
| `WebView` | Gecko-based WebView |
| `Documents` | Documents directory |
| `Downloads` | Downloads directory |
| `Music` | Music directory and playlists |
| `Pictures` | Pictures directory and thumbnails |
| `PublicDir` | `~/Public` directory |
| `Videos` | Videos directory and thumbnails |
| `Compatibility` | Helper binaries for older apps; no extra data or hardware access |
| `Secrets` | Sailfish Secrets daemon (since 4.5.0) |
| `Contacts` | Read/write contacts |
| `Accounts` | Create, modify, and delete accounts |

> Tokens such as `Calendar`, `Phone`, `Messages`, `Email`, and `AppLaunch` exist in
> sailjail-permissions but are **not** allowed for Harbour apps. Requesting them will
> fail validation.

### Development note

Sandboxing is bypassed when an app is launched from the Sailfish IDE or a terminal.
Reproduce a real user launch with the wrapper:

```bash
sailjail /usr/bin/harbour-myapp
```

---

## D-Bus Integration

Use D-Bus for inter-process communication. In QML, `DBusInterface` calls methods on
another service and `DBusAdaptor` exposes your app; in C++ use `QDBusInterface`,
`QDBusConnection`, and `QDBusReply`. Always check `iface.isValid()` and handle errors.

See `references/snippets.md` → `dbus-interface (QML)`, `dbus-interface (C++)`, and
`dbus-adaptor (QML)`. If your app provides a D-Bus service, add `ExecDBus=` to
`[X-Sailjail]` (see [Permissions](#permissions-sailjail)).

---

## Background Services

Use `Nemo.KeepAlive` for periodic work (`BackgroundJob` with `Heartbeat`) and to keep
the screen awake (`DisplayBlanking`). Always call `finished()` in `onTriggered` to
release the wakelock.

Long-running daemons run as a systemd **user** service: install the unit to
`%{_userunitdir}` and use `WantedBy=sailfish-user-session.target`.

See `references/snippets.md` → `background-service`, `keep-alive`, `systemd-user-service`.

---

## Notifications

Use `Nemo.Notifications`. Set `appName` to the package name and `appIcon` to an
installed icon path. Call `publish()` to show the notification, reuse `replacesId`
to update an existing one, and `close()` to dismiss.

See `references/snippets.md` → `notification`.

---

## Cover Pages

Use `CoverBackground` with a `CoverActionList`. Keep the cover lightweight and show
only essential state.

Rules:
- Maximum **2 CoverAction** items
- No heavy animations — keep CPU usage minimal
- Icons must use the `image://theme/icon-cover-*` scheme

See `references/snippets.md` → `cover-page` for the code.

---

## Pitfalls by Area

### Harbour submission mistakes
- ❌ Binary doesn't start with `harbour-`
- ❌ Using private/internal Qt or Silica APIs
- ❌ Versioned `Requires:` in the spec — Harbour only accepts unversioned requires
- ❌ Depending on OpenSSL 1.1 on SFOS 5.1+ — link OpenSSL 3
- ❌ Icon has rounded corners or shadows pre-applied
- ❌ Missing icon sizes (86, 108, 128, 172 px)
- ❌ Desktop file missing `Name`/`Exec`/`Icon` fields
- ❌ Requesting unnecessary permissions
- ❌ Hardcoded absolute paths — use `SailfishApp::pathTo()` or `Qt.resolvedUrl()`
- ❌ Using `QtQuick.Controls` — not whitelisted; use `Sailfish.Silica`

### QML pitfalls
- ❌ Hardcoded pixel sizes — use `Theme.fontSizeMedium` etc.
- ❌ Hardcoded colors — use `Theme.primaryColor` etc.
- ❌ Using bare `MouseArea` instead of `ListItem`/`BackgroundItem`
- ❌ Missing `VerticalScrollDecorator` in `SilicaListView`/`SilicaFlickable`
- ❌ Blocking the main thread — use `WorkerScript` or C++ async
- ❌ Loading heavy data before `PageStatus.Active`
- ❌ Mixing `anchors.fill` with `Column` children — use `width: parent.width`
- ❌ Forgetting `allowedOrientations` on every Page

### C++ pitfalls
- ❌ Not using `SailfishApp::main()` — it sets up QML paths automatically
- ❌ Blocking the GUI thread — use `QThread` / `QtConcurrent` / `QFuture`
- ❌ Manually deleting QML-owned objects — let QML manage lifetime
- ❌ Missing `Q_INVOKABLE` or `Q_PROPERTY` NOTIFY signals on exposed types
- ❌ Wrong `QStandardPaths` location — use `AppLocalDataLocation` for private storage

### CMake pitfalls
- ❌ Running plain `cmake` instead of `sfdk cmake` — missing cross-compilation toolchain
- ❌ Forgetting `set(CMAKE_AUTOMOC ON)` — `Q_OBJECT` macros won't expand
- ❌ Not linking `SAILFISHAPP_LIBRARIES` via `pkg_check_modules`
- ❌ Not passing `SAILFISHAPP_CFLAGS_OTHER` to `target_compile_options`
- ❌ Setting `CMAKE_INSTALL_PREFIX` — sfdk/RPM sets it; override causes misinstalls

### Permissions / Sailjail pitfalls
- ❌ No `[X-Sailjail]` section in `.desktop` — app runs under a restrictive default profile (SFOS ≥ 4.4)
- ❌ Missing `OrganizationName` / `ApplicationName` in `[X-Sailjail]`
- ❌ Shipping `Sandboxing=Disabled` — Harbour will reject; remove before submission
- ❌ `ExecDBus=` missing when app provides a D-Bus service — auto-start won't work
- ❌ Hardcoded paths outside auto-whitelisted dirs — use `QStandardPaths` and `OrganizationName`/`ApplicationName`
- ❌ Tracing left enabled in the shipped `.desktop` file — remove `--trace` and `--dbus-log` flags before release

### Threading pitfalls
- ❌ Updating QML properties from a non-GUI thread — use `Qt::QueuedConnection`
- ❌ Calling `QThread::sleep()` on the main thread — use `QTimer` instead
- ❌ Sharing non-thread-safe Qt objects across threads

### Storage pitfalls
- ❌ Writing to the app install directory — it's read-only; use `AppLocalDataLocation`
- ❌ Missing `QCoreApplication::setOrganizationName/setApplicationName` before `QSettings`
- ❌ Not checking return values of `QFile` operations
- ❌ Storing large user files in private app data — use `~/Downloads` or media locations

### GitHub Actions CI pitfalls
- ❌ Forgetting `submodules: recursive` — vendored deps won't be checked out
- ❌ Using `@master` for Sailfish OS ≥ 5.0 — use `coderus/github-sfos-build@sfos5`
- ❌ Passing `SailfishOS-<version>-<arch>` as `release` — `release` is the Docker tag only; set `arch` separately
- ❌ Using a Docker tag that does not exist — check https://hub.docker.com/r/coderus/sailfishos-platform-sdk/tags
- ❌ Building only `armv7hl` — always include `aarch64` for newer devices
- ❌ Secrets in workflow YAML — use GitHub Secrets for tokens, API keys

### OBS / Chum pitfalls
- ❌ Using a branch (not a tag/hash) as the Chum submission revision — Chum requires pinned revisions
- ❌ License not in SPDX format — OBS rpmlint will fail the build
- ❌ Spec `Name:` not matching OBS package name — submit will be rejected
- ❌ Missing or malformed Chum metadata — package won't render correctly in the Chum GUI
- ❌ Blank or comment lines inside the `%if 0%{?_chum}` block — it must stay one contiguous paragraph at the end of `%description`
- ❌ Using a patch-level Chum repo path on SFOS 5.1+ — use the rolling `5.2_<arch>` / `5.1_<arch>` repository
- ❌ BuildRequires not available in the selected repo — add Chum path to project Meta if needed

---

## Coding Conventions

Reference: https://docs.sailfishos.org/Develop/Apps/Coding_Conventions/

For platform contributions, follow the conventions of the upstream project. For Sailfish apps,
follow Qt C++ / QML conventions with the Sailfish-specific extensions below.

### C++ conventions (Qt-style)

- Follow the [Qt Coding Conventions](https://wiki.qt.io/Qt_Coding_Style) as the baseline.
- **Prefer Qt5 signal/slot connection syntax** (compile-time checked):
  ```cpp
  // Correct (Qt5 style)
  connect(sender, &Sender::valueChanged, receiver, &Receiver::updateValue);

  // Avoid (Qt4 string-based, no compile-time check)
  connect(sender, SIGNAL(valueChanged(int)), receiver, SLOT(updateValue(int)));
  ```
- **Prefer C++11 range-for** over index-based loops:
  ```cpp
  for (const auto &item : items) { ... }   // correct
  for (int i = 0; i < items.size(); ++i)  // avoid unless index is needed
  ```
- **Use CamelCase for namespace names** (e.g. `MyFeature`, not `my_feature`).
- Header guards: use `#pragma once` or `#ifndef MYCLASS_H` style consistently per file.
- One class per header/source file pair; filename matches class name.

### QML conventions (Sailfish-specific)

- **Omit `;` after JavaScript function lines** inside QML:
  ```qml
  // Correct
  onClicked: {
      doSomething()
      doOther()
  }

  // Avoid
  onClicked: {
      doSomething();
      doOther();
  }
  ```
- **Put spaces between conditional statements, code, and curly braces**:
  ```qml
  if (condition) { doSomething() }   // correct
  if(condition){doSomething()}        // avoid
  ```
- **Write short single-expression handlers on one line**:
  ```qml
  onClicked: doSomething()
  ```
- **Omit redundant default property assignments**:
  ```qml
  // Avoid — visible: true is the default
  Label { visible: true; text: "hello" }

  // Correct
  Label { text: "hello" }
  ```
- **Don't define `id` if the id is never used** — it just adds clutter.
- **Use braces even in one-line conditionals** to avoid bugs on later edits:
  ```qml
  if (x > 0) { doSomething() }   // correct
  if (x > 0) doSomething()       // avoid
  ```
- **Group related properties** using the grouped form when available:
  ```qml
  font { pixelSize: Theme.fontSizeMedium; bold: true }
  anchors { left: parent.left; right: parent.right; margins: Theme.paddingMedium }
  ```
- **Avoid unnecessary negatives** — prefer the positive form when both are equivalent:
  ```qml
  visible: ready         // correct
  visible: !notReady     // avoid
  ```
- **Keep similar properties together** — id → property declarations → property bindings →
  signal handlers → child items → states → transitions.
- **Mark private internal properties and functions** with a leading underscore:
  ```qml
  property int _internalCounter: 0
  function _resetState() { ... }
  ```

### Testing conventions

- **Prefer `compare()` over `verify()`** when checking values in QML tests:
  ```qml
  compare(item.text, "expected")   // gives a useful diff on failure
  verify(item.text === "expected") // only says "false"
  ```
- **Use `SignalSpy` instead of `wait()`** for asynchronous signal assertions:
  ```qml
  SignalSpy { id: spy; target: myObj; signalName: "dataChanged" }
  spy.wait()
  compare(spy.count, 1)
  ```

### Project and deployment conventions

**Application project hierarchy:**
```
harbour-myapp/
├── src/           C++ sources
├── qml/           QML files (top-level .qml = app root)
│   ├── pages/
│   ├── cover/
│   └── components/
├── rpm/           RPM spec + changelog stubs
├── translations/  .ts source files (compiled .qm shipped in RPM)
├── icons/         86×86 108×108 128×128 172×172 PNG
└── APPNAME.desktop
```

**Application deployment folders on device:**
```
/usr/bin/harbour-myapp               executable
/usr/share/harbour-myapp/qml/        QML files
/usr/share/harbour-myapp/translations/ compiled .qm files
/usr/share/applications/harbour-myapp.desktop
/usr/share/icons/hicolor/86x86/apps/harbour-myapp.png
/usr/share/icons/hicolor/108x108/apps/harbour-myapp.png
/usr/share/icons/hicolor/128x128/apps/harbour-myapp.png
/usr/share/icons/hicolor/172x172/apps/harbour-myapp.png
```

---

## Harbour Allowed APIs (extended)

Full list: https://docs.sailfishos.org/Develop/Apps/Harbour/Allowed_APIs/
Authoritative allowlists: https://github.com/sailfishos/sdk-harbour-rpmvalidator
Also see: https://harbour.jolla.com/faq

### Allowed C/C++ libraries

| Library group | Key packages |
|---|---|
| Qt 5 Core | Qt5Core, Qt5Qml, Qt5Quick, Qt5Gui, Qt5Network, Qt5Concurrent, Qt5DBus |
| Qt 5 additional | Qt5Multimedia, Qt5Sensors, Qt5Svg, Qt5Positioning, Qt5Location, Qt5WebSockets, Qt5Sql, Qt5Xml, Qt5XmlPatterns |
| Sailfish app | libsailfishapp, libmdeclarativecache5, libsailfishsilica |
| Sailfish Secrets | libsailfishsecrets, libsailfishcrypto, libsailfishsecretscrypto |
| Sailfish WebView | libsailfishwebengine, libqt5embedwidget |
| Sailfish Accounts | libsailfishaccounts |
| Amber | libamberwebauthorization, amber-qml-plugin-mpris |
| OpenGL / EGL | libEGL, libGLESv1_CM, libGLESv2 |
| Nemo | libnemonotifications-qt5, libnemothumbnailer-qt5, libkeepalive, libkeepalive-glib |
| Standard C/C++ | libc, libstdc++, libm, libpthread, librt, libdl, libgcc_s, libz, libresolv, ld-linux |
| System libraries | libmlite5, libpng16, libdbus-1, libcurl, libfontconfig, liblzma, libxml2, libbz2, libexpat, libsqlite3 |
| OpenSSL 3 | libcrypto.so.3, libssl.so.3 |
| Audio / Wayland | libpulse, libpulse-simple, libaudioresource; libwayland-client, libwayland-cursor, libwayland-egl |
| Multimedia | libogg, libvorbis, libvorbisenc, libvorbisfile, libsndfile |
| SDL2 | SDL2, SDL2_gfx, SDL2_image, SDL2_mixer, SDL2_net, SDL2_ttf |
| GLib | glib-2.0, gio-2.0, gmodule-2.0, gobject-2.0, gthread-2.0 (if unavoidable) |
| BluezQt | libKF5BluezQt.so.6 (supported since 4.5.0) |

### Allowed QML imports

| Import | Notes |
|---|---|
| `Sailfish.Silica 1.0` | Primary UI toolkit — always use this |
| `Sailfish.Pickers 1.0` | File and content pickers |
| `Sailfish.Share 1.0` | Sharing |
| `Sailfish.WebView 1.0` + `.Controls`/`.Pickers`/`.Popups` | Gecko-based WebView |
| `Sailfish.WebEngine 1.0` | Web engine helpers |
| `Sailfish.Secrets 1.0`, `Sailfish.Crypto 1.0` | Sailfish Secrets |
| `Sailfish.Media 1.0` | Media |
| `Sailfish.Contacts 1.0` | Contacts |
| `Sailfish.Accounts 1.0` | Accounts |
| `Sailfish.Bluetooth 1.0` | Bluetooth |
| `Sailfish.Telephony 1.0` | Telephony |
| `Amber.Mpris 1.0` | MPRIS media controls |
| `Amber.Web.Authorization 1.0` | OAuth2 flows |
| `QtQuick 2.x`, `QtQml 2.x` | Base QML types |
| `QtQml.Models 2.1–2.3` | Data models |
| `QtQuick.Window 2.x` | Window management |
| `QtQuick.Layouts 1.x` | Layouts |
| `QtQuick.LocalStorage 2.0` | Local storage |
| `QtQuick.Particles 2.0` | Particles |
| `QtQuick.XmlListModel 2.0` | XML list model |
| `QtWebSockets 1.0/1.1` | WebSockets |
| `Qt.labs.folderlistmodel 2.1` | Folder listing (since SFOS 4.6.0) |
| `QtMultimedia 5.x` | Audio/video playback |
| `QtSensors 5.x` | Hardware sensors |
| `QtPositioning 5.2/5.4` | Positioning |
| `QtLocation 5.x` | Maps and location |
| `QtFeedback 5.0` | Haptics |
| `QtGraphicalEffects 1.x` | Visual effects |
| `QtDBus 2.x` | D-Bus integration |
| `Nemo.KeepAlive 1.2` | Background wakelock + display blanking |
| `Nemo.Notifications 1.0` | System notifications |
| `Nemo.DBus 2.0` | Higher-level D-Bus QML helpers |
| `Nemo.Configuration 1.0` | Configuration |
| `Nemo.Thumbnailer 1.0` | Thumbnails |
| `Nemo.Time 1.0` | Time/date helpers |
| `org.nemomobile.contacts 1.0` | Contacts access |
| `org.freedesktop.contextkit 1.0` | ContextKit |
| `io.thp.pyotherside 1.x` | Python ↔ QML bridge |
| `org.kde.bluezqt 1.0` | Bluetooth |

Note: `Sailfish.Silica.private 1.0` is **not** allowed.

### Deprecated / dropped libraries and imports

- Deprecated in 5.1: `libssl.so.1.1`, `libcrypto.so.1.1` — link OpenSSL 3 instead
- Dropped in 5.1: `libpng15.so.15`, `libssl.so.10`, `libcrypto.so.10`
- Dropped in 4.5: `libQt5WebKit.so.5`, `QtWebKit 3.0`
- Deprecated QML import: `qt5-qtdeclarative-import-positioning` — use `qml(QtPositioning)`
- Renamed imports: `org.nemomobile.notifications/dbus/configuration/thumbnailer` → `Nemo.*`

### Disallowed APIs and QML imports (Harbour will reject)
- Direct use of `libcontentaction` (C++)
- `QtQuick.Controls` — use `Sailfish.Silica` instead
- `QtQuick.Controls 2.x` — same, not whitelisted
- Any `*.private` import
- `com.jolla.*` — internal Jolla APIs, not stable

### Harbour FAQ highlights
- Check the current package size limits in the [Harbour FAQ](https://harbour.jolla.com/faq)
- App must be **self-contained** — do not depend on packages not in the allowed list
- No network access during install/uninstall (`%post`, `%preun` scriptlets must be offline)
- No `setuid`/`setgid` binaries
- No kernel modules
