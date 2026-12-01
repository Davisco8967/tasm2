const vscode = require('vscode');
const { execFile } = require('child_process');

function setting(name) {
  return vscode.workspace.getConfiguration('tasm2').get(name);
}

// The program runs as the terminal's own process instead of being typed into
// a shell: typing `"tasm2" "run" "file.asm"` fails in PowerShell, the default
// terminal on Windows, and paths with spaces need no quoting this way.
function runInTerminal(program, args, document) {
  document.save().then(() => {
    vscode.window.terminals.filter(t => t.name === 'TASM2').forEach(t => t.dispose());
    const terminal = vscode.window.createTerminal({ name: 'TASM2', shellPath: program, shellArgs: args });
    terminal.show();
  });
}

let missingWarningShown = false;

/* ---------- Flowchart panel ---------- */

let flowPanel = null;
let flowDocument = null;
let flowAssembly = false;

function flowHtml(svg, message) {
  const body = svg ? svg : `<p class="msg">${message}</p>`;
  return `<!doctype html><html lang="it"><head><meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'">
<style>
  body { margin: 0; padding: 12px 16px; background: var(--vscode-editor-background); color: var(--vscode-foreground); font-family: var(--vscode-font-family); }
  .bar { display: flex; gap: 6px; align-items: center; margin-bottom: 12px; position: sticky; top: 0; padding: 6px 0; background: var(--vscode-editor-background); }
  button { border: 1px solid var(--vscode-button-border, transparent); background: var(--vscode-button-secondaryBackground); color: var(--vscode-button-secondaryForeground); padding: 4px 10px; border-radius: 3px; cursor: pointer; }
  button.on { background: var(--vscode-button-background); color: var(--vscode-button-foreground); }
  .hint { opacity: 0.7; font-size: 12px; margin-left: 8px; }
  .msg { opacity: 0.8; }
  svg { max-width: 100%; height: auto; }
</style></head><body>
<div class="bar">
  <button id="pseudo" class="${flowAssembly ? '' : 'on'}">Pseudocodice</button>
  <button id="asm" class="${flowAssembly ? 'on' : ''}">Assembly</button>
  <button id="save">Salva SVG</button>
  <span class="hint">Si aggiorna quando salvi il file.</span>
</div>
${body}
<script>
  const vscode = acquireVsCodeApi();
  document.getElementById('pseudo').onclick = () => vscode.postMessage({ type: 'mode', assembly: false });
  document.getElementById('asm').onclick = () => vscode.postMessage({ type: 'mode', assembly: true });
  document.getElementById('save').onclick = () => vscode.postMessage({ type: 'save' });
</script></body></html>`;
}

function flowArgs(document, theme) {
  const args = ['flow', document.fileName, '--theme', theme];
  if (flowAssembly) {
    args.push('--asm');
  }
  return args;
}

function currentTheme() {
  const kind = vscode.window.activeColorTheme.kind;
  return (kind === vscode.ColorThemeKind.Light || kind === vscode.ColorThemeKind.HighContrastLight) ? 'light' : 'dark';
}

