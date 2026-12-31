# syntax-blood

Syntax highlighting for Node.js: tokens, HTML and ANSI output. It wraps [`syntax`](https://github.com/anomalyco/blood/tree/dev/pkg/syntax), the highlighting lexer of the [Blood](https://github.com/anomalyco/blood) language, as a native addon built with [napi-blood](https://github.com/platformatic/napi-blood).

- Twelve language lexers, including JavaScript and TypeScript, Python, Rust, C, shell, SQL, JSON and YAML, plus a generic mode for unknown code and plain text.
- Tokens with offsets that index the JavaScript string.
- HTML with escaped text and one `<span>` per token; you bring the CSS.
- ANSI colours for a terminal.
- A `Highlighter` class for text that arrives a few lines at a time.

> **Status:** experimental. Blood is pre-alpha.

## Install

```sh
npm install syntax-blood
```

Prebuilt binaries are provided for Linux x64 (glibc) and macOS arm64. On other platforms, [build from source](#build-from-source).

## Usage

```js
const { tokenize, toHtml, toAnsi } = require('syntax-blood')

tokenize('let a', 'js')
// [
//   { kind: 'keyword', start: 0, end: 3 },
//   { kind: 'space', start: 3, end: 4 },
//   { kind: 'variable', start: 4, end: 5 }
// ]

toHtml('if (a < b) {}', 'js')
// '<span class="syn-keyword">if</span> <span class="syn-punctuation">(</span>…'

process.stdout.write(toAnsi('SELECT 1 -- one\n', 'sql'))
```

ES modules work too: `import { toHtml } from 'syntax-blood'`.

## Languages

| Name | Also selected by |
| --- | --- |
| `plain` | `text`, `txt`, `plaintext` |
| `generic` | |
| `blood` | |
| `rust` | `rs` |
| `swift` | |
| `kotlin` | `kt`, `kts` |
| `javascript` | `typescript`, `js`, `ts`, `jsx`, `tsx`, `mjs`, `cjs`, `mts`, `cts` |
| `python` | `py`, `py3`, `python3` |
| `shell` | `sh`, `bash`, `zsh`, `ksh`, `fish`, `console` |
| `json` | `jsonc`, `json5` |
| `c` | `h`, `m`, `cc`, `mm`, `cpp`, `cxx`, `c++`, `hpp`, `hxx`, `objc`, `obj-c`, `objectivec`, `objective-c` |
| `sql` | `tsql`, `mysql`, `plsql`, `sqlite`, `sqlite3`, `postgres`, `postgresql` |
| `config` | `yaml`, `yml`, `toml` |
| `diff` | `patch`, `udiff` |

Names are matched without regard to case, and surrounding whitespace is ignored. An unknown name throws a `TypeError`; nothing falls back to `plain` silently.

- `plain` gives `plain` and `space` tokens only.
- `generic` is for code in an unknown language: common keywords, quoted strings, numbers, and both `//` and `#` comments.
- JavaScript and TypeScript share one lexer, as do C, C++ and Objective-C, the SQL dialects, and YAML and TOML.

## API

### `tokenize(code, language)`

Returns an array of `{ kind, start, end }`. The tokens are in order and cover the whole string: each starts where the previous one ends, so `code.slice(token.start, token.end)` gives every piece of the text exactly once. `start` and `end` count UTF-16 code units, like every JavaScript string index.

`kind` is one of `plain`, `space`, `keyword`, `string`, `comment`, `number`, `type`, `function`, `property`, `parameter`, `variable`, `constant`, `operator`, `punctuation`, `addition`, `deletion`, `info`. The last three come from the `diff` lexer. Line endings are `space` tokens, so no other token spans two lines: a block comment of three lines is three `comment` tokens.

### `tokenizePacked(code, language)`

The same tokens as a `Uint32Array` with three numbers per token: `start`, `end`, and an index into the exported `kinds` array. This skips creating an object per token.

### `toHtml(code, language, [options])`

Returns the code as an HTML fragment. `&`, `<`, `>`, `"` and `'` are escaped. Every token other than `plain` and `space` is wrapped in `<span class="syn-KIND">`. No `<pre>` or `<code>` element is added, and no stylesheet is included.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `classPrefix` | `string` of letters, digits, `-`, `_` | `'syn-'` | Prefix of the class names. |

```css
.syn-keyword { color: #a626a4 }
.syn-string  { color: #50a14f }
.syn-comment { color: #a0a1a7; font-style: italic }
```

### `toAnsi(code, language)`

Returns the code with ANSI colour escape sequences. The palette is fixed and uses the eight basic colours and bright black, so it follows the terminal's theme:

| Colour | Kinds |
| --- | --- |
| magenta | `keyword` |
| green | `string`, `addition` |
| bright black | `comment` |
| yellow | `number`, `constant` |
| cyan | `type`, `info` |
| blue | `function` |
| red | `deletion` |
| default | everything else |

Every colour is switched off before the end of its line. Escape sequences already present in the code are passed through unchanged.

### `tokenizeAsync`, `tokenizePackedAsync`, `toHtmlAsync`, `toAnsiAsync`

These take the same arguments as `tokenize`, `tokenizePacked`, `toHtml` and `toAnsi`, and return a `Promise` for the same result. The code is highlighted on a thread of the libuv pool, so the event loop keeps running.

```js
const { toHtmlAsync } = require('syntax-blood')

const html = await toHtmlAsync(source, 'rust')
```

Bad arguments reject the promise. The pool has four threads by default; set `UV_THREADPOOL_SIZE` before Node.js starts to change it. A `Highlighter` is synchronous only.

### `new Highlighter(language)`

Highlights text that arrives in pieces, such as a log being followed or an editor buffer rendered line by line. It remembers between calls what a line ending leaves open: a block comment, a multi-line string, a template literal, a shell heredoc.

- `tokenize(lines)`, `tokenizePacked(lines)`, `toHtml(lines, [options])`, `toAnsi(lines)` work like the functions above and update the state. Token offsets are relative to the start of `lines`.
- `reset()` forgets the state, to start another text.
- `language` is the canonical language name.

Every call must be given whole lines. A call whose text stops in the middle of a line is lexed as if the line ended there.

```js
const { Highlighter } = require('syntax-blood')

const highlighter = new Highlighter('ts')
highlighter.toHtml('let a /* one\n')
// '<span class="syn-keyword">let</span> <span class="syn-variable">a</span> <span class="syn-comment">/* one</span>\n'
highlighter.toHtml('two */ b\n')
// '<span class="syn-comment">two */</span> <span class="syn-variable">b</span>\n'
```

Joining the results for consecutive lines gives exactly what the one-shot function returns for the whole text.

### `languages`, `kinds`, `resolveLanguage(name)`

`languages` is the table above as an array of `{ name, aliases }`. `kinds` lists the token kinds in the order used by `tokenizePacked`. `resolveLanguage(name)` returns the canonical name a name selects, or `undefined`.

## Limits

- These are lexers, not parsers. Classification is by local context: an identifier is a `function` because a `(` follows it, not because it was declared as one. Expect less detail than a grammar-based highlighter gives.
- Only the languages in the table. There is no HTML, CSS, Markdown, Go, Java, C#, Ruby or PHP lexer, and no way to add a language from JavaScript.
- No language detection: you name the language.
- No themes. HTML output needs your CSS, and the ANSI palette cannot be changed.
- The whole input and output of a call cross the JavaScript boundary as copies.
- There are no prebuilt binaries for Windows, Linux arm64, musl or Intel Macs.

## Build from source

You need Node.js 22.13 or later, a C compiler, and the Blood toolchain:

```sh
curl -fsSLO https://github.com/anomalyco/blood/raw/HEAD/tools/install/install.sh && sh install.sh --version 0.0.26
export PATH="$HOME/.blood/bin:$PATH"

npm install
blood pkg fetch
npm run build
npm test
```

`blood pkg fetch` downloads the `syntax` package pinned in `package.lock`. `npm run build` compiles `src/lib.blood` to `syntax-blood.<platform>.node` and generates `binding.js`, the loader that `index.js` wraps.

## Benchmark

`npm run bench` highlights this package's `index.js`, repeated eight times, with syntax-blood and [highlight.js](https://highlightjs.org). highlight.js recognises more constructs per language, so treat the result as an indication, not a like-for-like comparison.

## How it works

- `src/lib.blood` runs the lexer line by line, joins the result into tokens that cover the text, and renders HTML and ANSI. It exports five functions and one class with napi-blood's derives, three of the functions also in an asynchronous form. `syntax` is pure Blood with no capabilities and no C code.
- Tokens cross to JavaScript as one buffer of numbers, with offsets already converted from UTF-8 bytes to UTF-16 code units.
- `src/napi_generated.blood` is the Node-API registration, generated by `napi-blood build`. It is committed; do not edit it.
- `napi/` is the napi-blood runtime, vendored by `napi-blood new`.
- `index.js` validates arguments, resolves language names, and decodes tokens.

## Releasing

See [RELEASING.md](RELEASING.md).

## License

MIT
