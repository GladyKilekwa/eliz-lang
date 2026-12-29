// Finds and caches parsed Eliz files, and resolves imports between them.

import * as fs from 'fs';
import * as path from 'path';
import * as vscode from 'vscode';
import { FILE_EXTENSIONS, IMPORT_FOLDER } from './language';
import { parse, ParsedFile } from './parser';

export interface Loaded {
    fsPath: string;
    file: ParsedFile;
}

const MAX_FILES = 64;

function isFile(p: string): boolean {
    try {
        return fs.statSync(p).isFile();
    } catch {
        return false;
    }
}

export class ElizIndex {
    private cache = new Map<string, { stamp: string; file: ParsedFile }>();

    /** A parsed file: from its editor when open (so unsaved edits count), else from disk. */
    get(fsPath: string): ParsedFile | undefined {
        const open = vscode.workspace.textDocuments.find((d) => d.uri.fsPath === fsPath);
        let stamp: string;
        let read: () => string;
        if (open) {
            stamp = `v${open.version}`;
            read = () => open.getText();
        } else {
            try {
                stamp = `m${fs.statSync(fsPath).mtimeMs}`;
            } catch {
                return undefined;
            }
            read = () => fs.readFileSync(fsPath, 'utf8');
        }
        const hit = this.cache.get(fsPath);
        if (hit && hit.stamp === stamp) return hit.file;
        const file = parse(read());
        this.cache.set(fsPath, { stamp, file });
        return file;
    }

    forget(fsPath: string) {
        this.cache.delete(fsPath);
    }

    /** Folders searched for an import from `fromFile`, in order. */
    importRoots(fromFile: string): string[] {
        const dir = path.dirname(fromFile);
        const folder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(fromFile))?.uri.fsPath;
        const roots = [dir];
        // An `import` folder next to the file, or in any folder above it up to the workspace folder.
        for (let d = dir; ; d = path.dirname(d)) {
            roots.push(path.join(d, IMPORT_FOLDER));
            if (!folder || d === folder || path.dirname(d) === d || !d.startsWith(folder)) break;
        }
        const extra = vscode.workspace.getConfiguration('eliz', vscode.Uri.file(fromFile)).get<string[]>('importPaths', []);
        for (const p of extra) roots.push(path.isAbsolute(p) ? p : path.join(folder ?? dir, p));
        return [...new Set(roots)];
    }

    /** The file an import names, if it can be found. */
    resolve(fromFile: string, importPath: string): string | undefined {
        for (const root of this.importRoots(fromFile)) {
            for (const ext of ['', ...FILE_EXTENSIONS]) {
                const p = path.join(root, importPath + ext);
                if ((ext || FILE_EXTENSIONS.includes(path.extname(p))) && isFile(p)) return p;
            }
        }
        return undefined;
    }

    /** The file itself, then everything it imports, directly or not. */
    visible(fsPath: string): Loaded[] {
        const out: Loaded[] = [];
        const seen = new Set<string>();
        const queue = [fsPath];
        while (queue.length && out.length < MAX_FILES) {
            const p = queue.shift()!;
            if (seen.has(p)) continue;
            seen.add(p);
            const file = this.get(p);
            if (!file) continue;
            out.push({ fsPath: p, file });
            for (const imp of file.imports) {
                const target = this.resolve(p, imp.path);
                if (target && !seen.has(target)) queue.push(target);
            }
        }
        return out;
    }

    /** Import paths available from a file, such as `ESL/IO`. */
    modules(fromFile: string): string[] {
        const found = new Set<string>();
        const roots = this.importRoots(fromFile);
        const walk = (root: string, dir: string, depth: number) => {
            let entries: fs.Dirent[];
            try {
                entries = fs.readdirSync(dir, { withFileTypes: true });
            } catch {
                return;
            }
            for (const e of entries) {
                if (found.size > 500) return;
                const p = path.join(dir, e.name);
                if (e.isDirectory()) {
                    // Another root is listed on its own, with its own paths.
                    if (depth < 4 && !e.name.startsWith('.') && e.name !== 'node_modules' && e.name !== 'build' && !roots.includes(p)) walk(root, p, depth + 1);
                } else if (FILE_EXTENSIONS.includes(path.extname(e.name)) && p !== fromFile) {
                    found.add(path.relative(root, p).slice(0, -path.extname(e.name).length).split(path.sep).join('/'));
                }
            }
        };
        for (const root of roots) walk(root, root, 0);
        return [...found].sort();
    }
}
