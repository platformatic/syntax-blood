'use strict'

const binding = require('./binding.js')

// Canonical language names, the name the lexer is started with, and the
// other names that select the language. Names are matched case-insensitively
// and surrounding whitespace is ignored.
const LANGUAGES = [
  { name: 'plain', start: 'plain', aliases: ['text', 'txt', 'plaintext'] },
  { name: 'generic', start: 'generic', aliases: [] },
  { name: 'blood', start: 'blood', aliases: [] },
  { name: 'rust', start: 'rust', aliases: ['rs'] },
  { name: 'swift', start: 'swift', aliases: [] },
  { name: 'kotlin', start: 'kotlin', aliases: ['kt', 'kts'] },
  {
    name: 'javascript',
    start: 'javascript',
    aliases: ['typescript', 'js', 'ts', 'jsx', 'tsx', 'mjs', 'cjs', 'mts', 'cts']
  },
  { name: 'python', start: 'python', aliases: ['py', 'py3', 'python3'] },
  { name: 'shell', start: 'shell', aliases: ['sh', 'bash', 'zsh', 'ksh', 'fish', 'console'] },
  { name: 'json', start: 'json', aliases: ['jsonc', 'json5'] },
  {
    name: 'c',
    start: 'c',
    aliases: ['h', 'm', 'cc', 'mm', 'cpp', 'cxx', 'c++', 'hpp', 'hxx', 'objc', 'obj-c', 'objectivec', 'objective-c']
  },
  {
    name: 'sql',
    start: 'sql',
    aliases: ['tsql', 'mysql', 'plsql', 'sqlite', 'sqlite3', 'postgres', 'postgresql']
  },
  { name: 'config', start: 'yaml', aliases: ['yaml', 'yml', 'toml'] },
  { name: 'diff', start: 'diff', aliases: ['patch', 'udiff'] }
]

const STARTS = new Map()
for (const { name, start, aliases } of LANGUAGES) {
  STARTS.set(name, start)
  for (const alias of aliases) STARTS.set(alias, start)
}

const languages = Object.freeze(
  LANGUAGES.map(({ name, aliases }) => Object.freeze({ name, aliases: Object.freeze([...aliases]) }))
)

const kinds = Object.freeze(binding.tones())

function textOf (name, value) {
  if (typeof value !== 'string') throw new TypeError(`${name} must be a string`)
  return value
}

function objectOf (options) {
  if (options === undefined) return {}
  if (options === null || typeof options !== 'object') {
    throw new TypeError('options must be an object')
  }
  return options
}

// The name to start the lexer with.
function startOf (language) {
  textOf('language', language)
  const start = STARTS.get(language.trim().toLowerCase())
  if (start === undefined) throw new TypeError(`unknown language '${language}'`)
  return start
}

function classPrefixOf (options) {
  const { classPrefix } = objectOf(options)
  if (classPrefix === undefined) return 'syn-'
  // The prefix is written into an attribute as is.
  if (typeof classPrefix !== 'string' || !/^[A-Za-z0-9_-]*$/.test(classPrefix)) {
    throw new TypeError('classPrefix must be a string of letters, digits, "-" and "_"')
  }
  return classPrefix
}

function resolveLanguage (language) {
  textOf('language', language)
  const start = STARTS.get(language.trim().toLowerCase())
  if (start === undefined) return undefined
  return LANGUAGES.find((entry) => entry.start === start).name
}

// Tokens arrive as little-endian u32 triples: start, end, kind.
function packedOf (buffer) {
  if (buffer.byteOffset % 4 === 0 && isLittleEndian) {
    return new Uint32Array(buffer.buffer, buffer.byteOffset, buffer.length / 4)
  }
  const out = new Uint32Array(buffer.length / 4)
  for (let i = 0; i < out.length; i++) out[i] = buffer.readUInt32LE(i * 4)
  return out
}

const isLittleEndian = new Uint8Array(new Uint32Array([1]).buffer)[0] === 1

function tokensOf (buffer) {
  const packed = packedOf(buffer)
  const out = new Array(packed.length / 3)
  for (let i = 0, j = 0; i < packed.length; i += 3, j++) {
    out[j] = { kind: kinds[packed[i + 2]], start: packed[i], end: packed[i + 1] }
  }
  return out
}

// Finishes a native call, synchronous or not.
function settle (result, finish) {
  return result instanceof Promise ? result.then(finish) : finish(result)
}

function tokensWith (native, finish, code, language) {
  textOf('code', code)
  return settle(native(code, startOf(language)), finish)
}

function htmlWith (native, code, language, options) {
  textOf('code', code)
  const start = startOf(language)
  return native(code, start, classPrefixOf(options))
}

function ansiWith (native, code, language) {
  textOf('code', code)
  return native(code, startOf(language))
}

const tokenize = (code, language) => tokensWith(binding.tokens, tokensOf, code, language)
const tokenizePacked = (code, language) => tokensWith(binding.tokens, packedOf, code, language)
const toHtml = (code, language, options) => htmlWith(binding.html, code, language, options)
const toAnsi = (code, language) => ansiWith(binding.ansi, code, language)

// The asynchronous forms reject where the synchronous ones throw.
const tokenizeAsync = async (code, language) => tokensWith(binding.tokens_async, tokensOf, code, language)
const tokenizePackedAsync = async (code, language) => tokensWith(binding.tokens_async, packedOf, code, language)
const toHtmlAsync = async (code, language, options) => htmlWith(binding.html_async, code, language, options)
const toAnsiAsync = async (code, language) => ansiWith(binding.ansi_async, code, language)

class Highlighter {
  #native
  #language

  constructor (language) {
    const start = startOf(language)
    this.#language = resolveLanguage(language)
    this.#native = new binding.Highlighter(start)
  }

  get language () {
    return this.#language
  }

  tokenize (lines) {
    return tokensOf(this.#native.tokens(textOf('lines', lines)))
  }

  tokenizePacked (lines) {
    return packedOf(this.#native.tokens(textOf('lines', lines)))
  }

  toHtml (lines, options) {
    textOf('lines', lines)
    return this.#native.html(lines, classPrefixOf(options))
  }

  toAnsi (lines) {
    return this.#native.ansi(textOf('lines', lines))
  }

  reset () {
    this.#native.reset()
  }
}

module.exports = {
  tokenize,
  tokenizePacked,
  toHtml,
  toAnsi,
  tokenizeAsync,
  tokenizePackedAsync,
  toHtmlAsync,
  toAnsiAsync,
  resolveLanguage,
  languages,
  kinds,
  Highlighter
}
module.exports.default = module.exports
