// Answers "what is this name?" and "what type is this expression?" at a place in a file.

import * as path from 'path';
import * as vscode from 'vscode';
import { BUILTIN_TYPES, KEYWORDS, Word } from './language';
import { ElizSymbol, Kind, matchClose, normalizeType, ParsedFile, readType } from './parser';
import { ElizIndex, Loaded } from './workspace';

export interface Found {
    sym: ElizSymbol;
    fsPath: string;
    file: ParsedFile;
    /** Declared in the file being edited, not in an import. */
    here: boolean;
    /** Declared in the prelude. */
    prelude: boolean;
}

const VALUE_KINDS: Kind[] = ['variable', 'constant', 'parameter'];
const TYPE_KINDS: Kind[] = ['struct', 'interface', 'alias'];

/** Everything visible from one offset of one file. */
export class Scope {
    readonly files: Loaded[];
    private cached?: Found[];

    constructor(private index: ElizIndex, readonly fsPath: string, readonly offset: number) {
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
                out.push({ sym, fsPath: f.fsPath, file: f.file, here: i === 0, prelude: f.prelude });
            }
        });
        return (this.cached = out);
    }

    /** What can be named without a module in front: this file's declarations and the prelude's public ones. */
    unqualified(): Found[] {
        return this.all().filter((f) => f.here || (f.prelude && f.sym.pub));
    }

    /** A free-standing name (not a method or field), the innermost one winning. Names usable
     * without a module come first; after them, a declaration of any module (for `@geometry::Point`). */
    lookup(name: string, kinds?: Kind[]): Found | undefined {
        const fits = (f: Found) => f.sym.name === name && !f.sym.owner && (!kinds || kinds.includes(f.sym.kind));
        const unqualified = this.unqualified().filter(fits);
        const matches = unqualified.length ? unqualified : this.all().filter(fits);
        const locals = matches.filter((f) => f.sym.scope).sort((a, b) => b.sym.offset - a.sym.offset);
        if (locals.length) return locals[0];
        // A definition with a body is more useful than a forward declaration.
        return matches.find((f) => f.sym.span && f.sym.span[1] > f.sym.offset + f.sym.name.length + 2) ?? matches[0];
    }

    /** Follows aliases and drops generic arguments and module names: `int` becomes `i32`, `geometry::Point` becomes `Vec2`. */
    canonical(type: string): string {
        let t = normalizeType(type).replace(/^&/, '');
        for (let n = 0; n < 8; n++) {
            const name = t.replace(/<[\s\S]*>$/, '').replace(/^(?:\w+::)+/, '');
            if (!/^[A-Za-z_]\w*$/.test(name)) return t;
            const found = this.lookup(name, TYPE_KINDS);
            if (found?.sym.kind !== 'alias' || !found.sym.type) return name;
            t = found.sym.type.replace(/^&/, '');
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

    /** The imported file a module name stands for: `out` after `import "esl/io" as out`, or the name on a module's `module` line. */
    moduleFile(name: string): Loaded | undefined {
        const here = this.files[0];
        const renamed = here?.file.imports.find((imp) => imp.as === name);
        if (renamed) {
            const target = this.index.resolve(this.fsPath, renamed.path);
            return this.files.find((f) => f.fsPath === target);
        }
        return this.files.find((f, i) => i > 0 && moduleName(f.file) === name);
    }

    /** The top-level declarations of a module. */
    moduleSymbols(name: string): Found[] {
        const f = this.moduleFile(name);
        if (!f) return [];
        return f.file.symbols.filter((s) => !s.scope && !s.owner && s.kind !== 'module').map((sym) => ({ sym, fsPath: f.fsPath, file: f.file, here: false, prelude: f.prelude }));
    }

    /** `Owner::name`: a function of a type (`Point::origin`) or a declaration of a module (`io::println`). */
    qualified(owner: string, name: string, kind?: 'method' | 'field'): Found | undefined {
        return this.member(owner, name, kind) ?? this.moduleSymbols(owner).find((f) => f.sym.name === name);
    }

    /** What an alias of a name stands for (`alias println = io::println`), else the symbol itself. */
    follow(f: Found | undefined, depth = 0): Found | undefined {
        if (!f || f.sym.kind !== 'alias' || !f.sym.target || depth > 8) return f;
        const parts = f.sym.target.split('::');
        const name = parts.pop()!;
        const next = parts.length ? this.qualified(parts.join('::'), name) : this.lookup(name);
        return next && next.sym !== f.sym ? this.follow(next, depth + 1) : f;
    }

    /** A function called by name, through aliases. */
    callable(name: string): Found | undefined {
        return this.follow(this.lookup(name, ['function', 'alias']));
    }

    typeOf(f: Found, depth = 0): string | undefined {
        if (f.sym.kind === 'struct' || f.sym.kind === 'alias' || f.sym.kind === 'interface') return f.sym.name;
        const type = f.sym.bound ?? f.sym.type;
        if (type) return type.replace(/^&/, '');
        if (f.sym.init) return this.exprType(f.sym.init, depth + 1);
        return undefined;
    }

    /** The type of a simple expression: literals, conversions, struct literals, variables, calls, `a.b().c[0]`. */
    exprType(expr: string, depth = 0): string | undefined {
        if (depth > 8) return undefined;
        const s = expr.trim();
        if (s.startsWith('"')) return 'str';
        if (s.startsWith('\'')) return 'rune';
        if (/^-?\d[\d_]*\.\d/.test(s)) return 'f64';
        if (/^-?\d/.test(s)) return 'i32';
        if (/^(true|false)\b/.test(s)) return 'bool';
        if (s.startsWith('@')) {
            // @i64(0), @Point { x: 0 }, then maybe .method()
            const t = readType(s, 1);
            if (!t) return undefined;
            let rest = s.slice(t.end).trimStart();
            if (rest[0] === '(' || rest[0] === '{') {
                const close = matchClose(rest, 0);
                if (close < 0) return t.text;
                rest = rest.slice(close + 1).trim();
            }
            if (!rest) return t.text;
            if (rest[0] !== '.') return undefined;
            const segments = splitChain(rest.slice(1));
            return segments ? this.chainType(segments, t.text, depth) : undefined;
        }
        const segments = splitChain(s);
        return segments ? this.chainType(segments, undefined, depth) : undefined;
    }

    private chainType(segments: string[], type: string | undefined, depth: number): string | undefined {
        for (let i = 0; i < segments.length; i++) {
            const m = /^([A-Za-z_]\w*)(?:\s*::\s*([A-Za-z_]\w*))?\s*(?:!\s*<([^()]*)>)?\s*(\([\s\S]*\))?\s*((?:\[[^\]]*\]\s*)*)$/.exec(segments[i]);
            if (!m) return undefined;
            const [, first, second, args, call, index] = m;
            let found: Found | undefined;
            if (i === 0 && !type) {
                if (second) found = this.follow(this.qualified(first, second, call ? 'method' : undefined));
                else if (call) found = this.callable(first);
                else found = this.lookup(first, VALUE_KINDS);
            } else if (type) {
                if (second) return undefined;
                found = this.member(type, first, call ? 'method' : 'field');
            }
            type = found ? this.typeOf(found, depth + 1) : undefined;
            if (!type) return undefined;
            if (args && found?.sym.generics) type = substitute(type, found.sym.generics, args);
            for (let n = (index.match(/\[/g) ?? []).length; n > 0; n--) type = elementOf(this.canonical(type));
        }
        return type;
    }
}

/** `T` becomes `i64` in the return type of `max!<i64>(...)`. */
function substitute(type: string, generics: string, args: string): string {
    const names = generics.split(',').map((g) => g.split(':')[0].trim());
    const values = splitTopLevel(args);
    return type.replace(/[A-Za-z_]\w*/g, (w) => {
        const k = names.indexOf(w);
        return k >= 0 && values[k] ? values[k] : w;
    });
}

/** Splits `i32, Pair<i32, f64>` at the commas outside brackets. */
function splitTopLevel(s: string): string[] {
    const out: string[] = [];
    let depth = 0;
    let start = 0;
    for (let k = 0; k <= s.length; k++) {
        const c = s[k];
        if (k === s.length || (c === ',' && depth === 0)) {
            out.push(normalizeType(s.slice(start, k)).trim());
            start = k + 1;
        } else if (c === '<' || c === '(' || c === '[') depth++;
        else if (c === '>' || c === ')' || c === ']') depth--;
    }
    return out;
}

/** What indexing gives: `i32` for `*i32`, `[4]i32` and `[]i32`, a byte for `str`. */
function elementOf(type: string): string {
    if (type === 'str') return 'u8';
    return type.replace(/^(\*|\[[^\]]*\])/, '');
}

