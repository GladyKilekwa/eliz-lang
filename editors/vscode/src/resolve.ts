// Answers "what is this name?" and "what type is this expression?" at a place in a file.

import * as path from 'path';
import * as vscode from 'vscode';
import { BUILTIN_TYPES, KEYWORDS, Word } from './language';
import { ElizSymbol, Kind, normalizeType, ParsedFile, readType } from './parser';
import { ElizIndex, Loaded } from './workspace';

export interface Found {
    sym: ElizSymbol;
    fsPath: string;
    file: ParsedFile;
    /** Declared in the file being edited, not in an import. */
    here: boolean;
}

const VALUE_KINDS: Kind[] = ['variable', 'constant', 'parameter'];
const TYPE_KINDS: Kind[] = ['struct', 'alias'];

/** Everything visible from one offset of one file. */
export class Scope {
    readonly files: Loaded[];
    private cached?: Found[];

    constructor(index: ElizIndex, readonly fsPath: string, readonly offset: number) {
        this.files = index.visible(fsPath);
    }

    /** Locals in scope at the offset, then the declarations of this file and of its imports. */
    all(): Found[] {
        if (this.cached) return this.cached;
        const out: Found[] = [];
        this.files.forEach((f, i) => {
            for (const sym of f.file.symbols) {
                if (sym.scope) {
                    if (i !== 0 || this.offset < sym.scope[0] || this.offset > sym.scope[1]) continue;
                    if (sym.kind !== 'parameter' && sym.offset > this.offset) continue;
                }
                out.push({ sym, fsPath: f.fsPath, file: f.file, here: i === 0 });
            }
        });
        return (this.cached = out);
    }

    /** A free-standing name (not a method or field), the innermost one winning. */
    lookup(name: string, kinds?: Kind[]): Found | undefined {
        const matches = this.all().filter((f) => f.sym.name === name && !f.sym.owner && (!kinds || kinds.includes(f.sym.kind)));
        const locals = matches.filter((f) => f.sym.scope).sort((a, b) => b.sym.offset - a.sym.offset);
        if (locals.length) return locals[0];
        // A definition with a body is more useful than a forward declaration.
        return matches.find((f) => f.sym.span && f.sym.span[1] > f.sym.offset + f.sym.name.length + 2) ?? matches[0];
    }

    /** Follows aliases: `str` becomes `*i8`. */
    canonical(type: string): string {
        let t = normalizeType(type).replace(/^&/, '');
        for (let n = 0; n < 8; n++) {
            const alias = this.lookup(t, ['alias']);
            if (!alias?.sym.type || alias.sym.type === t) break;
            t = alias.sym.type;
        }
        return t;
    }

    /** Fields and methods of a type. */
    members(type: string): Found[] {
        const t = this.canonical(type);
        return this.all().filter((f) => f.sym.owner !== undefined && this.canonical(f.sym.owner) === t);
    }

    member(type: string, name: string, kind?: 'method' | 'field'): Found | undefined {
        const all = this.members(type).filter((f) => f.sym.name === name && (!kind || f.sym.kind === kind));
        return all.find((f) => f.sym.kind === 'method' && f.sym.span && f.sym.span[1] > f.sym.offset + name.length + 2) ?? all[0];
    }

    typeOf(f: Found, depth = 0): string | undefined {
        if (f.sym.kind === 'struct' || f.sym.kind === 'alias') return f.sym.name;
        if (f.sym.type) return f.sym.type.replace(/^&/, '');
        if (f.sym.init) return this.exprType(f.sym.init, depth + 1);
        return undefined;
    }

    /** The type of a simple expression: literals, casts, variables, calls, `a.b().c[0]`. */
    exprType(expr: string, depth = 0): string | undefined {
        if (depth > 8) return undefined;
        const s = expr.trim();
        if (s.startsWith('"')) return '*i8';
        if (s.startsWith('\'')) return 'i8';
        if (/^-?\d[\d_]*\.\d/.test(s)) return 'double';
        if (/^-?\d/.test(s)) return 'i32';
        if (/^(true|false)\b/.test(s)) return 'bool';
        if (s.startsWith('@')) return readType(s, 1)?.text;

        const segments = splitChain(s);
        if (!segments) return undefined;
        let type: string | undefined;
        for (let i = 0; i < segments.length; i++) {
            const m = /^([A-Za-z_]\w*)(?:\s*::\s*([A-Za-z_]\w*))?\s*(\([\s\S]*\))?\s*((?:\[[^\]]*\]\s*)*)$/.exec(segments[i]);
            if (!m) return undefined;
            const [, first, second, call, index] = m;
            let found: Found | undefined;
            if (i === 0) {
                if (second) found = this.member(first, second, call ? 'method' : undefined);
                else if (call) found = this.lookup(first, ['function']);
                else found = this.lookup(first, VALUE_KINDS);
            } else if (type) {
                if (second) return undefined;
                found = this.member(type, first, call ? 'method' : 'field');
            }
            type = found ? this.typeOf(found, depth + 1) : undefined;
            if (!type) return undefined;
            for (let n = (index.match(/\[/g) ?? []).length; n > 0; n--) type = this.canonical(type).replace(/^\*/, '');
        }
        return type;
    }
}

