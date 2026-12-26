// Reads a Labrador header into the declarations and comments a reference page
// is built from.
//
// THIS IS NOT A C++ PARSER. It is a line reader that leans on the shape
// CONVENTIONS fixes for every engine header: Allman braces, one statement per
// line or a statement continued across lines, and a `//` comment directly above
// the declaration it describes. A comment separated from the next declaration by a blank line
// describes nothing below it and is kept as a free-standing note. What the
// reader does not understand it reports by file and line rather than guessing
// (PHILOSOPHY T6), so a header that outgrows it fails the site build instead
// of publishing a wrong page.
//
// The alternatives, and why this was chosen over them, are in the reference's
// own introduction page (src/content/docs/docs/reference/index.mdx).

export type Access = 'public' | 'protected' | 'private';

export interface Declaration {
	// As written, dedented, with a body reduced to `;` unless it fitted on the
	// declaration's own line.
	text: string;
	// What a heading calls it: a function or variable name, `operator=`,
	// `~Scene`, an alias.
	name: string;
	line: number;
	// The enclosing namespace, kept even though namespace scopes are flattened
	// into the page's declaration list.
	namespace: string;
}

export interface CommentBlock {
	// One entry per comment line, with the `// ` removed; an empty entry is a
	// blank comment line, which separates paragraphs.
	lines: string[];
	line: number;
}

export type Item =
	| { kind: 'note'; comment: CommentBlock }
	| { kind: 'forward'; keyword: string; name: string; comment?: CommentBlock; line: number }
	| {
			kind: 'group';
			access: Access;
			declarations: Declaration[];
			comment?: CommentBlock;
	  }
	| TypeItem;

export interface TypeItem {
	kind: 'type';
	keyword: string;
	name: string;
	namespace: string;
	bases: string[];
	access: Access;
	comment?: CommentBlock;
	line: number;
	// The definition as written, for a nested type small enough to show whole.
	source: string;
	items: Item[];
}

export interface HeaderDocument {
	namespaces: string[];
	items: Item[];
}

interface Scope {
	kind: 'file' | 'namespace' | 'type' | 'enum';
	items: Item[];
	access: Access;
	type?: TypeItem;
	namespace?: string;
	startIndex: number;
}

const TYPE_HEAD =
	/^(?:template\s*<[^]*>\s*)?(class|struct|union|enum\s+class|enum\s+struct|enum)\s+([A-Za-z_]\w*)(?:\s+final)?\s*(?::(?!:)\s*([^]+))?$/;

class HeaderError extends Error {
	constructor(path: string, line: number, message: string) {
		super(`${path}:${line + 1}: ${message} (website/src/lib/cpp-header.ts reads engine headers line by line; see its opening comment)`);
	}
}

// Brace and parenthesis balance of one line of code, ignoring string and
// character literals and stopping at a line comment. Returns the code part
// of the line too, with any trailing comment removed.
function scan(line: string): { code: string; trailing?: string; parens: number; braces: number } {
	let parens = 0;
	let braces = 0;
	let quote: string | null = null;
	for (let index = 0; index < line.length; index++) {
		const character = line[index];
		if (quote) {
			if (character === '\\') {
				index++;
			} else if (character === quote) {
				quote = null;
			}
			continue;
		}
		if (character === '"' || character === "'") {
			// C++14/20 digit separators (e.g. 1'000, 0xFF'FF) sit between digits
			// and do not open a character literal.
			const isDigitSeparator =
				character === "'" &&
				index > 0 &&
				index + 1 < line.length &&
				/[0-9A-Fa-f]/.test(line[index - 1]) &&
				/[0-9A-Fa-f]/.test(line[index + 1]);
			if (!isDigitSeparator) {
				quote = character;
			}
		} else if (character === '/' && line[index + 1] === '/') {
			return {
				code: line.slice(0, index).trimEnd(),
				trailing: line.slice(index + 2).trim(),
				parens,
				braces,
			};
		} else if (character === '(') {
			parens++;
		} else if (character === ')') {
			parens--;
		} else if (character === '{') {
			braces++;
		} else if (character === '}') {
			braces--;
		}
	}
	return { code: line.trimEnd(), parens, braces };
}

