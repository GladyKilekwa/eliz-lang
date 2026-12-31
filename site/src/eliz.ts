// Eliz code is coloured with the VS Code extension's grammar, so the site and the editor agree
import grammar from '../../editors/vscode/language/eliz.tmLanguage.json';
import theme from './eliz-theme.json';

export const eliz = { ...grammar, name: 'eliz', aliases: ['elz'] } as any;
export const paper = theme as any;
