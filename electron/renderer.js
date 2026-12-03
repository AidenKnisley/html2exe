'use strict';

const $ = (id) => document.getElementById(id);
const inputPath = $('input-path');
const appName = $('app-name');
const outputPath = $('output-path');
const iconPath = $('icon-path');
const format = $('format');
const buildButton = $('build-button');
const logOutput = $('log-output');
const buildState = $('build-state');
const buildNote = $('build-note');

let sourceKind = 'file';
let running = false;

function appendLog(payload) {
  const text = payload?.text || '';
  if (!text) return;
  if (logOutput.textContent === 'HTML2Exe is ready. Choose a source to get started.') {
    logOutput.textContent = '';
  }
  logOutput.textContent += text;
  logOutput.scrollTop = logOutput.scrollHeight;
}

function setRunning(value) {
  running = value;
  buildButton.disabled = value;
  buildButton.innerHTML = value
    ? '<span>Building…</span><span class="spinner"></span>'
    : '<span>Build application</span><span class="arrow">→</span>';
  buildState.classList.toggle('is-building', value);
  buildState.innerHTML = value
    ? '<span class="state-dot"></span> BUILD IN PROGRESS'
    : '<span class="state-dot"></span> READY TO BUILD';
  if (value) buildNote.textContent = 'Keep this window open while the C++ builder runs.';
}

async function chooseSource(kind) {
  try {
    const selected = kind === 'file'
      ? await window.html2exe.chooseHtml()
      : await window.html2exe.chooseFolder();
    if (selected) {
      inputPath.value = selected;
      sourceKind = kind;
      if (kind === 'file' && appName.value === 'My HTML App') {
        appName.value = selected.split(/[\\/]/).pop().replace(/\.html?$/i, '') || appName.value;
      } else if (kind === 'folder' && appName.value === 'My HTML App') {
        appName.value = selected.split(/[\\/]/).filter(Boolean).pop() || appName.value;
      }
    }
  } catch (error) {
    appendLog({ text: `\n[GUI ERROR] ${error.message}\n` });
  }
}

$('choose-file').addEventListener('click', () => chooseSource('file'));
$('choose-folder').addEventListener('click', () => chooseSource('folder'));
$('choose-output').addEventListener('click', async () => {
  const selected = await window.html2exe.chooseOutput();
  if (selected) outputPath.value = selected;
});
$('choose-icon').addEventListener('click', async () => {
  const selected = await window.html2exe.chooseIcon();
  if (selected) iconPath.value = selected;
});
$('clear-log').addEventListener('click', () => {
  logOutput.textContent = 'Console cleared.\n';
});

buildButton.addEventListener('click', async () => {
  if (running) return;
  if (!inputPath.value.trim()) {
    buildNote.textContent = 'Choose an HTML file or website folder first.';
    inputPath.focus();
    return;
  }
  if (!appName.value.trim()) {
    buildNote.textContent = 'Enter a name for the desktop app.';
    appName.focus();
    return;
  }
  if (!outputPath.value.trim()) {
    buildNote.textContent = 'Choose an output folder.';
    return;
  }

  logOutput.textContent = `Starting build for ${appName.value.trim()}…\n\n`;
  setRunning(true);
  try {
    await window.html2exe.startBuild({
      input: inputPath.value.trim(),
      name: appName.value.trim(),
      output: outputPath.value.trim(),
      format: format.value,
      icon: iconPath.value.trim()
    });
  } catch (error) {
    appendLog({ text: `\n[GUI ERROR] ${error.message}\n` });
    setRunning(false);
  }
});

window.html2exe.onLog(appendLog);
window.html2exe.onFinished((result) => {
  setRunning(false);
  if (result.code === 0) {
    buildState.innerHTML = '<span class="state-dot success"></span> BUILD COMPLETE';
    buildNote.textContent = `Your application was created in ${outputPath.value}`;
    appendLog({ text: '\n[HTML2EXE] Build completed successfully.\n' });
  } else {
    buildState.innerHTML = '<span class="state-dot error"></span> BUILD FAILED';
    buildNote.textContent = 'Check the build output below for the error.';
    appendLog({ text: `\n[HTML2EXE] Build failed (exit code ${result.code}).\n` });
  }
});

window.html2exe.getDefaults().then((defaults) => {
  if (!outputPath.value) outputPath.value = defaults.output;
}).catch((error) => {
  buildNote.textContent = `Could not read defaults: ${error.message}`;
});
