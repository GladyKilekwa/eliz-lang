// @ts-check
import { defineConfig } from 'astro/config';
import { readFileSync } from 'node:fs';
import sitemap from '@astrojs/sitemap';

// Eliz code is coloured with the VS Code extension's grammar, so the site and the editor agree
const grammar = JSON.parse(readFileSync(new URL('../editors/vscode/language/eliz.tmLanguage.json', import.meta.url), 'utf8'));
export const eliz = { ...grammar, name: 'eliz', aliases: ['elz'] };
const theme = JSON.parse(readFileSync(new URL('./src/eliz-theme.json', import.meta.url), 'utf8'));

export default defineConfig({
    site: 'https://eliz-lang.org',
    trailingSlash: 'always',
    integrations: [sitemap({ filter: (page) => !page.includes('/404') })],
    markdown: {
        shikiConfig: { theme, langs: [eliz] },
    },
    vite: {
        server: { fs: { allow: ['..'] } }, // the tour is ../docs/tour.md
    },
});
