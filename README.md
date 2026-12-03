# HTML2Exe

HTML2Exe turns an HTML page or a local website folder into a Linux desktop application. It has a **C++17 command-line builder first**, plus a small **Electron GUI** that calls the same C++ program.

The first version targets Linux (x86-64 on a typical Linux Mint laptop) and supports three output styles:

- **AppImage** — one portable executable file.
- **DEB** — a package for Linux Mint, Ubuntu, and Debian-based systems.
- **Folder (`dir`)** — an unpacked app directory for testing or manual distribution.

The website's HTML, CSS, JavaScript, images, and other local files are copied into the generated application. External network resources remain external and still need an internet connection.

## Requirements

- Linux
- `g++` with C++17 support
- CMake 3.16+
- Node.js **22.12.0 or newer** and npm (Node.js 26 LTS is selected in `.nvmrc`)
- Internet access for the first npm/Electron download

Your previous Node 18 installation is too old for the pinned Electron 45 runtime. Switch to Node 26 LTS before running setup. With `nvm` installed:

```bash
nvm install 26
nvm use 26
```

On Linux Mint, install the native build tools with:

```bash
sudo apt update
sudo apt install build-essential cmake
```

## Setup

From this folder:

```bash
chmod +x scripts/setup.sh
./scripts/setup.sh
```

This compiles `src/main.cpp` into `build/html2exe` and installs the Electron GUI dependencies.

## CLI usage

```bash
./build/html2exe help
```

Build from a website folder containing `index.html`:

```bash
./build/html2exe build \
  --input "$HOME/Desktop/my-website" \
  --name "My Website" \
  --output "$HOME/Desktop/HTML2Exe-Builds" \
  --format appimage
```

Build from a specific HTML file. Its parent folder is copied too, so sibling CSS, JavaScript, and image files stay with it:

```bash
./build/html2exe build \
  --input "$HOME/Desktop/my-website/index.html" \
  --name "My Website" \
  --format deb
```

Use a non-default entry page in a folder:

```bash
./build/html2exe build \
  --input ./my-site \
  --entry pages/home.html \
  --name "My Site" \
  --format dir
```

Add a PNG icon:

```bash
./build/html2exe build -i ./my-site -n "My Site" --icon ./icon.png -f appimage
```

Available formats are `appimage`, `deb`, and `dir`. The default output folder is `./dist` relative to the current terminal directory. The builder prints the exact output file path when it finishes.

Short flags: `-i` input, `-n` name, `-o` output, `-f` format.

## GUI

Start the graphical interface with:

```bash
./build/html2exe gui
```

Or use:

```bash
npm run gui
```

Choose an HTML file or a website folder, set the app name and output folder, then press **Build application**. The output panel shows the live C++ builder log.

## Package HTML2Exe itself

To make an AppImage of the HTML2Exe utility:

```bash
npm run dist
```

The packaged utility includes the compiled C++ backend as an Electron extra resource.

## How it works

1. The C++ CLI validates the selected file/folder and copies the website into a temporary staging directory.
2. It writes a small Electron main process that opens the selected local HTML entry page.
3. It installs the pinned Electron and electron-builder packages in the staging directory.
4. electron-builder creates the selected Linux package in your output directory.
5. The temporary staging directory is removed after the build.

The generated website window has `nodeIntegration: false`, `contextIsolation: true`, and `sandbox: true`. The packaged page does not receive Node.js access. Requests to open new HTTP/HTTPS windows are sent to the system browser.

## Current limitations

- Linux builds only; Windows `.exe` and macOS `.app` output are not implemented yet.
- This creates an Electron desktop wrapper around the HTML site; it does not translate HTML into native machine code.
- For a folder input, the default entry is `index.html` or `index.htm`. Use `--entry` for another filename.
- Symlinks, `.git`, and `node_modules` are excluded while copying the website. Keep production assets in ordinary files inside the selected site folder.
- The setup step installs Electron and electron-builder once in the project. The C++ builder reuses those installed dependencies. If you run the standalone C++ binary without the project's `node_modules`, it falls back to installing the packaging dependencies in its temporary staging folder. Internet access is required for the initial dependency download.

## Project layout

```text
html2exe/
├── CMakeLists.txt
├── src/main.cpp             # C++ CLI and packaging orchestration
├── electron/                # Electron GUI
│   ├── main.js
│   ├── preload.js
│   ├── index.html
│   ├── renderer.js
│   └── styles.css
├── scripts/
│   ├── setup.sh
│   └── run-cli.sh
├── package.json
└── README.md
```


