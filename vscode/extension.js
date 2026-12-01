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
  context.subscriptions.push(vscode.commands.registerCommand('tasm2.check', () => {
    const editor = vscode.window.activeTextEditor;
    if (editor) {
      editor.document.save().then(() => checkDocument(editor.document, diagnostics));
    }
  }));

  context.subscriptions.push(vscode.workspace.onDidSaveTextDocument(document => checkDocument(document, diagnostics)));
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