function dedent(lines: string[]): string {
	const indents = lines
		.filter((line) => line.trim() !== '')
		.map((line) => line.match(/^[\t ]*/)![0].length);
	const common = Math.min(...indents);
	return lines.map((line) => line.slice(common)).join('\n');
}

// Replace string/character literals, [[...]] attributes, and <...> template
// arguments with spaces of matching length so callers can locate the declarator
// and parameter-list parentheses without matching text inside types or defaults.
function maskNonDeclarator(text: string): string {
	const chars = text.split('');
	let index = 0;
	while (index < text.length) {
		const ch = text[index];
		if (ch === '"' || ch === "'") {
			const quote = ch;
			const isDigitSep =
				quote === "'" &&
				index > 0 &&
				index + 1 < text.length &&
				/[0-9A-Fa-f]/.test(text[index - 1]) &&
				/[0-9A-Fa-f]/.test(text[index + 1]);
			if (!isDigitSep) {
				chars[index] = ' ';
				index++;
				while (index < text.length) {
					const inner = text[index];
					chars[index] = ' ';
					if (inner === '\\' && index + 1 < text.length) {
						index++;
						chars[index] = ' ';
						index++;
						continue;
					}
					index++;
					if (inner === quote) break;
				}
				continue;
			}
		}
		if (ch === '[' && text[index + 1] === '[') {
			let depth = 1;
			chars[index] = ' ';
			chars[index + 1] = ' ';
			index += 2;
			while (index < text.length && depth > 0) {
				if (text[index] === '[' && text[index + 1] === '[') {
					depth++;
					chars[index] = ' ';
					chars[index + 1] = ' ';
					index += 2;
				} else if (text[index] === ']' && text[index + 1] === ']') {
					depth--;
					chars[index] = ' ';
					chars[index + 1] = ' ';
					index += 2;
				} else {
					chars[index] = ' ';
					index++;
				}
			}
			continue;
		}
		if (ch === '<' && !/\boperator\s*$/.test(text.slice(0, index))) {
			const end = index + 1;
			// Only treat '<' as template brackets when balanced before ';', '{', or '='
			// outside nested parens/angles and not an obvious comparison operator.
			if (text[end] !== '=' && text[end] !== '<') {
				let depth = 1;
				let scan = end;
				let balanced = false;
				while (scan < text.length) {
					const sc = text[scan];
					if (sc === '<') depth++;
					else if (sc === '>') {
						depth--;
						if (depth === 0) {
							balanced = true;
							break;
						}
					} else if (sc === ';' || sc === '{') {
						break;
					}
					scan++;
				}
				if (balanced) {
					for (let k = index; k <= scan; k++) chars[k] = ' ';
					index = scan + 1;
					continue;
				}
			}
		}
		index++;
	}
	return chars.join('');
}

