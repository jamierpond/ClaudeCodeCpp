// Electron main process: starts claude-agent-host on a free loopback port,
// opens the window on it, and stops the host when the window closes or the
// process is interrupted.
//
//   electron main.cjs <claude-agent-host> [host arguments...]

const { app, BrowserWindow, dialog, ipcMain } = require('electron');
const { spawn } = require('node:child_process');
const path = require('node:path');

const [hostExecutable, ...hostArguments] = process.argv.slice(app.isPackaged ? 1 : 2);
const windowWidth = 1280;
const windowHeight = 820;
let host;

function stopHost() {
  if (host && host.exitCode === null) host.kill('SIGTERM');
}

function startHost() {
  host = spawn(hostExecutable, ['--port', '0', ...hostArguments], { stdio: ['ignore', 'inherit', 'pipe'] });
  return new Promise((resolve, reject) => {
    let stderr = '';
    host.stderr.on('data', chunk => {
      stderr += chunk;
      process.stderr.write(chunk);
      const match = /listening on (ws:\/\/[^\s]+)/.exec(stderr);
      if (match) resolve(match[1]);
    });
    host.on('exit', code => reject(new Error(`claude-agent-host exited with ${code}: ${stderr}`)));
  });
}

async function openWindow() {
  const url = await startHost();
  const window = new BrowserWindow({
    width: windowWidth,
    height: windowHeight,
    title: 'Claude sessions (AHP)',
    webPreferences: { preload: path.join(__dirname, 'preload.cjs'), contextIsolation: true },
  });
  await window.loadFile(path.join(__dirname, 'index.html'), { query: { host: url } });
}

ipcMain.handle('choose-folder', async () => {
  const result = await dialog.showOpenDialog({ properties: ['openDirectory'] });
  return result.canceled ? undefined : result.filePaths[0];
});

for (const signal of ['SIGINT', 'SIGTERM']) {
  process.on(signal, () => {
    stopHost();
    app.quit();
  });
}

app.on('window-all-closed', () => {
  stopHost();
  app.quit();
});
app.on('quit', stopHost);

app.whenReady().then(openWindow).catch(error => {
  console.error(error);
  stopHost();
  app.exit(1);
});
