// A light scanner for Eliz source. It is not the compiler's parser: it only finds
// declarations (functions, methods, structs, fields, aliases, variables, imports)
// well enough for completion, hover, go to definition and the outline, and it
// never fails on code that is half typed.

export type Kind = 'function' | 'method' | 'struct' | 'field' | 'alias' | 'variable' | 'constant' | 'parameter' | 'module';

export interface Param {
    name: string;
    type?: string;
    byRef: boolean;
    offset: number;
}

export interface ElizSymbol {
    name: string;
    kind: Kind;
    /** Offset of the name in the file. */
    offset: number;
    /** Methods: the type before `::`. Fields: their struct. */
    owner?: string;
    /** Variables, fields, parameters: their type. Functions: the return type. Aliases: the aliased type. */
    type?: string;
    /** A variable declared without a type: its initial value, to infer the type from. */
    init?: string;
    params?: Param[];
    variadic?: boolean;
    doc?: string;
    /** Variables and parameters inside a function: the offsets of its body. */
    scope?: [number, number];
    /** Top-level declarations: the offsets of the whole declaration. */
    span?: [number, number];
}

export interface Import {
    path: string;
    offset: number;
    length: number;
}

export interface ParsedFile {
    symbols: ElizSymbol[];
    imports: Import[];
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

/** Reads a type written after `@`: `i32`, `*i8`, `**i8`, `(bool, String)`, `i32[4]`. */
export function readType(s: string, i: number): { text: string; end: number } | undefined {
    i = skipWs(s, i);
    const start = i;
    while (s[i] === '*' || s[i] === '&') i++;
    if (s[i] === '(') {
        const close = matchClose(s, i);
        if (close < 0) return undefined;
        i = close + 1;
    } else {
        const id = readIdent(s, i);
        if (!id) return undefined;
        i = id[1];
    }
    const j = skipWs(s, i);
    if (s[j] === '[') {
        const close = matchClose(s, j);
        if (close > 0) i = close + 1;
    }
    return { text: normalizeType(s.slice(start, i)), end: i };
}

export function normalizeType(t: string): string {
    return t.replace(/\s+/g, ' ').replace(/\s*([*&(),\[\]])\s*/g, '$1').replace(/,/g, ', ');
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

/** Splits `a @i32, &self @String` into parameters, keeping their offsets. */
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
        } else if (c === '(' || c === '[') depth++;
        else if (c === ')' || c === ']') depth--;
    }
    for (const [a, b] of pieces) {
        const piece = code.slice(a, b);
        if (piece.trim() === '...') {
            dots = true;
            continue;
        }
        const m = /^(\s*)(&?)\s*([A-Za-z_]\w*)\s*(@)?/.exec(piece);
        if (!m) continue;
        const nameAt = a + piece.indexOf(m[3], m[1].length);
        const type = m[4] ? readType(code, a + m[0].length)?.text : undefined;
        params.push({ name: m[3], type, byRef: m[2] === '&', offset: nameAt });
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

export function parse(text: string): ParsedFile {
    const code = mask(text);
    const symbols: ElizSymbol[] = [];
    const imports: Import[] = [];
    const bodies: [number, number][] = [];

    const lineStarts = [0];
    for (let k = 0; k < text.length; k++) if (text[k] === '\n') lineStarts.push(k + 1);

    for (const m of code.matchAll(/\bimport\b[ \t]*/g)) {
        const at = m.index + m[0].length;
        if (text[at] === '"') {
            const end = text.indexOf('"', at + 1);
            const eol = text.indexOf('\n', at);
            if (end > at && (eol < 0 || end < eol)) imports.push({ path: text.slice(at + 1, end), offset: at + 1, length: end - at - 1 });
        } else {
            const id = /^[A-Za-z_]\w*(?:[ \t]*::[ \t]*[A-Za-z_]\w*)*/.exec(code.slice(at, at + 200));
            if (id) imports.push({ path: id[0].replace(/\s*::\s*/g, '/'), offset: at, length: id[0].length });
        }
    }

    for (const m of code.matchAll(/\bfunct\b/g)) {
        const declStart = m.index;
        const variadic = /\bvariadic\s+(?:\w+\s+)*$/.test(code.slice(Math.max(0, declStart - 60), declStart));
        let i = declStart + 5;
        let ret: string | undefined;
        let j = skipWs(code, i);
        if (code[j] === '@') {
            const t = readType(code, j + 1);
            if (t) {
                ret = t.text;
                i = t.end;
            }
        }
        j = skipWs(code, i);
        let k = j;
        while (code[k] === '*' || code[k] === '&') k++;
        const first = readIdent(code, k);
        if (!first) continue;
        let name = first[0];
        let nameAt = k;
        let owner: string | undefined;
        let after = skipWs(code, first[1]);
        if (code.startsWith('::', after)) {
            const second = readIdent(code, skipWs(code, after + 2));
            if (!second) continue;
            owner = code.slice(j, first[1]);
            name = second[0];
            nameAt = second[1] - name.length;
            after = skipWs(code, second[1]);
        }
        let params: Param[] = [];
        let dots = false;
        if (code[after] === '(') {
            const close = matchClose(code, after);
            if (close < 0) continue;
            ({ params, dots } = parseParams(code, after + 1, close));
            after = skipWs(code, close + 1);
        }
        let end = after;
        let body: [number, number] | undefined;
        if (code[after] === '{') {
            const close = matchClose(code, after);
            body = [after, close < 0 ? code.length : close];
            bodies.push(body);
            end = body[1] + 1;
        }
        symbols.push({
            name,
            kind: owner ? 'method' : 'function',
            offset: nameAt,
            owner,
            type: ret,
            params,
            variadic: variadic || dots,
            doc: docAbove(text, declStart, name),
            span: [lineStartOf(text, declStart), end],
        });
        for (const p of params) {
            symbols.push({ name: p.name, kind: 'parameter', offset: p.offset, type: p.type, scope: [declStart, body ? body[1] : after] });
        }
    }

    const scopeOf = (offset: number): [number, number] | undefined => {
        let best: [number, number] | undefined;
        for (const b of bodies) if (b[0] < offset && offset < b[1] && (!best || b[0] > best[0])) best = b;
        return best;
    };

    for (const m of code.matchAll(/\bstruct\s+([A-Za-z_]\w*)\s*\{/g)) {
        const open = m.index + m[0].length - 1;
        const close = matchClose(code, open);
        const bodyEnd = close < 0 ? code.length : close;
        symbols.push({
            name: m[1],
            kind: 'struct',
            offset: m.index + m[0].indexOf(m[1], 6),
            doc: docAbove(text, m.index, m[1]),
            span: [lineStartOf(text, m.index), bodyEnd + 1],
        });
        const fields = /([A-Za-z_]\w*)\s*@/g;
        fields.lastIndex = open + 1;
        let f: RegExpExecArray | null;
        while ((f = fields.exec(code)) && f.index < bodyEnd) {
            const t = readType(code, f.index + f[0].length);
            symbols.push({ name: f[1], kind: 'field', owner: m[1], type: t?.text, offset: f.index, doc: docTrailing(text, code, f.index) });
            if (t) fields.lastIndex = t.end;
        }
    }

    for (const m of code.matchAll(/\balias\s+([A-Za-z_]\w*)\s+/g)) {
        const t = readType(code, m.index + m[0].length);
        symbols.push({
            name: m[1],
            kind: 'alias',
            offset: m.index + m[0].indexOf(m[1], 5),
            type: t?.text,
            doc: docAbove(text, m.index),
            span: [m.index, t?.end ?? m.index + m[0].length],
        });
    }

    for (const m of code.matchAll(/\bmodule\s+([A-Za-z_]\w*)/g)) {
        symbols.push({ name: m[1], kind: 'module', offset: m.index + m[0].length - m[1].length, span: [m.index, m.index + m[0].length] });
    }

    for (const m of code.matchAll(/\b(var|const)\b/g)) {
        let i = m.index + m[0].length;
        let type: string | undefined;
        const j = skipWs(code, i);
        if (code[j] === '@') {
            const t = readType(code, j + 1);
            if (t) {
                type = t.text;
                i = t.end;
            }
        }
        const id = readIdent(code, skipWs(code, i));
        if (!id) continue;
        const nameAt = id[1] - id[0].length;
        let init: string | undefined;
        const eq = skipWs(code, id[1]);
        if (code[eq] === '=' && code[eq + 1] !== '=') {
            const end = statementEnd(code, eq + 1);
            init = text.slice(eq + 1, end).replace(/\/\/.*$|\/\*[\s\S]*?\*\//g, '').trim();
        }
        const scope = scopeOf(m.index);
        symbols.push({
            name: id[0],
            kind: m[1] === 'const' ? 'constant' : 'variable',
            offset: nameAt,
            type,
            init,
            scope,
            doc: scope ? undefined : docAbove(text, m.index, id[0]),
            span: scope ? undefined : [lineStartOf(text, m.index), statementEnd(code, nameAt)],
        });
    }

    symbols.sort((a, b) => a.offset - b.offset);
    return { symbols, imports, code, lineStarts };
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

/** `funct @i32 add(a @i32, b @i32)`, `struct Point`, `var @i32 x` and so on. */
export function signature(s: ElizSymbol): string {
    const typed = (name: string, type?: string) => (type ? `${name} @${type}` : name);
    switch (s.kind) {
        case 'function':
        case 'method': {
            const params = (s.params ?? []).map((p) => (p.byRef ? '&' : '') + typed(p.name, p.type)).join(', ');
            const name = s.owner ? `${s.owner}::${s.name}` : s.name;
            return `${s.variadic ? 'variadic ' : ''}funct${s.type ? ` @${s.type}` : ''} ${name}(${params})`;
        }
        case 'struct':
            return `struct ${s.name}`;
        case 'field':
            return typed(s.name, s.type);
        case 'alias':
            return `alias ${s.name} ${s.type ?? ''}`.trim();
        case 'module':
            return `module ${s.name}`;
        case 'parameter':
            return typed(s.name, s.type);
        case 'variable':
        case 'constant': {
            const word = s.kind === 'constant' ? 'const' : 'var';
            return `${word}${s.type ? ` @${s.type}` : ''} ${s.name}${!s.type && s.init ? ` = ${s.init.length > 40 ? s.init.slice(0, 40) + '…' : s.init}` : ''}`;
        }
    }
}
