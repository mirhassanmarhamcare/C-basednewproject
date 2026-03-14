# NexusDM — Phase 2: Qt6 GUI

Premium dark download manager UI built with Qt6 Widgets.
Matches the Apple-style mockup exactly.

---

## New in Phase 2

- **Frameless window** with macOS-style traffic light buttons (red/yellow/green)
- **Custom title bar** — draggable, "Nexus / MANAGER" branding
- **Toolbar** — Add URL (blue), icon-only controls, search bar + gear pushed right
- **Sidebar** — Category on top (All files, Documents, Videos, Programs, Other) then Queue (Active, Paused, Done, Failed) with colored icon tiles and count badges
- **Download table** — fully custom painted rows: file type icons, thin progress bars, status chips
- **Speed graph** — real-time bar chart with MB/s, ETA, connections KPIs
- **Add URL dialog** — fade-in modal, URL validation, filename + folder picker
- **System tray** — minimize to tray, double-click to restore
- **500ms refresh** — sidebar counts update live

---

## Build

### Step 1 — Install Qt6

```bash
# MSYS2 MinGW64
pacman -S mingw-w64-x86_64-qt6-base mingw-w64-x86_64-qt6-tools
```

### Step 2 — Set up project structure

Place Phase 2 GUI files next to your Phase 1 folder:

```
NexusProject/
├── src/                  ← Phase 1 engine sources
│   ├── DownloadTask.cpp
│   ├── DownloadManager.cpp
│   ├── HttpUtils.cpp
│   └── Database.cpp
├── include/              ← Phase 1 headers
│   ├── DownloadTask.h
│   ├── DownloadManager.h
│   ├── HttpUtils.h
│   └── Database.h
└── gui/                  ← This folder (Phase 2)
    ├── CMakeLists.txt
    ├── src/
    └── include/
```

### Step 3 — Build

```bash
cd gui
export PATH=/mingw64/bin:$PATH
mkdir build && cd build
cmake .. -G "MinGW Makefiles" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_MAKE_PROGRAM=/mingw64/bin/mingw32-make.exe \
  -DCMAKE_CXX_COMPILER=/mingw64/bin/g++.exe
/mingw64/bin/mingw32-make.exe
```

### Step 4 — Run

```bash
./bin/NexusDM.exe
```

---

## Project Structure

```
gui/
├── CMakeLists.txt
├── include/
│   ├── Theme.h               # All design tokens + master stylesheet
│   ├── MainWindow.h          # Main window
│   ├── SidebarWidget.h       # Sidebar with filter nav
│   ├── DownloadTableWidget.h # Download list + custom delegate
│   ├── SpeedGraphWidget.h    # Real-time speed bars
│   └── AddUrlDialog.h        # Add URL popup
└── src/
    ├── main.cpp
    ├── MainWindow.cpp
    ├── SidebarWidget.cpp
    ├── DownloadTableWidget.cpp
    ├── SpeedGraphWidget.cpp
    └── AddUrlDialog.cpp
```

---

## Roadmap

| Phase | Status | What |
|-------|--------|------|
| 1 | ✅ | Core engine: libcurl chunking, queue, SQLite, CLI |
| 2 | ✅ | Qt6 GUI: premium dark UI matching mockup |
| 3 | 🔜 | Browser extension integration |
| 4 | 🔜 | HLS/m3u8 + FFmpeg merge |
| 5 | 🔜 | Scheduler, speed limiter, categories |
