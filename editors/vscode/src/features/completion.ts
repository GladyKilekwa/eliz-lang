import * as path from 'path';
import * as vscode from 'vscode';
import { ATTRIBUTES, BUILTIN_TYPES, KEYWORDS, Word } from '../language';
import { Kind, paramText, ParsedFile } from '../parser';
import { chainBefore, Found, isSelf, moduleName, origin, Scope } from '../resolve';
import { ElizIndex } from '../workspace';
import { describe, markdown } from './format';

const K = vscode.CompletionItemKind;
const KIND: Record<Kind, vscode.CompletionItemKind> = {
    function: K.Function,
    method: K.Method,
    struct: K.Struct,
    interface: K.Interface,
    field: K.Field,
    alias: K.TypeParameter,
    variable: K.Variable,
    constant: K.Constant,
    parameter: K.Variable,
    module: K.Module,
};

/** Keywords that have a snippet in snippets/eliz.json: the snippet already offers them. */
const SNIPPET_KEYWORDS = new Set(['funct', 'struct', 'interface', 'extend', 'if', 'while', 'defer', 'import', 'alias', 'module']);

export const TRIGGERS = ['.', '@', ':', '"', '/', '#'];

export class CompletionProvider implements vscode.CompletionItemProvider {
    constructor(private index: ElizIndex) {}

    provideCompletionItems(doc: vscode.TextDocument, pos: vscode.Position, _t: vscode.CancellationToken, ctx: vscode.CompletionContext) {
        const file = this.index.get(doc.uri.fsPath);
        if (!file) return undefined;
        const offset = doc.offsetAt(pos);
        const lineStart = doc.offsetAt(new vscode.Position(pos.line, 0));
        const line = doc.getText().slice(lineStart, offset);
        const code = file.code.slice(lineStart, offset);

        // import "esl/|"
        const quoted = /\bimport\s+"([^"]*)$/.exec(line);
        if (quoted) return this.modules(doc, pos, quoted[1]);

        if (inCommentOrString(doc.getText(), file.code, lineStart, offset)) return undefined;
        if (ctx.triggerCharacter === '"' || ctx.triggerCharacter === '/') return undefined;

        const scope = new Scope(this.index, doc.uri.fsPath, offset);

        if (/#\s*\([^)]*$/.test(code) && !/:\s*\w*$/.test(code)) return ATTRIBUTES.map((w) => word(w, K.Property));

        if (isTypePosition(code)) return this.types(scope);

        const owner = /([A-Za-z_]\w*)\s*::\s*\w*$/.exec(code);
        if (owner) {
            // Point::origin() and io::println()
            const methods = scope.members(owner[1]).filter((f) => f.sym.kind === 'method');
            const declarations = scope.moduleSymbols(owner[1]).filter((f) => f.sym.pub); // only pub names can be used from outside
            return [...methods, ...declarations].map((f) => this.item(f, scope, false));
        }
        if (ctx.triggerCharacter === ':') return undefined;

        const dot = /\.\s*\w*$/.exec(code);
        if (dot) {
            if (/\d\.\s*\w*$/.test(code)) return undefined;
            const chain = chainBefore(file.code, offset - dot[0].length);
            const type = chain ? scope.exprType(chain) : undefined;
            if (!type) return undefined;
            return scope
                .members(type)
                .filter((f) => f.sym.kind === 'field' || isSelf(f.sym))
                .map((f) => this.item(f, scope, true));
        }
        if (ctx.triggerCharacter === '.' || ctx.triggerCharacter === '@' || ctx.triggerCharacter === '#') return undefined;

        const seen = new Set<string>();
        const items: vscode.CompletionItem[] = [];
        for (const f of scope.unqualified()) {
            if (f.sym.owner || f.sym.kind === 'module' || seen.has(f.sym.name)) continue;
            seen.add(f.sym.name);
            items.push(this.item(f, scope, false));
        }
        items.push(...this.importedModules(doc.uri.fsPath, file));
        for (const w of KEYWORDS) if (!SNIPPET_KEYWORDS.has(w.name)) items.push(word(w, K.Keyword, '3'));
        return items;
    }

    private item(f: Found, scope: Scope, viaDot: boolean): vscode.CompletionItem {
        const s = f.sym;
        const params = (s.params ?? []).slice(viaDot && isSelf(s) ? 1 : 0);
        const isFn = s.kind === 'function' || s.kind === 'method';
        const label: vscode.CompletionItemLabel = { label: s.name };
        if (isFn) label.detail = `(${[...params.map(paramText), ...(s.variadic ? ['...'] : [])].join(', ')})`;
        const type = isFn ? s.type : s.kind === 'struct' || s.kind === 'interface' || s.kind === 'alias' ? undefined : scope.typeOf(f);
        const from = origin(f);
        label.description = [type && '@' + type, from].filter(Boolean).join('  ');

        const item = new vscode.CompletionItem(label, KIND[s.kind]);
        item.detail = describe(f, scope);
        item.documentation = markdown(f, scope);
        item.sortText = (s.scope ? '0' : f.here ? '1' : '2') + s.name;
        if (isFn) {
            item.insertText = new vscode.SnippetString(`${s.name}(${params.length ? '$0' : ''})`);
            if (params.length) item.command = { command: 'editor.action.triggerParameterHints', title: 'Show parameters' };
        }
        return item;
    }

    /** The names this file's imports go by, `io` or the `as` name, to write `io::` with. */
    private importedModules(fsPath: string, file: ParsedFile): vscode.CompletionItem[] {
        const items: vscode.CompletionItem[] = [];
        for (const imp of file.imports) {
            const target = this.index.resolve(fsPath, imp.path);
            const imported = target ? this.index.get(target) : undefined;
            const name = imp.as ?? (imported && moduleName(imported));
            if (!name) continue;
            const item = new vscode.CompletionItem({ label: name, description: imp.path }, K.Module);
            item.sortText = '1' + name;
            items.push(item);
        }
        return items;
    }

    private types(scope: Scope): vscode.CompletionItem[] {
        const items = BUILTIN_TYPES.map((w) => word(w, K.Keyword, '1'));
        const seen = new Set<string>();
        for (const f of scope.unqualified()) {
            const isType = f.sym.kind === 'struct' || f.sym.kind === 'interface' || (f.sym.kind === 'alias' && !f.sym.target);
            if (!isType || seen.has(f.sym.name)) continue;
            seen.add(f.sym.name);
            items.push(this.item(f, scope, false));
        }
        return items;
    }

    private modules(doc: vscode.TextDocument, pos: vscode.Position, typed: string): vscode.CompletionItem[] {
        // Replace the whole path typed so far, so `esl/i` becomes `esl/io` and not `esl/esl/io`.
        const range = new vscode.Range(pos.translate(0, -typed.length), pos);
        return this.index.modules(doc.uri.fsPath, typed).map((m) => {
            const item = new vscode.CompletionItem({ label: m, description: path.basename(m) }, K.Module);
            item.range = range;
            return item;
        });
    }
}

