'use strict';

const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('html2exe', {
  getDefaults: () => ipcRenderer.invoke('app:defaults'),
  chooseHtml: () => ipcRenderer.invoke('dialog:html'),
  chooseFolder: () => ipcRenderer.invoke('dialog:folder'),
  chooseOutput: () => ipcRenderer.invoke('dialog:output'),
  chooseIcon: () => ipcRenderer.invoke('dialog:icon'),
  startBuild: (options) => ipcRenderer.invoke('build:start', options),
  onLog: (callback) => {
    const listener = (_event, payload) => callback(payload);
    ipcRenderer.on('build:log', listener);
    return () => ipcRenderer.removeListener('build:log', listener);
  },
  onFinished: (callback) => {
    const listener = (_event, payload) => callback(payload);
    ipcRenderer.on('build:finished', listener);
    return () => ipcRenderer.removeListener('build:finished', listener);
  }
});
