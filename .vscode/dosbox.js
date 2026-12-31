// Lanza un programa de run/ en el DOSBox incluido en vendor/dosbox.
// Uso: node .vscode/dosbox.js fort.exe [argumentos del programa]
const { spawn } = require('child_process');
const path = require('path');

const root = path.resolve(__dirname, '..');
const command = process.argv.slice(2).join(' ') || 'fort.exe';

const dosbox = spawn(path.join(root, 'vendor', 'dosbox', 'dosbox.exe'), [
  '--noprimaryconf', '--nolocalconf', '--conf', 'dosbox.conf',
  '-c', 'mount c .', '-c', 'c:', '-c', command, '--exit',
], { cwd: path.join(root, 'run'), stdio: 'inherit' });

dosbox.on('error', (e) => { console.error(`No se puede lanzar DOSBox: ${e.message}`); process.exit(1); });
dosbox.on('exit', (code) => process.exit(code ?? 1));
