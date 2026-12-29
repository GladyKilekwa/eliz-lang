import * as vscode from 'vscode';
import { signature } from '../parser';
import { Found, origin, Scope } from '../resolve';

/** The signature of a symbol, with its inferred type when it was not written. */
export function describe(f: Found, scope: Scope): string {
    const s = f.sym;
    if ((s.kind === 'variable' || s.kind === 'constant') && !s.type) {
        const type = scope.typeOf(f);
        if (type) return `${s.kind === 'constant' ? 'const' : 'var'} @${type} ${s.name}`;
    }
    if (s.kind === 'field' && s.owner) return `${s.owner}.${signature(s)}`;
    return signature(s);
}

export function markdown(f: Found, scope: Scope): vscode.MarkdownString {
    const md = new vscode.MarkdownString();
    md.appendCodeblock(describe(f, scope), 'eliz');
    if (f.sym.doc) md.appendMarkdown('\n' + f.sym.doc.replace(/\n(?=[*-] )/g, '\n\n').replace(/\n/g, '  \n') + '\n');
    const from = origin(f, scope);
    if (from) md.appendMarkdown(`\n*from* \`${from}\``);
    return md;
}
