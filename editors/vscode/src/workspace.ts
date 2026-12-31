// Finds and caches parsed Eliz files, and resolves imports between them.

import * as fs from 'fs';
import * as path from 'path';
import * as vscode from 'vscode';
import { FILE_EXTENSIONS, LIBRARY_FOLDER, PRELUDE } from './language';
import { parse, ParsedFile } from './parser';

export interface Loaded {
    fsPath: string;
    file: ParsedFile;
    /** The prelude, whose public names are visible without a module in front. */
    prelude: boolean;
}

const MAX_FILES = 64;

function isFile(p: string): boolean {
    try {
        return fs.statSync(p).isFile();
    } catch {
        return false;
    }
}

function isDir(p: string): boolean {
    try {
        return fs.statSync(p).isDirectory();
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

    /** Folders searched for an import from `fromFile`, in order. As in the compiler, `./geometry`
     * and `../shapes/circle` are next to the file, and anything else is in the library folders. */
    importRoots(fromFile: string, importPath: string): string[] {
        if (isRelative(importPath)) return [path.dirname(fromFile)];
        return this.libraryFolders(fromFile);
    }

    /** Where library imports such as `esl/io` are found: a `lib` folder holding `esl` next to the
     * file or above it (the compiler's source tree), the `lib` folder of the `eliz` on the PATH,
     * then the `eliz.importPaths` setting. */
    libraryFolders(fromFile: string): string[] {
        const folders: string[] = [];
        for (let d = path.dirname(fromFile); ; d = path.dirname(d)) {
            const lib = path.join(d, LIBRARY_FOLDER);
            if (isDir(path.join(lib, 'esl'))) folders.push(lib);
            if (path.dirname(d) === d) break;
        }
        const installed = this.installedLibrary();
        if (installed) folders.push(installed);
        const workspaceFolder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(fromFile))?.uri.fsPath;
        const extra = vscode.workspace.getConfiguration('eliz', vscode.Uri.file(fromFile)).get<string[]>('importPaths', []);
        for (const p of extra) folders.push(path.isAbsolute(p) ? p : path.join(workspaceFolder ?? path.dirname(fromFile), p));
        return [...new Set(folders)];
    }

    private installed?: string | null;

    /** The compiler looks for the library next to itself: the `lib` folder beside `eliz`. */
    private installedLibrary(): string | undefined {
        if (this.installed === undefined) {
            this.installed = null;
            const exe = process.platform === 'win32' ? 'eliz.exe' : 'eliz';
            for (const dir of (process.env.PATH ?? '').split(path.delimiter)) {
                const candidate = path.join(dir, exe);
                if (!dir || !isFile(candidate)) continue;
                const lib = path.join(path.dirname(fs.realpathSync(candidate)), LIBRARY_FOLDER);
                if (isDir(lib)) this.installed = lib;
                break;
            }
        }
        return this.installed ?? undefined;
    }

    /** The file an import names, if it can be found. */
    resolve(fromFile: string, importPath: string): string | undefined {
        for (const root of this.importRoots(fromFile, importPath)) {
            for (const ext of ['', ...FILE_EXTENSIONS]) {
                const p = path.join(root, importPath + ext);
                if ((ext || FILE_EXTENSIONS.includes(path.extname(p))) && isFile(p)) return p;
            }
        }
        return undefined;
    }

    /** The prelude a file sees, unless it or its package turns the prelude off. */
    prelude(fsPath: string, file: ParsedFile): string | undefined {
        if (file.noPrelude || packageTurnsOffPrelude(fsPath)) return undefined;
        const prelude = this.resolve(fsPath, PRELUDE);
        return prelude === fsPath ? undefined : prelude;
    }

    /** The file itself, then the prelude, then everything they import, directly or not. */
    visible(fsPath: string): Loaded[] {
        const out: Loaded[] = [];
        const seen = new Set<string>();
        const queue = [fsPath];
        const self = this.get(fsPath);
        const prelude = self && this.prelude(fsPath, self);
        if (prelude) queue.push(prelude);
        while (queue.length && out.length < MAX_FILES) {
            const p = queue.shift()!;
            if (seen.has(p)) continue;
            seen.add(p);
            const file = this.get(p);
            if (!file) continue;
            out.push({ fsPath: p, file, prelude: p === prelude });
            for (const imp of file.imports) {
                const target = this.resolve(p, imp.path);
                if (target && !seen.has(target)) queue.push(target);
            }
        }
        return out;
    }

    /** Import paths available from a file: library ones such as `esl/io`, or once `./` or `../`
     * is typed, the files that path leads to. */
    modules(fromFile: string, typed: string): string[] {
        const found = new Set<string>();
        const relative = /^(?:\.\.?\/)+/.exec(typed)?.[0];
        const roots = relative ? [path.resolve(path.dirname(fromFile), relative)] : this.libraryFolders(fromFile);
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
                    const importPath = path.relative(root, p).slice(0, -path.extname(e.name).length).split(path.sep).join('/');
                    if (importPath !== PRELUDE) found.add((relative ?? '') + importPath);
                }
            }
        };
        for (const root of roots) walk(root, root, 0);
        return [...found].sort();
    }
}

function isRelative(importPath: string): boolean {
    return importPath.startsWith('./') || importPath.startsWith('../');
}

/** `prelude = false` in the `eliz.toml` of the package the file is in. */
function packageTurnsOffPrelude(fsPath: string): boolean {
    for (let d = path.dirname(fsPath); ; d = path.dirname(d)) {
        const manifest = path.join(d, 'eliz.toml');
        if (isFile(manifest)) return /^\s*prelude\s*=\s*false\b/m.test(fs.readFileSync(manifest, 'utf8'));
        if (path.dirname(d) === d) return false;
    }
}
