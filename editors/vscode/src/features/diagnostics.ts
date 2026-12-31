// Warns about imports that cannot be found, when the compiler's language server isn't running
// to report them itself.

import * as path from 'path';
import * as vscode from 'vscode';
import { positionOf } from '../parser';
import { ElizIndex } from '../workspace';

/** Returns a function that checks every open file again, for when `enabled` changes. */
export function registerDiagnostics(context: vscode.ExtensionContext, index: ElizIndex, enabled: () => boolean): () => void {
    const collection = vscode.languages.createDiagnosticCollection('eliz');
    const timers = new Map<string, NodeJS.Timeout>();

    const check = (doc: vscode.TextDocument) => {
        if (doc.languageId !== 'eliz') return;
        if (!enabled() || !vscode.workspace.getConfiguration('eliz', doc.uri).get('diagnostics.unresolvedImports', true)) {
            collection.delete(doc.uri);
            return;
        }
        const file = index.get(doc.uri.fsPath);
        if (!file) return;
        const problems: vscode.Diagnostic[] = [];
        for (const imp of file.imports) {
            if (!imp.path || index.resolve(doc.uri.fsPath, imp.path)) continue;
            const a = positionOf(file, imp.offset);
            const b = positionOf(file, imp.offset + imp.length);
            const searched = index.importRoots(doc.uri.fsPath, imp.path).map((r) => vscode.workspace.asRelativePath(r) || path.basename(r));
            const where = searched.length ? `Searched: ${searched.join(', ')}.` : 'No library folder was found.';
            const hint = /^\.\.?\//.test(imp.path) ? 'A path starting with ./ or ../ is next to this file.' : 'Add a folder to the "eliz.importPaths" setting to search it too.';
            const d = new vscode.Diagnostic(
                new vscode.Range(a.line, a.character, b.line, b.character),
                `Cannot find "${imp.path}". ${where} ${hint}`,
                vscode.DiagnosticSeverity.Warning,
            );
            d.source = 'eliz';
            problems.push(d);
        }
        collection.set(doc.uri, problems);
    };

    const later = (doc: vscode.TextDocument) => {
        const key = doc.uri.toString();
        clearTimeout(timers.get(key));
        timers.set(key, setTimeout(() => check(doc), 400));
    };

    vscode.workspace.textDocuments.forEach(check);
    context.subscriptions.push(
        collection,
        vscode.workspace.onDidOpenTextDocument(check),
        vscode.workspace.onDidChangeTextDocument((e) => later(e.document)),
        vscode.workspace.onDidCloseTextDocument((doc) => {
            collection.delete(doc.uri);
            index.forget(doc.uri.fsPath);
        }),
        vscode.workspace.onDidChangeConfiguration((e) => {
            if (e.affectsConfiguration('eliz')) vscode.workspace.textDocuments.forEach(check);
        }),
    );
    return () => vscode.workspace.textDocuments.forEach(check);
}