/** Splits `a.b(x.y).c` into `a`, `b(x.y)`, `c`. Undefined when brackets do not balance. */
function splitChain(s: string): string[] | undefined {
    const parts: string[] = [];
    let depth = 0;
    let start = 0;
    for (let k = 0; k < s.length; k++) {
        const c = s[k];
        if (c === '(' || c === '[') depth++;
        else if (c === ')' || c === ']') depth--;
        else if (c === '.' && depth === 0) {
            parts.push(s.slice(start, k).trim());
            start = k + 1;
        }
        if (depth < 0) return undefined;
    }
    if (depth !== 0) return undefined;
    parts.push(s.slice(start).trim());
    return parts.every((p) => p) ? parts : undefined;
}

function matchOpen(code: string, i: number): number {
    const close = code[i];
    const open = close === ')' ? '(' : '[';
    let depth = 0;
    for (let k = i; k >= 0; k--) {
        if (code[k] === close) depth++;
        else if (code[k] === open && --depth === 0) return k;
    }
    return -1;
}

/** The expression ending just before `end` (where a `.` is): `self.data()` in `self.data().`. */
export function chainBefore(code: string, end: number): string | undefined {
    const back = (k: number) => {
        while (k > 0 && (code[k - 1] === ' ' || code[k - 1] === '\t')) k--;
        return k;
    };
    let i = end;
    for (;;) {
        let k = back(i);
        while (code[k - 1] === ')' || code[k - 1] === ']') {
            const open = matchOpen(code, k - 1);
            if (open < 0) return undefined;
            k = back(open);
        }
        let s = k;
        while (s > 0 && /\w/.test(code[s - 1])) s--;
        if (s === k || /\d/.test(code[s])) return undefined;
        i = s;
        const p = back(i);
        if (code[p - 1] === '.') i = p - 1;
        else if (code[p - 1] === ':' && code[p - 2] === ':') i = p - 2;
        else return code.slice(i, end).trim();
    }
}

export const isSelf = (sym: ElizSymbol) => sym.params?.[0]?.name === 'self';

/** Where a found symbol comes from, for display: `ESL/IO` or the file name. */
export function origin(f: Found, _scope?: Scope): string {
    if (f.here) return '';
    const name = path.basename(f.fsPath).replace(/\.\w+$/, '');
    const dir = path.basename(path.dirname(f.fsPath));
    return dir && dir !== '.' ? `${dir}/${name}` : name;
}

export interface At {
    range: vscode.Range;
    found?: Found;
    word?: Word & { what: 'keyword' | 'type' };
    scope: Scope;
}

/** What the name under the cursor refers to. */
export function symbolAt(index: ElizIndex, doc: vscode.TextDocument, pos: vscode.Position): At | undefined {
    const range = doc.getWordRangeAtPosition(pos, /[A-Za-z_]\w*/);
    if (!range) return undefined;
    const file = index.get(doc.uri.fsPath);
    if (!file) return undefined;
    const start = doc.offsetAt(range.start);
    const end = doc.offsetAt(range.end);
    if (file.code[start] === ' ') return undefined; // in a comment or a string
    const name = doc.getText(range);
    const code = file.code;
    const before = code.slice(Math.max(0, start - 300), start);
    const after = code.slice(end, end + 50);
    const scope = new Scope(index, doc.uri.fsPath, start);
    const isCall = /^\s*\(/.test(after);
    const result = (found?: Found): At | undefined => {
        if (found) return { range, found, scope };
        const type = BUILTIN_TYPES.find((w) => w.name === name);
        if (type) return { range, scope, word: { ...type, what: 'type' } };
        const keyword = KEYWORDS.find((w) => w.name === name);
        if (keyword) return { range, scope, word: { ...keyword, what: 'keyword' } };
        return undefined;
    };

    const owner = /([A-Za-z_]\w*)\s*::\s*$/.exec(before);
    if (owner) return result(scope.member(owner[1], name));

    const dot = /\.\s*$/.exec(before);
    if (dot) {
        const chain = chainBefore(code, start - dot[0].length);
        const type = chain ? scope.exprType(chain) : undefined;
        return result(type ? scope.member(type, name, isCall ? 'method' : 'field') ?? scope.member(type, name) : undefined);
    }

    if (/@\s*[*&]*\s*$/.test(before) || /^\s*::/.test(after)) return result(scope.lookup(name, TYPE_KINDS));

    return result(scope.lookup(name, isCall ? ['function'] : undefined) ?? scope.lookup(name));
}