/** A module's name, from its `module` line: a file without one is not a module. */
export function moduleName(file: ParsedFile): string | undefined {
    return file.symbols.find((s) => s.kind === 'module')?.name;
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
    const open = close === ')' ? '(' : close === ']' ? '[' : close === '}' ? '{' : '<';
    let depth = 0;
    for (let k = i; k >= 0; k--) {
        if (code[k] === close) depth++;
        else if (code[k] === open && --depth === 0) return k;
    }
    return -1;
}

/** The expression ending just before `end` (where a `.` is): `self.data()` in `self.data().`, `@Vec { x: 1.0 }` in `@Vec { x: 1.0 }.`. */
export function chainBefore(code: string, end: number): string | undefined {
    const back = (k: number) => {
        while (k > 0 && (code[k - 1] === ' ' || code[k - 1] === '\t')) k--;
        return k;
    };
    let i = end;
    for (;;) {
        let k = back(i);
        for (;;) {
            const c = code[k - 1];
            if (c === ')' || c === ']' || c === '}') {
                const open = matchOpen(code, k - 1);
                if (open < 0) return undefined;
                k = back(open);
            } else if (c === '>') {
                // max!<i64>(...)
                const open = matchOpen(code, k - 1);
                if (open < 1 || code[back(open) - 1] !== '!') return undefined;
                k = back(back(open) - 1);
            } else break;
        }
        let s = k;
        while (s > 0 && /\w/.test(code[s - 1])) s--;
        if (s === k || /\d/.test(code[s])) return undefined;
        i = s;
        const p = back(i);
        if (code[p - 1] === '.') i = p - 1;
        else if (code[p - 1] === ':' && code[p - 2] === ':') i = p - 2;
        else if (code[p - 1] === '@') return code.slice(p - 1, end).trim();
        else return code.slice(i, end).trim();
    }
}

