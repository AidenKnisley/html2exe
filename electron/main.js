'use strict';

const { app, BrowserWindow, dialog, ipcMain } = require('electron');
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

let mainWindow = null;
let activeBuild = null;

function getBackendPath() {
  if (app.isPackaged) {
    return path.join(process.resourcesPath, 'bin', 'html2exe');
  }
  return path.resolve(__dirname, '..', 'build', 'html2exe');
}

function sendToWindow(channel, payload) {
  if (mainWindow && !mainWindow.isDestroyed()) {
    mainWindow.webContents.send(channel, payload);
  }
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 980,
    height: 760,
    minWidth: 760,
    minHeight: 620,
    title: 'HTML2Exe',
    backgroundColor: '#101116',
    show: false,
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true
    }
  });

  mainWindow.once('ready-to-show', () => mainWindow.show());
  mainWindow.loadFile(path.join(__dirname, 'index.html'));
  mainWindow.on('closed', () => {
    mainWindow = null;
  });
}

function validatePath(value, label) {
  if (typeof value !== 'string' || value.trim().length === 0) {
    throw new Error(`${label} is required.`);
  }
  return value.trim();
}

ipcMain.handle('app:defaults', () => ({
  output: path.join(app.getPath('desktop'), 'HTML2Exe-Builds'),
  backend: getBackendPath()
}));

ipcMain.handle('dialog:html', async () => {
  const result = await dialog.showOpenDialog(mainWindow, {
    title: 'Choose an HTML file',
    properties: ['openFile'],
    filters: [{ name: 'HTML files', extensions: ['html', 'htm'] }]
  });
  return result.canceled ? null : result.filePaths[0];
});

ipcMain.handle('dialog:folder', async () => {
  const result = await dialog.showOpenDialog(mainWindow, {
    title: 'Choose a website folder',
    properties: ['openDirectory']
  });
  return result.canceled ? null : result.filePaths[0];
});

ipcMain.handle('dialog:output', async () => {
  const result = await dialog.showOpenDialog(mainWindow, {
    title: 'Choose the output folder',
    properties: ['openDirectory', 'createDirectory']
  });
  return result.canceled ? null : result.filePaths[0];
});

ipcMain.handle('dialog:icon', async () => {
  const result = await dialog.showOpenDialog(mainWindow, {
    title: 'Choose a PNG app icon',
    properties: ['openFile'],
    filters: [{ name: 'PNG image', extensions: ['png'] }]
  });
  return result.canceled ? null : result.filePaths[0];
});

ipcMain.handle('build:start', async (event, options) => {
  if (activeBuild) {
    throw new Error('A build is already running.');
  }

  const backend = getBackendPath();
  if (!fs.existsSync(backend)) {
    throw new Error(`C++ backend not found at ${backend}. Run ./scripts/setup.sh first.`);
  }

  const input = validatePath(options?.input, 'Choose an HTML file or website folder');
  const name = validatePath(options?.name, 'Application name');
  const output = validatePath(options?.output, 'Output folder');
  const format = ['appimage', 'deb', 'dir'].includes(options?.format) ? options.format : 'appimage';

  const args = ['build', '--input', input, '--name', name, '--output', output, '--format', format];
  if (typeof options?.icon === 'string' && options.icon.trim()) {
    args.push('--icon', options.icon.trim());
  }

  const child = spawn(backend, args, {
    cwd: path.dirname(backend),
    env: process.env,
    stdio: ['ignore', 'pipe', 'pipe']
  });
  activeBuild = child;

  child.stdout.setEncoding('utf8');
  child.stderr.setEncoding('utf8');
  child.stdout.on('data', (chunk) => sendToWindow('build:log', { stream: 'stdout', text: chunk }));
  child.stderr.on('data', (chunk) => sendToWindow('build:log', { stream: 'stderr', text: chunk }));
  child.on('error', (error) => {
    activeBuild = null;
    sendToWindow('build:finished', { code: 1, error: error.message });
  });
  child.on('close', (code, signal) => {
    activeBuild = null;
    sendToWindow('build:finished', {
      code: Number.isInteger(code) ? code : 1,
      signal: signal || null
    });
  });

  return { started: true };
});

app.whenReady().then(() => {
  app.setAppUserModelId('com.html2exe.desktop');
  createWindow();
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
