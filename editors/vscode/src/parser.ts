// A light scanner for Eliz source. It is not the compiler's parser: it only finds
// declarations (functions, methods, structs, fields, interfaces, extend blocks, aliases,
// variables, imports) well enough for completion, hover, go to definition and the
// outline, and it never fails on code that is half typed.

export type Kind = 'function' | 'method' | 'struct' | 'interface' | 'field' | 'alias' | 'variable' | 'constant' | 'parameter' | 'module';

export interface Param {
    name: string;
    type?: string;
    byRef: boolean;
    /** `nums ...@i32`: `type` is the element type. */
    variadic?: boolean;
    offset: number;
}

export interface ElizSymbol {
    name: string;
    kind: Kind;
    /** Offset of the name in the file. */
    offset: number;
    /** Methods: the type of their `extend` block, or their interface. Fields: their struct. */
    owner?: string;
    /** Methods: `extend Circle: Shape` or `interface Shape`, the block they are in. */
    within?: string;
    /** Variables, fields, parameters: their type. Functions: the return type. Aliases: the aliased type. */
    type?: string;
    /** Parameters whose type names a generic parameter: the type with its constraint, `Shape` for `@T`. */
    bound?: string;
    /** Aliases of a name rather than a type: `io::println` in `alias say = io::println`. */
    target?: string;
    /** Generic parameters as written between `<` and `>`: `T: Shape`. */
    generics?: string;
    pub?: boolean;
    /** A variable declared without a type: its initial value, to infer the type from. */
    init?: string;
    params?: Param[];
    /** A bare `...` at the end: any arguments, unchecked (C functions only). */
    variadic?: boolean;
    doc?: string;
    /** Variables and parameters inside a function: the offsets of its body. */
    scope?: [number, number];
    /** Top-level declarations: the offsets of the whole declaration. */
    span?: [number, number];
}

export interface Import {
    path: string;
    /** `import "esl/io" as out`: the new name. */
    as?: string;
    offset: number;
    length: number;
}

/** An `extend Type { ... }` or `extend Type: Interface { ... }` block. */
export interface Extend {
    type: string;
    iface?: string;
    /** Offset of the type's name. */
    offset: number;
    span: [number, number];
}

export interface ParsedFile {
    symbols: ElizSymbol[];
    imports: Import[];
    extends: Extend[];
    /** `#(no_prelude)` before the module line: the prelude's names aren't visible. */
    noPrelude: boolean;
    /** The source with comments and string contents blanked out, offsets unchanged. */
    code: string;
    lineStarts: number[];
}

/** Blanks comments and the inside of string and character literals, keeping every offset and newline. */
export function mask(text: string): string {
    const out = text.split('');
    const n = text.length;
    const blank = (from: number, to: number) => {
        for (let k = from; k < to && k < n; k++) if (out[k] !== '\n') out[k] = ' ';
    };
    let i = 0;
    while (i < n) {
        const c = text[i];
        const d = text[i + 1];
        if (c === '/' && d === '/') {
            let j = text.indexOf('\n', i);
            if (j < 0) j = n;
            blank(i, j);
            i = j;
        } else if (c === '/' && d === '*') {
            let j = text.indexOf('*/', i + 2);
            j = j < 0 ? n : j + 2;
            blank(i, j);
            i = j;
        } else if (c === 'f' && d === '"' && !/\w/.test(text[i - 1] ?? '')) {
            i = maskFormatString(text, i + 2, blank);
        } else if (c === '"' || c === '\'') {
            let j = i + 1;
            while (j < n && text[j] !== c && text[j] !== '\n') j += text[j] === '\\' ? 2 : 1;
            blank(i + 1, j);
            i = j + 1;
        } else {
            i++;
        }
    }
    return out.join('');
}

/**
 * f"sum is {a + b}": the text is blanked, the code in { } is kept, so names there can be looked up.
 * `start` is just after the opening quote; returns where the f-string ends.
 */
