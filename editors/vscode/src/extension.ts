import * as vscode from 'vscode';
import { CompletionProvider, TRIGGERS } from './features/completion';
import { registerDiagnostics } from './features/diagnostics';
import { DefinitionProvider, HoverProvider, ImportLinkProvider, OutlineProvider } from './features/navigation';
import { SignatureProvider } from './features/signature';
import { ElizIndex } from './workspace';

export function activate(context: vscode.ExtensionContext) {
    const index = new ElizIndex();
    const eliz: vscode.DocumentSelector = { language: 'eliz' };
    const l = vscode.languages;

    context.subscriptions.push(
        l.registerCompletionItemProvider(eliz, new CompletionProvider(index), ...TRIGGERS),
        l.registerHoverProvider(eliz, new HoverProvider(index)),
        l.registerDefinitionProvider(eliz, new DefinitionProvider(index)),
        l.registerSignatureHelpProvider(eliz, new SignatureProvider(index), { triggerCharacters: ['(', ','], retriggerCharacters: [')'] }),
        l.registerDocumentSymbolProvider(eliz, new OutlineProvider(index)),
        l.registerDocumentLinkProvider(eliz, new ImportLinkProvider(index)),
    );
    registerDiagnostics(context, index);
}

export function deactivate() {}