export function declarationName(text: string): string {
	const flat = text.replace(/\s+/g, ' ').trim();
	const alias = flat.match(/^using\s+([A-Za-z_]\w*)\s*=/);
	if (alias) {
		return alias[1];
	}
	const operator = flat.match(/\boperator\s*(\(\)|[^\s(]+)\s*\(/);
	if (operator) {
		return `operator${operator[1]}`;
	}
	// Skip a template parameter list, whose parentheses are not the call's.
	const body = flat.replace(/^template\s*<[^]*?>\s*/, '');
	// An initialiser can call a function too: in `int limit = default_limit()`
	// that call names the value, not the member being declared. Function
	// parameters come first, even when one has a default argument.
	const declaration = body.replace(/\s*(=[^]*|\{[^]*|;)$/, '');
	const masked = maskNonDeclarator(declaration);
	const call = masked.indexOf('(');
	const before = call < 0 ? declaration : declaration.slice(0, call);
	const name = before.match(/(~?[A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*$/);
	return name ? name[1] : flat;
}

// A declaration as a caller needs it: the signature, without an inline body or
// a constructor's initialiser list, which are implementation and name private
// members. `= default`, `= delete` and `= 0` stay, because they are contract.
export function declarationSignature(text: string): string {
	const masked = maskNonDeclarator(text);
	let open = masked.indexOf('(');
	if (open < 0) {
		return text;
	}
	// operator() spells its own parentheses before the parameter list.
	if (/operator\s*$/.test(text.slice(0, open)) && text.startsWith('()', open)) {
		open = masked.indexOf('(', open + 2);
	}
	let depth = 0;
	let close = -1;
	for (let index = open; index >= 0 && index < masked.length; index++) {
		if (masked[index] === '(') {
			depth++;
		} else if (masked[index] === ')' && --depth === 0) {
			close = index;
			break;
		}
	}
	if (close < 0) {
		return text;
	}
	const rest = text.slice(close + 1);
	const cut = rest.search(/(?<!:):(?!:)|\{/);
	return cut < 0 ? text : `${(text.slice(0, close + 1) + rest.slice(0, cut)).trimEnd()};`;
}

export function parseHeader(path: string, text: string): HeaderDocument {
	const lines = text.replace(/\r\n?/g, '\n').split('\n');
	const document: HeaderDocument = { namespaces: [], items: [] };
	const stack: Scope[] = [{ kind: 'file', items: document.items, access: 'public', startIndex: 0 }];

	let pending: CommentBlock | undefined;
	let group: Extract<Item, { kind: 'group' }> | undefined;

	const scope = () => stack[stack.length - 1];
	const namespaceName = () => stack.flatMap((entry) => entry.namespace ? [entry.namespace] : []).join('::');
	const endGroup = () => {
		group = undefined;
	};
	const flushNote = () => {
		if (pending) {
			scope().items.push({ kind: 'note', comment: pending });
			pending = undefined;
		}
		endGroup();
	};

	let index = 0;
	while (index < lines.length) {
		const trimmed = lines[index].trim();

		if (trimmed === '') {
			flushNote();
			index++;
			continue;
		}

		if (trimmed.startsWith('//')) {
			endGroup();
			const content = trimmed.slice(2).replace(/^ /, '');
			if (pending) {
				pending.lines.push(content);
			} else {
				pending = { lines: [content], line: index };
			}
			index++;
			continue;
		}

		if (trimmed.startsWith('#')) {
			flushNote();
			index++;
			continue;
		}

		if (trimmed === '}' || trimmed === '};') {
			flushNote();
			const closing = stack.pop();
			if (!closing || closing.kind === 'file') {
				throw new HeaderError(path, index, 'a closing brace with no scope open');
			}
			if (closing.type) {
				closing.type.source = dedent(lines.slice(closing.startIndex, index + 1));
			}
			index++;
			continue;
		}

		const access = trimmed.match(/^(public|protected|private)\s*:$/);
		if (access) {
			flushNote();
			scope().access = access[1] as Access;
			index++;
			continue;
		}

		if (scope().kind === 'enum') {
			const enumerator = scan(lines[index]).code.trim().replace(/,$/, '');
			const name = enumerator.split(/[\s=,]/)[0];
			const declaration = { text: enumerator, name, line: index, namespace: namespaceName() };
			if (pending || !group) {
				group = { kind: 'group', access: 'public', declarations: [], comment: pending };
				pending = undefined;
				scope().items.push(group);
			}
			group.declarations.push(declaration);
			index++;
			continue;
		}

		// A statement: read lines until it ends in a semicolon, ends in a body
		// that closed on its own line, or opens a body on the next line.
		const start = index;
		const statement: string[] = [];
		const trailing: string[] = [];
		let parens = 0;
		let braces = 0;
		let opensBody = false;
		for (;;) {
			if (index >= lines.length) {
				throw new HeaderError(path, start, 'a statement that never ends');
			}
			const scanned = scan(lines[index]);
			statement.push(scanned.code);
			if (scanned.trailing) {
				trailing.push(scanned.trailing);
			}
			parens += scanned.parens;
			braces += scanned.braces;
			index++;

			const code = statement.join('\n').trim();
			if (parens !== 0) {
				continue;
			}
			if (braces === 0 && (code.endsWith(';') || (code.endsWith('}') && code.includes('{')))) {
				// A constructor member initializer list can close with '}' on
				// the line immediately before the function body's '{'.
				if (!code.endsWith(';') && lines[index]?.trim() === '{') {
					opensBody = true;
					index++;
				}
				break;
			}
			if (braces > 0) {
				// A braced initialiser continued on the next line (with '=',
				// direct-list init, or constructor member initializer) is a
				// value, not a function/type body opening on the line.
				const opensScopeOrFunctionBody =
					/^(?:template\s*<[^]*>\s*)?(?:class|struct|union|enum|namespace)\b/.test(code) ||
					/\)\s*(?:const\s*)?(?:noexcept(?:\s*\([^)]*\))?\s*)?(?:override\s*|final\s*)*\{$/.test(code);
				if (/=\s*\{/.test(code) || !opensScopeOrFunctionBody) {
					continue;
				}
				throw new HeaderError(path, start, 'a body opened on the declaration line; engine headers put braces on their own line');
			}
			const next = lines[index]?.trim();
			if (next === '{') {
				opensBody = true;
				index++;
				break;
			}
		}

		const text = dedent(statement);
		const head = text.replace(/\s+/g, ' ').trim();
		let comment = pending;
		pending = undefined;
		if (trailing.length > 0) {
			// A trailing comment on a declaration line is part of what the
			// declaration says.
			comment = comment
				? { line: comment.line, lines: [...comment.lines, '', ...trailing] }
				: { line: start, lines: trailing };
		}

		const namespace = head.match(/^namespace\s+([\w:]+)$/);
		if (namespace && opensBody) {
			endGroup();
			// `detail` holds internals a header must expose and a user must not
			// touch (CONVENTIONS, Namespaces), so it is read and not published.
			if (namespace[1].split('::').includes('detail')) {
				stack.push({ kind: 'namespace', namespace: namespace[1], items: [], access: 'public', startIndex: start });
				continue;
			}
			if (comment) {
				scope().items.push({ kind: 'note', comment });
			}
			document.namespaces.push(namespace[1]);
			// A namespace adds no structure a reader needs: its contents are
			// listed as the file's.
			stack.push({ kind: 'namespace', namespace: namespace[1], items: scope().items, access: 'public', startIndex: start });
			continue;
		}

		// Standard-library specializations (e.g. std::hash<Handle<T>>) are not
		// Labrador types and must not pollute the reference index.
		if (opensBody && /^(?:template\s*<[^]*>\s*)?(?:class|struct)\s+std::/.test(head)) {
			endGroup();
			stack.push({ kind: 'namespace', namespace: 'std', items: [], access: 'public', startIndex: start });
			continue;
		}

		const type = head.replace(/;$/, '').match(TYPE_HEAD);
		if (type && opensBody) {
			endGroup();
			const keyword = type[1].replace(/\s+/g, ' ');
			const item: TypeItem = {
				kind: 'type',
				keyword,
				name: type[2],
				namespace: namespaceName(),
				bases: type[3] ? type[3].split(',').map((base) => base.trim()) : [],
				access: scope().access,
				comment,
				line: start,
				source: '',
				items: [],
			};
			scope().items.push(item);
			stack.push({
				kind: keyword.startsWith('enum') ? 'enum' : 'type',
				items: item.items,
				access: keyword === 'class' ? 'private' : 'public',
				type: item,
				startIndex: start,
			});
			continue;
		}
		if (type && !opensBody && head.endsWith(';') && !type[3]) {
			endGroup();
			scope().items.push({ kind: 'forward', keyword: type[1], name: type[2], comment, line: start });
			continue;
		}

		let declarationText = text;
		if (opensBody) {
			// A function defined in the header: the reader wants the signature,
			// not the body.
			let depth = 1;
			while (depth > 0) {
				if (index >= lines.length) {
					throw new HeaderError(path, start, 'a function body that never closes');
				}
				depth += scan(lines[index]).braces;
				index++;
			}
			declarationText = `${text};`;
		}

		const declaration: Declaration = {
			text: declarationText,
			name: declarationName(declarationText),
			line: start,
			namespace: namespaceName(),
		};
		if (comment || !group || group.access !== scope().access) {
			group = { kind: 'group', access: scope().access, declarations: [], comment };
			scope().items.push(group);
		}
		group.declarations.push(declaration);
	}

	if (stack.length !== 1) {
		throw new HeaderError(path, lines.length - 1, 'the file ends inside a scope');
	}
	if (pending) {
		document.items.push({ kind: 'note', comment: pending });
	}
	return document;
}