function maskFormatString(text: string, start: number, blank: (from: number, to: number) => void): number {
    const n = text.length;
    let depth = 0;
    let i = start;
    while (i < n && text[i] !== '\n') {
        const c = text[i];
        if (depth === 0) {
            if (c === '"') return i + 1;
            if (c === '{' && text[i + 1] !== '{') {
                depth = 1;
                i++;
                continue;
            }
            const width = c === '\\' || (c === '{' && text[i + 1] === '{') || (c === '}' && text[i + 1] === '}') ? 2 : 1;
            blank(i, i + width);
            i += width;
        } else if (c === '"' || c === '\'') {
            let j = i + 1; // a string inside the code, as in f"{greet("you")}"
            while (j < n && text[j] !== c && text[j] !== '\n') j += text[j] === '\\' ? 2 : 1;
            blank(i + 1, j);
            i = j + 1;
        } else {
            if (c === '{') depth++;
            if (c === '}') depth--;
            i++;
        }
    }
    return i;
}

export function skipWs(s: string, i: number): number {
    while (i < s.length && /\s/.test(s[i])) i++;
    return i;
}

const IDENT = /[A-Za-z_]\w*/y;

export function readIdent(s: string, i: number): [string, number] | undefined {
    IDENT.lastIndex = i;
    const m = IDENT.exec(s);
    return m ? [m[0], i + m[0].length] : undefined;
}

/** The offset of the bracket closing the one at `i`, or -1. */
export function matchClose(s: string, i: number): number {
    const open = s[i];
    const close = open === '(' ? ')' : open === '[' ? ']' : '}';
    let depth = 0;
    for (let k = i; k < s.length; k++) {
        if (s[k] === open) depth++;
        else if (s[k] === close && --depth === 0) return k;
    }
    return -1;
}

/** The offset of the `>` closing the `<` at `i`, or -1 when a line or statement ends first. */
export function matchAngle(s: string, i: number): number {
    let depth = 0;
    for (let k = i; k < s.length; k++) {
        const c = s[k];
        if (c === '<') depth++;
        else if (c === '>' && --depth === 0) return k;
        else if (c === ';' || c === '{' || c === '}' || c === '=' || c === '\n') return -1;
    }
    return -1;
}

/** Reads a type written after `@`: `i32`, `**u8`, `[4]i32`, `[]i32`, `(i32, i32)`, `Geometry::Vec2`, `Pair<i32, f64>`. */
export function readType(s: string, i: number): { text: string; end: number } | undefined {
    i = skipWs(s, i);
    const start = i;
    for (;;) {
        if (s[i] === '*' || s[i] === '&') i++;
        else if (s[i] === '[') {
            const close = matchClose(s, i);
            if (close < 0) return undefined;
            i = close + 1;
        } else break;
        i = skipWs(s, i);
    }
    if (s[i] === '(') {
        const close = matchClose(s, i);
        if (close < 0) return undefined;
        i = close + 1;
    } else {
        let id = readIdent(s, i);
        if (!id) return undefined;
        i = id[1];
        for (;;) {
            const j = skipWs(s, i);
            if (!s.startsWith('::', j)) break;
            id = readIdent(s, skipWs(s, j + 2));
            if (!id) break;
            i = id[1];
        }
        const j = skipWs(s, i);
        if (s[j] === '<') {
            const close = matchAngle(s, j);
            if (close > 0) i = close + 1;
        }
    }
    return { text: normalizeType(s.slice(start, i)), end: i };
}

export function normalizeType(t: string): string {
    return t
        .replace(/\s+/g, ' ')
        .replace(/\s*(::|[*&(),\[\]<>])\s*/g, '$1')
        .replace(/,/g, ', ');
}

function lineStartOf(text: string, offset: number): number {
    return text.lastIndexOf('\n', offset - 1) + 1;
}

/**
 * The `//` comment lines above the line holding `offset`, up to the previous line of code.
 * Single blank lines between comment paragraphs are kept. When the comments run up to the
 * top of the file, the first ones describe the file, not this declaration: the doc then
 * starts at the first paragraph naming it, or after the file's header paragraph.
 */
