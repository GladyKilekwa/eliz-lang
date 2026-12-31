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
        const at = symbolAt(this.index, doc, pos);
        // `println` is the prelude's alias of io's: the function itself is the useful place to go
        const found = at?.found?.prelude ? at.scope.follow(at.found) : at?.found;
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
    interface: S.Interface,
    field: S.Field,
    alias: S.TypeParameter,
    variable: S.Variable,
    constant: S.Constant,
    parameter: S.Variable,
    module: S.Module,
};

/** The outline, breadcrumbs and Go to Symbol (Cmd+Shift+O). Fields sit under their struct, methods under their `extend` block or interface. */
export class OutlineProvider implements vscode.DocumentSymbolProvider {
    constructor(private index: ElizIndex) {}

    provideDocumentSymbols(doc: vscode.TextDocument) {
        const file = this.index.get(doc.uri.fsPath);
        if (!file) return [];
        const make = (s: ElizSymbol) => {
            const span = s.span ?? [s.offset, s.offset + s.name.length];
            const full = rangeOf(file, Math.min(span[0], s.offset), Math.max(span[1], s.offset + s.name.length));
            const detail = s.kind === 'alias' && s.target ? s.target : s.type ? '@' + s.type : '';
            return new vscode.DocumentSymbol(s.name, detail, SYMBOL_KIND[s.kind], full, rangeOf(file, s.offset, s.offset + s.name.length));
        };
        const top: [number, vscode.DocumentSymbol][] = [];
        const containers: { span: [number, number]; sym: vscode.DocumentSymbol }[] = [];
        const structs = new Map<string, vscode.DocumentSymbol>();
        for (const s of file.symbols) {
            if (s.scope || s.kind === 'field' || s.kind === 'method') continue;
            const sym = make(s);
            if (s.kind === 'struct') structs.set(s.name, sym);
            if (s.kind === 'interface' && s.span) containers.push({ span: s.span, sym });
            top.push([s.offset, sym]);
        }
        for (const e of file.extends) {
            const label = `extend ${e.type}${e.iface ? `: ${e.iface}` : ''}`;
            const sym = new vscode.DocumentSymbol(label, '', S.Object, rangeOf(file, e.span[0], e.span[1]), rangeOf(file, e.offset, e.offset + e.type.length));
            containers.push({ span: e.span, sym });
            top.push([e.offset, sym]);
        }
        for (const s of file.symbols) {
            if (s.kind === 'field' && s.owner) structs.get(s.owner)?.children.push(make(s));
            else if (s.kind === 'method') containers.find((c) => c.span[0] <= s.offset && s.offset < c.span[1])?.sym.children.push(make(s));
        }
        return top.sort((a, b) => a[0] - b[0]).map(([, sym]) => sym);
    }
}
