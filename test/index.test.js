'use strict'

const assert = require('node:assert/strict')
const { test } = require('node:test')

const binding = require('../binding.js')
const {
  tokenize, tokenizePacked, toHtml, toAnsi, tokenizeAsync, tokenizePackedAsync, toHtmlAsync, toAnsiAsync,
  resolveLanguage, languages, kinds, Highlighter
} = require('..')

const SAMPLES = {
  plain: 'just some text\nwith <two> lines & more\n',
  generic: 'if x == 1 { return "a" } // note\n# other\n',
  blood: 'pub fn add(a: i64, b: i64) -> i64 {\n    a + b // sum\n}\n',
  rust: 'fn main() {\n    let s: &str = "hé"; /* block\n    comment */ println!("{}", s);\n}\n',
  swift: 'func greet(_ name: String) -> String {\n    return "Hi \\(name)" // 👋\n}\n',
  kotlin: 'fun main() {\n    val n: Int = 42\n    println("n=$n")\n}\n',
  javascript: 'const re = /a+/g\nexport function f (x) { return `v${x + 1}` } // 😀\n',
  python: 'def f(x):\n    """doc\n    string"""\n    return x * 2  # twice\n',
  shell: 'for f in *.txt; do\n  echo "$f" | wc -l # count\ndone\ncat <<EOF\nhi $USER\nEOF\n',
  json: '{\n  "a": [1, 2.5, true, null],\n  "b": "x\\n"\n}\n',
  c: '#include <stdio.h>\nint main(void) {\n  printf("%d\\n", 1); /* out */\n  return 0;\n}\n',
  sql: "SELECT id, name FROM users WHERE age > 21 AND name = 'x'; -- adults\n",
  config: 'name: demo\nlist:\n  - 1\n  - "two" # second\n',
  diff: '--- a/x\n+++ b/x\n@@ -1,2 +1,2 @@\n same\n-old\n+new\n'
}

function assertCovers (code, tokens) {
  let at = 0
  for (const token of tokens) {
    assert.equal(token.start, at)
    assert.ok(token.end > token.start)
    assert.ok(kinds.includes(token.kind))
    at = token.end
  }
  assert.equal(at, code.length)
}

function kindOf (code, tokens, text) {
  const token = tokens.find((t) => code.slice(t.start, t.end) === text)
  return token && token.kind
}

test('every language has a sample', () => {
  assert.deepEqual(languages.map((l) => l.name).sort(), Object.keys(SAMPLES).sort())
})

