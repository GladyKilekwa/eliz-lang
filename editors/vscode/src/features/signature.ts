// Shows a function's parameters while its arguments are typed.

import * as vscode from 'vscode';
import { KEYWORDS } from '../language';
import { paramText } from '../parser';
import { chainBefore, Found, isSelf, Scope } from '../resolve';
import { ElizIndex } from '../workspace';

export class SignatureProvider implements vscode.SignatureHelpProvider {
    constructor(private index: ElizIndex) {}

    provideSignatureHelp(doc: vscode.TextDocument, pos: vscode.Position) {
        const file = this.index.get(doc.uri.fsPath);
        if (!file) return undefined;
        const code = file.code;
        const offset = doc.offsetAt(pos);

        // Walk back to the unclosed `(`, counting the commas before the cursor.
        let depth = 0;
        let commas = 0;
        let k = offset - 1;
        for (; k >= 0 && k > offset - 4000; k--) {
            const c = code[k];
            if (c === ')' || c === ']') depth++;
            else if (c === '(' || c === '[') {
                if (depth === 0) break;
                depth--;
            } else if (depth === 0 && c === ',') commas++;
            else if (depth === 0 && (c === ';' || c === '{' || c === '}')) return undefined;
        }
        if (code[k] !== '(') return undefined;

        const before = code.slice(Math.max(0, k - 300), k);
        // max!<i64>(: the callee is before the type arguments
        const generic = /!\s*<[^<>()]*>\s*$/.exec(before);
        const callee = /([A-Za-z_]\w*)\s*$/.exec(generic ? before.slice(0, generic.index) : before);
        if (!callee || KEYWORDS.some((w) => w.name === callee[1])) return undefined;
        const nameStart = k - (before.length - callee.index);
        const pre = code.slice(Math.max(0, nameStart - 300), nameStart);
        if (/\bfunct\b[^;{}()]*$/.test(pre)) return undefined; // writing a declaration, not a call

        const scope = new Scope(this.index, doc.uri.fsPath, offset);
        let fn: Found | undefined;
        let viaDot = false;
        const owner = /([A-Za-z_]\w*)\s*::\s*$/.exec(pre);
        const dot = /\.\s*$/.exec(pre);
        if (owner) fn = scope.follow(scope.qualified(owner[1], callee[1]));
        else if (dot) {
            const chain = chainBefore(code, nameStart - dot[0].length);
            const type = chain ? scope.exprType(chain) : undefined;
            fn = type ? scope.member(type, callee[1], 'method') : undefined;
            viaDot = true;
        } else fn = scope.callable(callee[1]);
        if (!fn || (fn.sym.kind !== 'function' && fn.sym.kind !== 'method')) return undefined;

        const s = fn.sym;
        const params = (s.params ?? []).slice(viaDot && isSelf(s) ? 1 : 0);
        let label = `${s.name}(`;
        const infos: vscode.ParameterInformation[] = [];
        params.forEach((p, i) => {
            if (i) label += ', ';
            const text = paramText(p);
            infos.push(new vscode.ParameterInformation([label.length, label.length + text.length]));
            label += text;
        });
        if (s.variadic) label += params.length ? ', ...' : '...';
        label += ')' + (s.type ? ` @${s.type}` : '');

        const info = new vscode.SignatureInformation(label, s.doc ? new vscode.MarkdownString(s.doc.replace(/\n/g, '  \n')) : undefined);
        info.parameters = infos;
        const help = new vscode.SignatureHelp();
        help.signatures = [info];
        help.activeSignature = 0;
        help.activeParameter = Math.min(commas, Math.max(params.length - 1, 0));
        return help;
    }
}