function docAbove(text: string, offset: number, name?: string): string | undefined {
    const lines: string[] = [];
    let end = lineStartOf(text, offset) - 1;
    let blanks = 0;
    let reachedTop = false;
    while (end > 0) {
        const start = lineStartOf(text, end);
        const line = text.slice(start, end).trim();
        if (line === '') {
            if (++blanks > 1) break;
            lines.unshift('');
        } else if (/^\/\/\s*-{2,}.*-{2,}$/.test(line)) {
            break; // a section divider: // ---- Types ----
        } else if (line.startsWith('//')) {
            blanks = 0;
            lines.unshift(line.replace(/^\/\/\s?/, ''));
            if (start === 0) reachedTop = true;
        } else break;
        end = start - 1;
    }
    if (reachedTop) {
        const paragraphs = lines.join('\n').split(/\n\s*\n/);
        const naming = name ? paragraphs.findIndex((p) => new RegExp(`(^|[^\\w])${name.replace(/[^\w]/g, '\\$&')}([^\\w]|$)`).test(p)) : -1;
        const keep = naming >= 0 ? paragraphs.slice(naming) : paragraphs.length > 1 ? paragraphs.slice(1) : paragraphs;
        return keep.join('\n\n').trim() || undefined;
    }
    const doc = lines.join('\n').trim();
    return doc || undefined;
}

/** A `//` comment at the end of the line holding `offset`, as for a struct field. */
function docTrailing(text: string, code: string, offset: number): string | undefined {
    let end = text.indexOf('\n', offset);
    if (end < 0) end = text.length;
    for (let k = offset; k < end - 1; k++) {
        if (text[k] === '/' && text[k + 1] === '/' && code[k] === ' ') return text.slice(k + 2, end).trim() || undefined;
    }
    return undefined;
}

/** Splits `self, a @i32, nums ...@i32, ...` into parameters, keeping their offsets. */
function parseParams(code: string, from: number, to: number): { params: Param[]; dots: boolean } {
    const params: Param[] = [];
    let dots = false;
    let depth = 0;
    let start = from;
    const pieces: [number, number][] = [];
    for (let k = from; k <= to; k++) {
        const c = code[k];
        if (k === to || (c === ',' && depth === 0)) {
            pieces.push([start, k]);
            start = k + 1;
        } else if (c === '(' || c === '[' || c === '<') depth++;
        else if (c === ')' || c === ']' || c === '>') depth--;
    }
    for (const [a, b] of pieces) {
        const piece = code.slice(a, b);
        if (piece.trim() === '...') {
            dots = true;
            continue;
        }
        const m = /^(\s*)(&?)\s*([A-Za-z_]\w*)\s*(\.\.\.)?\s*(@)?/.exec(piece);
        if (!m) continue;
        const nameAt = a + piece.indexOf(m[3], m[1].length);
        const type = m[5] ? readType(code, a + m[0].length)?.text : undefined;
        params.push({ name: m[3], type, byRef: m[2] === '&', variadic: !!m[4], offset: nameAt });
    }
    return { params, dots };
}

/** End of a statement starting at `i`: the next `;`, or the end of the line, outside brackets. */
function statementEnd(code: string, i: number): number {
    let depth = 0;
    for (let k = i; k < code.length; k++) {
        const c = code[k];
        if (c === '(' || c === '[' || c === '{') depth++;
        else if (c === ')' || c === ']' || c === '}') {
            if (depth === 0) return k;
            depth--;
        } else if (depth === 0 && (c === ';' || c === '\n')) return k;
    }
    return code.length;
}

/** `T: Shape, U` as a map from each generic parameter to its constraint, if it has one. */
function constraints(generics: string | undefined): Map<string, string> {
    const out = new Map<string, string>();
    for (const part of generics?.split(',') ?? []) {
        const m = /^\s*([A-Za-z_]\w*)\s*(?::\s*(\S+))?/.exec(part);
        if (m && m[2]) out.set(m[1], m[2]);
    }
    return out;
}

/** Reads `<...>` at `i` (after spaces): its text and the offset after it. */
function readGenerics(code: string, i: number): { text?: string; end: number } {
    const j = skipWs(code, i);
    if (code[j] !== '<') return { end: i };
    const close = matchAngle(code, j);
    if (close < 0) return { end: i };
    return { text: normalizeType(code.slice(j + 1, close)).trim(), end: close + 1 };
}


