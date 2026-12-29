# Eliz

Eliz is a programming language implemented in C++. This repository is being restarted from scratch.

## Layout

| Folder | What it holds |
| --- | --- |
| [`legacy/`](legacy/) | The original compiler (C++, generating LLVM IR with LLVM 14), its `ESL` standard library and docs site. Kept for recognition only; it is no longer developed, and the full history is in git. |
| [`editors/vscode/`](editors/vscode/) | The VS Code extension for `.elz`, `.eliz` and `.melz` files. |

New work goes at the top level.

To build the old compiler (macOS, needs `brew install llvm@14`):

```sh
cd legacy && bash build.sh
```
