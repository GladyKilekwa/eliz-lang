import * as vscode from 'vscode';
import { CompletionProvider, TRIGGERS } from './features/completion';
import { registerDiagnostics } from './features/diagnostics';
import { DefinitionProvider, HoverProvider, ImportLinkProvider, OutlineProvider } from './features/navigation';
import { SignatureProvider } from './features/signature';
import { serverRunning, startServer, stopServer } from './server';
import { ElizIndex } from './workspace';

export async function activate(context: vscode.ExtensionContext) {
    const index = new ElizIndex();
    const eliz: vscode.DocumentSelector = { language: 'eliz' };
    const l = vscode.languages;
    const output = vscode.window.createOutputChannel('Eliz');

    context.subscriptions.push(
        output,
        l.registerCompletionItemProvider(eliz, new CompletionProvider(index), ...TRIGGERS),
        l.registerHoverProvider(eliz, new HoverProvider(index)),
        l.registerDefinitionProvider(eliz, new DefinitionProvider(index)),
        l.registerSignatureHelpProvider(eliz, new SignatureProvider(index), { triggerCharacters: ['(', ','], retriggerCharacters: [')'] }),
        l.registerDocumentSymbolProvider(eliz, new OutlineProvider(index)),
        l.registerDocumentLinkProvider(eliz, new ImportLinkProvider(index)),
    );

    // The compiler's language server reports every error, missing imports included; without
    // it, the extension still warns about imports it can't find.
    await startServer(output);
    const recheck = registerDiagnostics(context, index, () => !serverRunning());

    const restart = async () => {
        await stopServer();
        await startServer(output);
        recheck();
    };
    context.subscriptions.push(
        vscode.commands.registerCommand('eliz.restartServer', restart),
        vscode.workspace.onDidChangeConfiguration((e) => {
            if (e.affectsConfiguration('eliz.compilerPath') || e.affectsConfiguration('eliz.importPaths')) restart();
        }),
        { dispose: () => void stopServer() },
    );
}

export function deactivate() {
    return stopServer();
}