function word(w: Word, kind: vscode.CompletionItemKind, sort = '1'): vscode.CompletionItem {
    const item = new vscode.CompletionItem(w.name, kind);
    item.documentation = new vscode.MarkdownString(w.doc);
    item.sortText = sort + w.name;
    return item;
}

/** After `@` or `!<`, or inside a tuple or generic type: `@(bool, |`, `@Pair<i32, |`. */
function isTypePosition(code: string): boolean {
    const modifiers = '(?:[*&]|\\[\\w*\\])*';
    if (new RegExp(`(@|!\\s*<)\\s*${modifiers}\\s*\\w*$`).test(code)) return true;
    if (!new RegExp(`[(<,]\\s*${modifiers}\\w*$`).test(code)) return false;
    const tuple = code.lastIndexOf('@(');
    if (tuple >= 0 && depth(code.slice(tuple + 1), '(', ')') > 0) return true;
    const generic = code.search(/[@!]\s*[\w:]*\s*<[^<>]*$/);
    return generic >= 0 && depth(code.slice(generic), '<', '>') > 0;
}

function depth(s: string, open: string, close: string): number {
    let d = 0;
    for (const c of s) d += c === open ? 1 : c === close ? -1 : 0;
    return d;
}

/** True when the cursor is in a comment or a string: the scanner blanked what is before it. */
function inCommentOrString(text: string, code: string, lineStart: number, offset: number): boolean {
    let k = offset - 1;
    while (k >= lineStart && /\s/.test(text[k])) k--;
    if (k < lineStart) return false;
    if (code[k] !== ' ') return text[k] === '"' && isOpeningQuote(code, lineStart, k);
    return true;
}

/** Whether the quote at `k` opens a string (an odd number of quotes up to it on the line). */
function isOpeningQuote(code: string, lineStart: number, k: number): boolean {
    let n = 0;
    for (let i = lineStart; i <= k; i++) if (code[i] === '"') n++;
    return n % 2 === 1;
}
