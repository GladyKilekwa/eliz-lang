// Hover, go to definition, clickable imports and the outline.

import * as vscode from 'vscode';
import { ElizSymbol, Kind, ParsedFile, positionOf } from '../parser';
import { symbolAt } from '../resolve';
import { ElizIndex } from '../workspace';
import { markdown } from './format';

function rangeOf(file: ParsedFile, from: number, to: number): vscode.Range {
    const a = positionOf(file, from);
    const b = positionOf(file, to);
    return new vscode.Range(a.line, a.character, b.line, b.character);
}

export class HoverProvider implements vscode.HoverProvider {
    constructor(private index: ElizIndex) {}

    provideHover(doc: vscode.TextDocument, pos: vscode.Position) {
        const at = symbolAt(this.index, doc, pos);
        if (!at) return undefined;
        if (at.found) return new vscode.Hover(markdown(at.found, at.scope), at.range);
        if (at.word) {
            const md = new vscode.MarkdownString();
            md.appendCodeblock(at.word.name, 'eliz');
            md.appendMarkdown(`\n${at.word.what === 'type' ? 'Built-in type. ' : ''}${at.word.doc}`);
            return new vscode.Hover(md, at.range);
        }
        return undefined;
    }
}

export class DefinitionProvider implements vscode.DefinitionProvider {
    constructor(private index: ElizIndex) {}

    provideDefinition(doc: vscode.TextDocument, pos: vscode.Position) {
        const found = symbolAt(this.index, doc, pos)?.found;
        if (!found) return undefined;
        const s = found.sym;
        return new vscode.Location(vscode.Uri.file(found.fsPath), rangeOf(found.file, s.offset, s.offset + s.name.length));
    }
}

/** Makes every import path a link to the file it names. */
export class ImportLinkProvider implements vscode.DocumentLinkProvider {
    constructor(private index: ElizIndex) {}

    provideDocumentLinks(doc: vscode.TextDocument) {
        const file = this.index.get(doc.uri.fsPath);
        if (!file) return [];
        const links: vscode.DocumentLink[] = [];
        for (const imp of file.imports) {
            const target = this.index.resolve(doc.uri.fsPath, imp.path);
            if (!target) continue;
            const link = new vscode.DocumentLink(rangeOf(file, imp.offset, imp.offset + imp.length), vscode.Uri.file(target));
            link.tooltip = vscode.workspace.asRelativePath(target);
            links.push(link);
        }
        return links;
    }
}

const S = vscode.SymbolKind;
const SYMBOL_KIND: Record<Kind, vscode.SymbolKind> = {
    function: S.Function,
    method: S.Method,
    struct: S.Struct,
    field: S.Field,
    alias: S.TypeParameter,
    variable: S.Variable,
    constant: S.Constant,
    parameter: S.Variable,
    module: S.Module,
};

/** The outline, breadcrumbs and Go to Symbol (Cmd+Shift+O). */
export class OutlineProvider implements vscode.DocumentSymbolProvider {
    constructor(private index: ElizIndex) {}

    provideDocumentSymbols(doc: vscode.TextDocument) {
        const file = this.index.get(doc.uri.fsPath);
        if (!file) return [];
        const make = (s: ElizSymbol, name: string, detail: string) => {
            const span = s.span ?? [s.offset, s.offset + s.name.length];
            const full = rangeOf(file, Math.min(span[0], s.offset), Math.max(span[1], s.offset + s.name.length));
            return new vscode.DocumentSymbol(name, detail, SYMBOL_KIND[s.kind], full, rangeOf(file, s.offset, s.offset + s.name.length));
        };
        const out: vscode.DocumentSymbol[] = [];
        const structs = new Map<string, vscode.DocumentSymbol>();
        for (const s of file.symbols) {
            if (s.scope || s.kind === 'field') continue;
            const name = s.owner ? `${s.owner}::${s.name}` : s.name;
            const detail = s.kind === 'function' || s.kind === 'method' ? (s.type ? '@' + s.type : '') : s.type ? '@' + s.type : '';
            const sym = make(s, name, detail);
            if (s.kind === 'struct') structs.set(s.name, sym);
            out.push(sym);
        }
        for (const s of file.symbols) {
            if (s.kind !== 'field' || !s.owner) continue;
            structs.get(s.owner)?.children.push(make(s, s.name, s.type ? '@' + s.type : ''));
        }
        return out;
    }
}