for (const [language, code] of Object.entries(SAMPLES)) {
  test(`${language}: tokens cover the whole input in order`, () => {
    assertCovers(code, tokenize(code, language))
    // CRLF line endings and a missing final newline are covered too.
    const crlf = code.replaceAll('\n', '\r\n').slice(0, -2)
    assertCovers(crlf, tokenize(crlf, language))
  })

  test(`${language}: HTML and ANSI output keep the text`, () => {
    const html = toHtml(code, language)
    const text = html.replace(/<span class="syn-[a-z]+">|<\/span>/g, '')
      .replaceAll('&lt;', '<').replaceAll('&gt;', '>').replaceAll('&quot;', '"')
      .replaceAll('&#39;', "'").replaceAll('&amp;', '&')
    assert.equal(text, code)
    // eslint-disable-next-line no-control-regex
    assert.equal(toAnsi(code, language).replace(/\u001b\[\d+m/g, ''), code)
  })
}

test('languages other than plain find something to highlight', () => {
  for (const [language, code] of Object.entries(SAMPLES)) {
    const found = new Set(tokenize(code, language).map((t) => t.kind))
    found.delete('plain')
    found.delete('space')
    assert.equal(found.size > 0, language !== 'plain', language)
  }
})

test('tokenize classifies JavaScript', () => {
  const code = SAMPLES.javascript
  const tokens = tokenize(code, 'js')
  assert.equal(kindOf(code, tokens, 'const'), 'keyword')
  assert.equal(kindOf(code, tokens, 'function'), 'keyword')
  assert.equal(kindOf(code, tokens, 'f'), 'function')
  assert.equal(kindOf(code, tokens, '// 😀'), 'comment')
  assert.equal(kindOf(code, tokens, '\n'), 'space')
  assert.deepEqual(tokenize('let a', 'typescript'), [
    { kind: 'keyword', start: 0, end: 3 },
    { kind: 'space', start: 3, end: 4 },
    { kind: 'variable', start: 4, end: 5 }
  ])
})

test('token offsets index the JavaScript string, not its UTF-8 bytes', () => {
  const code = 'x = "é😀" + 1'
  const tokens = tokenize(code, 'python')
  assertCovers(code, tokens)
  assert.equal(kindOf(code, tokens, '"é😀"'), 'string')
  assert.equal(kindOf(code, tokens, '1'), 'number')
})

test('tokenizePacked returns the same tokens as numbers', () => {
  const code = SAMPLES.rust
  const packed = tokenizePacked(code, 'rust')
  assert.ok(packed instanceof Uint32Array)
  const tokens = tokenize(code, 'rust')
  assert.equal(packed.length, tokens.length * 3)
  tokens.forEach((token, i) => {
    assert.deepEqual(
      { kind: kinds[packed[i * 3 + 2]], start: packed[i * 3], end: packed[i * 3 + 1] },
      token
    )
  })
})

test('a state that spans lines is carried within one call', () => {
  const code = 'a /* one\ntwo */ b'
  const tokens = tokenize(code, 'c')
  assert.equal(kindOf(code, tokens, '/* one'), 'comment')
  assert.equal(kindOf(code, tokens, 'two */'), 'comment')
})

test('toHtml escapes text and wraps tokens in spans', () => {
  assert.equal(
    toHtml('if (a < b && c > "d") {}', 'js'),
    '<span class="syn-keyword">if</span> <span class="syn-punctuation">(</span>' +
    '<span class="syn-variable">a</span> <span class="syn-operator">&lt;</span> ' +
    '<span class="syn-variable">b</span> <span class="syn-operator">&amp;&amp;</span> ' +
    '<span class="syn-variable">c</span> <span class="syn-operator">&gt;</span> ' +
    '<span class="syn-string">&quot;d&quot;</span><span class="syn-punctuation">)</span> ' +
    '<span class="syn-punctuation">{}</span>'
  )
  assert.equal(toHtml("<script>alert('x')</script> & more", 'plain'), '&lt;script&gt;alert(&#39;x&#39;)&lt;/script&gt; &amp; more')
  assert.equal(toHtml('', 'js'), '')
})

test('toHtml takes a class prefix', () => {
  assert.equal(toHtml('let', 'js', { classPrefix: 'hl_' }), '<span class="hl_keyword">let</span>')
  assert.equal(toHtml('let', 'js', { classPrefix: '' }), '<span class="keyword">let</span>')
  assert.throws(() => toHtml('let', 'js', { classPrefix: '"><script>' }), TypeError)
  assert.throws(() => toHtml('let', 'js', { classPrefix: 1 }), TypeError)
  assert.throws(() => toHtml('let', 'js', 'syn'), TypeError)
})

test('toAnsi colours tokens and closes every colour on its line', () => {
  assert.equal(toAnsi('let a = 1', 'js'), '\u001b[35mlet\u001b[39m a = \u001b[33m1\u001b[39m')
  for (const line of toAnsi(SAMPLES.python, 'python').split('\n')) {
    // eslint-disable-next-line no-control-regex
    const codes = line.match(/\u001b\[\d+m/g) ?? []
    assert.equal(codes.length % 2, 0)
    if (codes.length > 0) assert.equal(codes.at(-1), '\u001b[39m')
  }
})

test('language names and aliases resolve, whatever their case', () => {
  assert.equal(kinds.length, 17)
  for (const { name, aliases } of languages) {
    assert.equal(resolveLanguage(name), name)
    for (const alias of aliases) assert.equal(resolveLanguage(alias), name, alias)
  }
  assert.equal(resolveLanguage(' TypeScript '), 'javascript')
  assert.equal(resolveLanguage('cobol'), undefined)
})

test('the language table matches the lexer', () => {
  for (const { name, aliases } of languages) {
    if (name === 'plain') continue
    // `config` is this package's name for the YAML and TOML lexer.
    if (name !== 'config') assert.equal(binding.language(name), name)
    for (const alias of aliases) assert.equal(binding.language(alias), name, alias)
  }
})

test('an unknown language throws a TypeError', () => {
  assert.throws(() => tokenize('x', 'cobol'), { name: 'TypeError', message: "unknown language 'cobol'" })
  assert.throws(() => toHtml('x', 'cobol'), TypeError)
  assert.throws(() => toAnsi('x', ''), TypeError)
  assert.throws(() => new Highlighter('cobol'), TypeError)
  assert.throws(() => tokenize('x'), TypeError)
  assert.throws(() => tokenize('x', 1), TypeError)
})

test('code must be a string', () => {
  assert.throws(() => tokenize(1, 'js'), TypeError)
  assert.throws(() => toHtml(Buffer.from('x'), 'js'), TypeError)
  assert.throws(() => toAnsi(undefined, 'js'), TypeError)
  assert.throws(() => new Highlighter('js').toHtml(null), TypeError)
})

test('Highlighter carries state between calls', () => {
  const highlighter = new Highlighter('ts')
  assert.equal(highlighter.language, 'javascript')
  assert.equal(highlighter.toHtml('let a /* one\n'), '<span class="syn-keyword">let</span> <span class="syn-variable">a</span> <span class="syn-comment">/* one</span>\n')
  assert.equal(highlighter.toHtml('two */ b\n'), '<span class="syn-comment">two */</span> <span class="syn-variable">b</span>\n')
  assert.deepEqual(highlighter.tokenize('c'), [{ kind: 'variable', start: 0, end: 1 }])

  highlighter.toAnsi('/* open\n')
  assert.equal(highlighter.tokenize('x')[0].kind, 'comment')
  highlighter.reset()
  assert.equal(highlighter.tokenize('x')[0].kind, 'variable')
})

test('Highlighter output joins up to the one-shot output', () => {
  for (const [language, code] of Object.entries(SAMPLES)) {
    const highlighter = new Highlighter(language)
    const lines = code.split(/(?<=\n)/)
    assert.equal(lines.map((line) => highlighter.toHtml(line)).join(''), toHtml(code, language), language)
    highlighter.reset()
    assert.equal(lines.map((line) => highlighter.toAnsi(line)).join(''), toAnsi(code, language), language)
  }
})

test('many highlighters can be alive at once', () => {
  const all = []
  for (let i = 0; i < 70000; i++) all.push(new Highlighter('js'))
  all[0].toHtml('/* open\n')
  assert.equal(all[0].tokenize('x')[0].kind, 'comment')
  assert.equal(all[69999].tokenize('x')[0].kind, 'variable')
})

test('large input', () => {
  const code = SAMPLES.javascript.repeat(20000)
  const packed = tokenizePacked(code, 'js')
  assert.equal(packed[packed.length - 2], code.length)
  assert.ok(toHtml(code, 'js').length > code.length)
})

test('the asynchronous functions give the same results as the synchronous ones', async () => {
  for (const [language, code] of Object.entries(SAMPLES)) {
    assert.deepEqual(await tokenizeAsync(code, language), tokenize(code, language), language)
    assert.deepEqual(await tokenizePackedAsync(code, language), tokenizePacked(code, language), language)
    assert.equal(await toHtmlAsync(code, language), toHtml(code, language), language)
    assert.equal(await toHtmlAsync(code, language, { classPrefix: 'x-' }), toHtml(code, language, { classPrefix: 'x-' }), language)
    assert.equal(await toAnsiAsync(code, language), toAnsi(code, language), language)
  }
})

test('asynchronous calls return before the work is done and can overlap', async () => {
  const sources = Array.from({ length: 32 }, (_, i) => `const value${i} = "text ${i}" // note\n`.repeat(200))
  let ticks = 0
  const pending = Promise.all(sources.map((code) => toHtmlAsync(code, 'js')))
  setImmediate(() => ticks++)
  const results = await pending
  assert.equal(ticks, 1)
  results.forEach((html, i) => assert.equal(html, toHtml(sources[i], 'js')))
})

test('the asynchronous functions reject bad arguments', async () => {
  await assert.rejects(tokenizeAsync(1, 'js'), { name: 'TypeError', message: 'code must be a string' })
  await assert.rejects(tokenizePackedAsync('x', 'cobol'), { name: 'TypeError', message: "unknown language 'cobol'" })
  await assert.rejects(toHtmlAsync('x', 'js', { classPrefix: '"' }), TypeError)
  await assert.rejects(toAnsiAsync('x'), TypeError)
})