function refreshFlow() {
  if (!flowPanel || !flowDocument) {
    return;
  }
  flowPanel.title = 'Diagramma: ' + flowDocument.fileName.split(/[\\/]/).pop();
  execFile(setting('path'), flowArgs(flowDocument, currentTheme()), { maxBuffer: 16 * 1024 * 1024 }, (error, stdout, stderr) => {
    if (!flowPanel) {
      return;
    }
    if (error && error.code === 'ENOENT') {
      flowPanel.webview.html = flowHtml('', 'Programma "tasm2" non trovato. Installa i programmi da terminale o imposta tasm2.path.');
      return;
    }
    if (error) {
      flowPanel.webview.html = flowHtml('', 'Il diagramma compare quando il programma non contiene errori.<br>' +
        String(stderr || '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/\n/g, '<br>'));
      return;
    }
    flowPanel.webview.html = flowHtml(stdout, '');
  });
}

function saveFlow() {
  if (!flowDocument) {
    return;
  }
  const target = vscode.Uri.file(flowDocument.fileName.replace(/\.asm$/i, '') + '-diagramma.svg');
  vscode.window.showSaveDialog({ defaultUri: target, filters: { 'Immagine SVG': ['svg'] } }).then(uri => {
    if (!uri) {
      return;
    }
    execFile(setting('path'), flowArgs(flowDocument, 'light'), { maxBuffer: 16 * 1024 * 1024 }, (error, stdout) => {
      if (error) {
        vscode.window.showErrorMessage('TASM2: impossibile creare il diagramma. Correggi prima gli errori.');
        return;
      }
      vscode.workspace.fs.writeFile(uri, Buffer.from(stdout, 'utf8')).then(() => {
        vscode.window.showInformationMessage('TASM2: diagramma salvato in ' + uri.fsPath);
      });
    });
  });
}

function showFlow(document) {
  flowDocument = document;
  if (flowPanel) {
    flowPanel.reveal(vscode.ViewColumn.Beside, true);
  } else {
    flowPanel = vscode.window.createWebviewPanel('tasm2Flow', 'Diagramma di flusso', { viewColumn: vscode.ViewColumn.Beside, preserveFocus: true },
      { enableScripts: true });
    flowPanel.onDidDispose(() => { flowPanel = null; });
    flowPanel.webview.onDidReceiveMessage(message => {
      if (message.type === 'mode') {
        flowAssembly = message.assembly;
        refreshFlow();
      } else if (message.type === 'save') {
        saveFlow();
      }
    });
  }
  refreshFlow();
}

function checkDocument(document, diagnostics) {
  if (document.languageId !== 'asm8086' || document.uri.scheme !== 'file') {
    return;
  }
  execFile(setting('path'), ['check', document.fileName, '--json'], (error, stdout) => {
    if (error && error.code === 'ENOENT') {
      if (!missingWarningShown) {
        missingWarningShown = true;
        vscode.window.showWarningMessage('TASM2: programma "tasm2" non trovato. Installa la CLI o imposta tasm2.path.');
      }
      return;
    }
    let errors = [];
    try {
      errors = JSON.parse(stdout || '[]');
    } catch (parseError) {
      return;
    }
    const items = errors.map(item => {
      const line = Math.max(0, Math.min(item.line - 1, document.lineCount - 1));
      const range = document.lineAt(line).range;
      const diagnostic = new vscode.Diagnostic(range, item.message, vscode.DiagnosticSeverity.Error);
      diagnostic.source = 'TASM2';
      return diagnostic;
    });
    diagnostics.set(document.uri, items);
  });
}

function activate(context) {
  const diagnostics = vscode.languages.createDiagnosticCollection('tasm2');
  context.subscriptions.push(diagnostics);

  context.subscriptions.push(vscode.commands.registerCommand('tasm2.run', () => {
    const editor = vscode.window.activeTextEditor;
    if (editor) {
      runInTerminal(setting('path'), ['run', editor.document.fileName], editor.document);
    }
  }));
  context.subscriptions.push(vscode.commands.registerCommand('tasm2.debug', () => {
    const editor = vscode.window.activeTextEditor;
    if (editor) {
      runInTerminal(setting('tuiPath'), [editor.document.fileName], editor.document);
    }
  }));
  context.subscriptions.push(vscode.commands.registerCommand('tasm2.flow', () => {
    const editor = vscode.window.activeTextEditor;
    if (editor) {
      editor.document.save().then(() => showFlow(editor.document));
    }
  }));
  context.subscriptions.push(vscode.window.onDidChangeActiveColorTheme(() => refreshFlow()));
  context.subscriptions.push(vscode.commands.registerCommand('tasm2.check', () => {
    const editor = vscode.window.activeTextEditor;
    if (editor) {
      editor.document.save().then(() => checkDocument(editor.document, diagnostics));
    }
  }));

  context.subscriptions.push(vscode.workspace.onDidSaveTextDocument(document => {
    checkDocument(document, diagnostics);
    if (flowDocument && document.uri.toString() === flowDocument.uri.toString()) {
      refreshFlow();
    }
  }));
  context.subscriptions.push(vscode.workspace.onDidOpenTextDocument(document => checkDocument(document, diagnostics)));
  context.subscriptions.push(vscode.workspace.onDidCloseTextDocument(document => diagnostics.delete(document.uri)));
  vscode.workspace.textDocuments.forEach(document => checkDocument(document, diagnostics));

  context.subscriptions.push(vscode.languages.registerHoverProvider('asm8086', {
    provideHover(document, position) {
      const range = document.getWordRangeAtPosition(position, /[.@]?[A-Za-z][A-Za-z0-9]*/);
      if (!range) {
        return null;
      }
      const word = document.getText(range);
      return new Promise(resolve => {
        execFile(setting('path'), ['doc', word], (error, stdout) => {
          if (error || !stdout) {
            resolve(null);
            return;
          }
          const markdown = new vscode.MarkdownString();
          markdown.appendCodeblock(stdout.trim(), 'text');
          resolve(new vscode.Hover(markdown, range));
        });
      });
    }
  }));
}

function deactivate() {}

module.exports = { activate, deactivate };
