// Starts `eliz lsp`, the compiler's language server, which reports the compiler's own errors
// and warnings as you type, with their fixes as quick fixes.

import * as fs from 'fs';
import * as path from 'path';
import * as vscode from 'vscode';
import { LanguageClient, LanguageClientOptions, ServerOptions } from 'vscode-languageclient/node';

let client: LanguageClient | undefined;
let warnedMissing = false;

/** The compiler to run: the `eliz.compilerPath` setting, else the `eliz` on the PATH. */
export function findCompiler(): string | undefined {
    const setting = vscode.workspace.getConfiguration('eliz').get<string>('compilerPath', '').trim();
    if (setting) {
        const folder = vscode.workspace.workspaceFolders?.[0]?.uri.fsPath;
        const full = path.isAbsolute(setting) || !folder ? setting : path.join(folder, setting);
        return isFile(full) ? full : undefined;
    }
    const exe = process.platform === 'win32' ? 'eliz.exe' : 'eliz';
    for (const dir of (process.env.PATH ?? '').split(path.delimiter)) {
        if (dir && isFile(path.join(dir, exe))) return path.join(dir, exe);
    }
    return undefined;
}

/** Starts the server; false when there's no compiler to run, so the extension's own checks stay on. */
export async function startServer(output: vscode.OutputChannel): Promise<boolean> {
    const compiler = findCompiler();
    if (!compiler) {
        warnMissing();
        return false;
    }

    const serverOptions: ServerOptions = { command: compiler, args: ['lsp'] };
    const clientOptions: LanguageClientOptions = {
        documentSelector: [{ scheme: 'file', language: 'eliz' }],
        initializationOptions: { importPaths: importPaths() },
        outputChannel: output,
    };
    client = new LanguageClient('eliz', 'Eliz', serverOptions, clientOptions);
    try {
        await client.start();
        output.appendLine(`Started ${compiler} lsp`);
        return true;
    } catch (error) {
        output.appendLine(`Couldn't start ${compiler} lsp: ${error}`);
        client = undefined;
        return false;
    }
}

export async function stopServer() {
    const running = client;
    client = undefined;
    await running?.stop();
}

export function serverRunning(): boolean {
    return client !== undefined;
}

/** `eliz.importPaths`, with relative ones made full from the workspace folder. */
function importPaths(): string[] {
    const folder = vscode.workspace.workspaceFolders?.[0]?.uri.fsPath;
    const paths = vscode.workspace.getConfiguration('eliz').get<string[]>('importPaths', []);
    return paths.map((p) => (path.isAbsolute(p) || !folder ? p : path.join(folder, p)));
}

function warnMissing() {
    if (warnedMissing) return;
    warnedMissing = true;
    const open = 'Set the Compiler Path';
    vscode.window
        .showInformationMessage("Eliz: the compiler wasn't found, so its errors only show when you build. Put eliz on the PATH, or set eliz.compilerPath.", open)
        .then((choice) => {
            if (choice === open) vscode.commands.executeCommand('workbench.action.openSettings', 'eliz.compilerPath');
        });
}

function isFile(p: string): boolean {
    try {
        return fs.statSync(p).isFile();
    } catch {
        return false;
    }
}