export const isSelf = (sym: ElizSymbol) => sym.params?.[0]?.name === 'self';

/** Where a found symbol comes from, for display: its module's name, such as `io` or `prelude`. */
export function origin(f: Found, _scope?: Scope): string {
    if (f.here) return '';
    return moduleName(f.file) ?? path.basename(f.fsPath).replace(/\.\w+$/, '');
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
    const isCall = /^\s*(\(|!\s*<)/.test(after);
    const result = (found?: Found): At | undefined => {
        if (found) return { range, found, scope };
        const type = BUILTIN_TYPES.find((w) => w.name === name);
        if (type) return { range, scope, word: { ...type, what: 'type' } };
        const keyword = KEYWORDS.find((w) => w.name === name);
        if (keyword) return { range, scope, word: { ...keyword, what: 'keyword' } };
        return undefined;
    };

    const owner = /([A-Za-z_]\w*)\s*::\s*$/.exec(before);
    if (owner) return result(scope.qualified(owner[1], name));

    const dot = /\.\s*$/.exec(before);
    if (dot) {
        const chain = chainBefore(code, start - dot[0].length);
        const type = chain ? scope.exprType(chain) : undefined;
        return result(type ? scope.member(type, name, isCall ? 'method' : 'field') ?? scope.member(type, name) : undefined);
    }

    if (/@\s*(?:[*&]|\[\w*\])*\s*$/.test(before) || /^\s*::/.test(after)) return result(scope.lookup(name, TYPE_KINDS));

    return result(scope.lookup(name, isCall ? ['function', 'alias'] : undefined) ?? scope.lookup(name));
}
