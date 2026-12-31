/** What a token is. `space` is whitespace, including line endings. */
export type TokenKind =
  | 'plain'
  | 'space'
  | 'keyword'
  | 'string'
  | 'comment'
  | 'number'
  | 'type'
  | 'function'
  | 'property'
  | 'parameter'
  | 'variable'
  | 'constant'
  | 'operator'
  | 'punctuation'
  | 'addition'
  | 'deletion'
  | 'info'

export interface Token {
  kind: TokenKind
  /** Index of the first UTF-16 code unit, as for `String.prototype.slice`. */
  start: number
  /** Index after the last UTF-16 code unit. */
  end: number
}

export interface Language {
  /** The canonical name. */
  name: string
  /** Other names that select the same language. */
  aliases: readonly string[]
}

export interface HtmlOptions {
  /**
   * Prefix of the class of every `<span>`, which is the prefix followed by
   * the token kind. Letters, digits, `-` and `_` only.
   * @default 'syn-'
   */
  classPrefix?: string
}

/** The supported languages. */
export declare const languages: readonly Language[]

/** The token kinds, indexed by the numbers used in packed tokens. */
export declare const kinds: readonly TokenKind[]

/**
 * The canonical name of the language a name selects, or `undefined` when the
 * name is unknown. Case and surrounding whitespace are ignored.
 */
export declare function resolveLanguage(language: string): string | undefined

/**
 * Splits code into tokens. The tokens are in order and cover the whole
 * string: each starts where the previous one ends.
 * @throws {TypeError} when the language is unknown.
 */
export declare function tokenize(code: string, language: string): Token[]

/**
 * Like `tokenize`, without creating an object per token: three numbers per
 * token, `start`, `end`, and an index into `kinds`.
 */
export declare function tokenizePacked(code: string, language: string): Uint32Array

/**
 * Renders code as HTML: the text is escaped, and every token other than
 * `plain` and `space` is wrapped in `<span class="…">`. No `<pre>` or
 * `<code>` is added.
 */
export declare function toHtml(code: string, language: string, options?: HtmlOptions): string

/** Renders code with ANSI colours for a terminal. */
export declare function toAnsi(code: string, language: string): string

/** Like `tokenize`, on a thread of the libuv pool. Bad arguments reject the promise. */
export declare function tokenizeAsync(code: string, language: string): Promise<Token[]>

/** Like `tokenizePacked`, on a thread of the libuv pool. Bad arguments reject the promise. */
export declare function tokenizePackedAsync(code: string, language: string): Promise<Uint32Array>

/** Like `toHtml`, on a thread of the libuv pool. Bad arguments reject the promise. */
export declare function toHtmlAsync(code: string, language: string, options?: HtmlOptions): Promise<string>

/** Like `toAnsi`, on a thread of the libuv pool. Bad arguments reject the promise. */
export declare function toAnsiAsync(code: string, language: string): Promise<string>

/**
 * Highlights code that arrives a few lines at a time, remembering between
 * calls what a line ending leaves open, such as a block comment. Every
 * call must be given whole lines.
 */
export declare class Highlighter {
  /** @throws {TypeError} when the language is unknown. */
  constructor(language: string)
  /** The canonical name of the language. */
  readonly language: string
  /** Token offsets are relative to the start of `lines`. */
  tokenize(lines: string): Token[]
  tokenizePacked(lines: string): Uint32Array
  toHtml(lines: string, options?: HtmlOptions): string
  toAnsi(lines: string): string
  /** Forgets the carried state, to start another text. */
  reset(): void
}

declare const _default: {
  tokenize: typeof tokenize
  tokenizePacked: typeof tokenizePacked
  toHtml: typeof toHtml
  toAnsi: typeof toAnsi
  tokenizeAsync: typeof tokenizeAsync
  tokenizePackedAsync: typeof tokenizePackedAsync
  toHtmlAsync: typeof toHtmlAsync
  toAnsiAsync: typeof toAnsiAsync
  resolveLanguage: typeof resolveLanguage
  languages: typeof languages
  kinds: typeof kinds
  Highlighter: typeof Highlighter
}
export default _default