/** Where a declaration starting at `at` begins, counting a `pub` before it. */
const declStartOf = (code: string, at: number) => {
    const m = /\bpub[ \t]+$/.exec(code.slice(Math.max(0, at - 20), at));
    return m ? at - (m[0].length) : at;
};

/** Whether the attributes at the start of the file, before anything else, include `no_prelude`. */
function saysNoPrelude(code: string): boolean {
    const leading = /^\s*(?:#\s*\([^)]*\)\s*)*/.exec(code)![0];
    return /\bno_prelude\b/.test(leading);
}

export function parse(text: string): ParsedFile {
    const code = mask(text);
    const symbols: ElizSymbol[] = [];
    const imports: Import[] = [];
    const extendBlocks: Extend[] = [];
    const bodies: [number, number][] = [];

    const lineStarts = [0];
    for (let k = 0; k < text.length; k++) if (text[k] === '\n') lineStarts.push(k + 1);

    for (const m of code.matchAll(/\bimport\b[ \t]*/g)) {
        const at = m.index + m[0].length;
        if (text[at] !== '"') continue;
        const end = text.indexOf('"', at + 1);
        const eol = text.indexOf('\n', at);
        if (end < at || (eol >= 0 && end > eol)) continue;
        const as = /^[ \t]+as[ \t]+([A-Za-z_]\w*)/.exec(code.slice(end + 1, end + 100));
        imports.push({ path: text.slice(at + 1, end), as: as?.[1], offset: at + 1, length: end - at - 1 });
    }

    // Blocks that own methods: `extend Type { ... }` and `interface Name { ... }`.
    const owners: { owner: string; within: string; body: [number, number] }[] = [];

    for (const m of code.matchAll(/\bextend\b/g)) {
        const t = readType(code, m.index + 6);
        if (!t) continue;
        let i = skipWs(code, t.end);
        let iface: string | undefined;
        if (code[i] === ':' && code[i + 1] !== ':') {
            const it = readType(code, i + 1);
            if (it) {
                iface = it.text;
                i = skipWs(code, it.end);
            }
        }
        const typeAt = skipWs(code, m.index + 6);
        let end = i;
        if (code[i] === '{') {
            const close = matchClose(code, i);
            end = close < 0 ? code.length : close + 1;
            owners.push({ owner: t.text, within: `extend ${t.text}${iface ? `: ${iface}` : ''}`, body: [i, end] });
        }
        extendBlocks.push({ type: t.text, iface, offset: typeAt, span: [lineStartOf(text, m.index), end] });
    }

    for (const m of code.matchAll(/\binterface\s+([A-Za-z_]\w*)/g)) {
        const g = readGenerics(code, m.index + m[0].length);
        const open = skipWs(code, g.end);
        let end = open;
        if (code[open] === '{') {
            const close = matchClose(code, open);
            end = close < 0 ? code.length : close + 1;
            owners.push({ owner: m[1], within: `interface ${m[1]}`, body: [open, end] });
        }
        const start = declStartOf(code, m.index);
        symbols.push({
            name: m[1],
            kind: 'interface',
            offset: m.index + m[0].length - m[1].length,
            generics: g.text,
            pub: start !== m.index,
            doc: docAbove(text, start, m[1]),
            span: [lineStartOf(text, start), end],
        });
    }

    const ownerOf = (offset: number) => {
        let best: (typeof owners)[number] | undefined;
        for (const o of owners) if (o.body[0] < offset && offset < o.body[1] && (!best || o.body[0] > best.body[0])) best = o;
        return best;
    };

    for (const m of code.matchAll(/\bfunct\b/g)) {
        const declStart = declStartOf(code, m.index);
        const g = readGenerics(code, m.index + 5);
        const j = skipWs(code, g.end);
        const id = readIdent(code, j);
        if (!id) continue;
        const name = id[0];
        const nameAt = j;
        let after = skipWs(code, id[1]);
        let params: Param[] = [];
        let dots = false;
        if (code[after] === '(') {
            const close = matchClose(code, after);
            if (close < 0) continue;
            ({ params, dots } = parseParams(code, after + 1, close));
            after = close + 1;
        }
        let ret: string | undefined;
        let k = after;
        while (code[k] === ' ' || code[k] === '\t') k++;
        if (code[k] === '@') {
            const t = readType(code, k + 1);
            if (t) {
                ret = t.text;
                after = t.end;
            }
        }
        after = skipWs(code, after);
        let end = after;
        let body: [number, number] | undefined;
        if (code[after] === '{') {
            const close = matchClose(code, after);
            body = [after, close < 0 ? code.length : close];
            end = body[1] + 1;
        } else if (code[after] === '=' && code[after + 1] !== '=') {
            body = [after, statementEnd(code, after + 1)];
            end = body[1];
        } else if (code[after] === ';') end = after + 1;
        if (body) bodies.push(body);
        const block = ownerOf(m.index);
        symbols.push({
            name,
            kind: block ? 'method' : 'function',
            offset: nameAt,
            owner: block?.owner,
            within: block?.within,
            type: ret,
            generics: g.text,
            pub: declStart !== m.index,
            params,
            variadic: dots,
            doc: docAbove(text, declStart, name),
            span: [lineStartOf(text, declStart), end],
        });
        const bounds = constraints(g.text);
        const bind = (t: string) => t.replace(/[A-Za-z_]\w*/g, (w) => bounds.get(w) ?? w);
        for (const p of params) {
            let type = p.type;
            if (p.name === 'self' && !type) type = block?.owner;
            else if (type && p.variadic) type = `[]${type}`;
            const bound = type && bounds.size ? bind(type) : undefined;
            symbols.push({ name: p.name, kind: 'parameter', offset: p.offset, type, bound: bound !== type ? bound : undefined, scope: [declStart, body ? body[1] : after] });
        }
    }

    const scopeOf = (offset: number): [number, number] | undefined => {
        let best: [number, number] | undefined;
        for (const b of bodies) if (b[0] < offset && offset < b[1] && (!best || b[0] > best[0])) best = b;
        return best;
    };

    for (const m of code.matchAll(/\bstruct\s+([A-Za-z_]\w*)/g)) {
        const g = readGenerics(code, m.index + m[0].length);
        const open = skipWs(code, g.end);
        const start = declStartOf(code, m.index);
        const sym: ElizSymbol = {
            name: m[1],
            kind: 'struct',
            offset: m.index + m[0].length - m[1].length,
            generics: g.text,
            pub: start !== m.index,
            doc: docAbove(text, start, m[1]),
            span: [lineStartOf(text, start), open + 1],
        };
        symbols.push(sym);
        if (code[open] !== '{') continue;
        const close = matchClose(code, open);
        const bodyEnd = close < 0 ? code.length : close;
        sym.span![1] = bodyEnd + 1;
        const fields = /([A-Za-z_]\w*)\s*@/g;
        fields.lastIndex = open + 1;
        let f: RegExpExecArray | null;
        while ((f = fields.exec(code)) && f.index < bodyEnd) {
            const t = readType(code, f.index + f[0].length);
            symbols.push({ name: f[1], kind: 'field', owner: m[1], type: t?.text, offset: f.index, doc: docTrailing(text, code, f.index) });
            if (t) fields.lastIndex = t.end;
        }
    }

    // alias int = @i32, alias say = io::println
    for (const m of code.matchAll(/\balias\s+([A-Za-z_]\w*)\s*(=)?[ \t]*/g)) {
        const at = m.index + m[0].length;
        let type: string | undefined;
        let target: string | undefined;
        let end = at;
        if (m[2] && code[at] === '@') {
            const t = readType(code, at + 1);
            type = t?.text;
            end = t?.end ?? end;
        } else if (m[2]) {
            const n = /^[A-Za-z_]\w*(?:\s*::\s*[A-Za-z_]\w*)*/.exec(code.slice(at, at + 200));
            if (n) {
                target = n[0].replace(/\s+/g, '');
                end = at + n[0].length;
            }
        }
        const start = declStartOf(code, m.index);
        symbols.push({
            name: m[1],
            kind: 'alias',
            offset: m.index + m[0].indexOf(m[1], 5),
            type,
            target,
            pub: start !== m.index,
            doc: docAbove(text, start, m[1]),
            span: [start, end],
        });
    }

    for (const m of code.matchAll(/\bmodule\s+([A-Za-z_]\w*)/g)) {
        symbols.push({ name: m[1], kind: 'module', offset: m.index + m[0].length - m[1].length, span: [m.index, m.index + m[0].length] });
    }

    for (const m of code.matchAll(/\b(var|const|global)\b/g)) {
        const id = readIdent(code, skipWs(code, m.index + m[0].length));
        if (!id) continue;
        const nameAt = id[1] - id[0].length;
        let type: string | undefined;
        let after = id[1];
        const at = skipWs(code, after);
        if (code[at] === '@') {
            const t = readType(code, at + 1);
            if (t) {
                type = t.text;
                after = t.end;
            }
        }
        let init: string | undefined;
        const eq = skipWs(code, after);
        if (code[eq] === '=' && code[eq + 1] !== '=') {
            const end = statementEnd(code, eq + 1);
            init = text.slice(eq + 1, end).replace(/\/\/.*$|\/\*[\s\S]*?\*\//g, '').trim();
        }
        const scope = scopeOf(m.index);
        const start = declStartOf(code, m.index);
        symbols.push({
            name: id[0],
            kind: m[1] === 'const' ? 'constant' : 'variable',
            offset: nameAt,
            type,
            init,
            scope,
            pub: !scope && start !== m.index,
            doc: scope ? undefined : docAbove(text, start, id[0]),
            span: scope ? undefined : [lineStartOf(text, start), statementEnd(code, nameAt)],
        });
    }

    symbols.sort((a, b) => a.offset - b.offset);
    return { symbols, imports, extends: extendBlocks, noPrelude: saysNoPrelude(code), code, lineStarts };
}

export function positionOf(file: ParsedFile, offset: number): { line: number; character: number } {
    let lo = 0;
    let hi = file.lineStarts.length - 1;
    while (lo < hi) {
        const mid = (lo + hi + 1) >> 1;
        if (file.lineStarts[mid] <= offset) lo = mid;
        else hi = mid - 1;
    }
    return { line: lo, character: offset - file.lineStarts[lo] };
}

/** `a @i32`, `&self`, `nums ...@i32`. */
export function paramText(p: Param): string {
    return `${p.byRef ? '&' : ''}${p.name}${p.type ? (p.variadic ? ' ...@' : ' @') + p.type : ''}`;
}

/** `funct add(a @i32, b @i32) @i32`, `struct Point`, `var x @i32` and so on. */
export function signature(s: ElizSymbol): string {
    const typed = (name: string, type?: string) => (type ? `${name} @${type}` : name);
    const pub = s.pub ? 'pub ' : '';
    const generics = s.generics ? `<${s.generics}>` : '';
    switch (s.kind) {
        case 'function':
        case 'method': {
            const list = (s.params ?? []).map(paramText);
            if (s.variadic) list.push('...');
            return `${pub}funct${generics} ${s.name}(${list.join(', ')})${s.type ? ` @${s.type}` : ''}`;
        }
        case 'struct':
            return `${pub}struct ${s.name}${generics}`;
        case 'interface':
            return `${pub}interface ${s.name}${generics}`;
        case 'field':
            return typed(s.name, s.type);
        case 'alias':
            return `${pub}alias ${s.name} = ${s.type ? '@' + s.type : s.target ?? ''}`.trim();
        case 'module':
            return `module ${s.name}`;
        case 'parameter':
            return typed(s.name, s.type);
        case 'variable':
        case 'constant': {
            // A variable outside any function is a global.
            const word = s.kind === 'constant' ? 'const' : s.scope ? 'var' : 'global';
            const value = !s.type && s.init ? ` = ${s.init.length > 40 ? s.init.slice(0, 40) + '…' : s.init}` : '';
            return `${pub}${word} ${typed(s.name, s.type)}${value}`;
        }
    }
}
