'use strict'

// Highlights this package's own index.js with syntax-blood and highlight.js.
// Run with `npm run bench` after `npm run build`.

const { readFileSync } = require('node:fs')
const { join } = require('node:path')

const hljs = require('highlight.js/lib/core')
hljs.registerLanguage('javascript', require('highlight.js/lib/languages/javascript'))

const { toHtml, tokenize, tokenizePacked } = require('..')

const source = readFileSync(join(__dirname, '..', 'index.js'), 'utf8').repeat(8)

const contenders = {
  'syntax-blood toHtml': () => toHtml(source, 'javascript'),
  'syntax-blood tokenize': () => tokenize(source, 'javascript'),
  'syntax-blood tokenizePacked': () => tokenizePacked(source, 'javascript'),
  'highlight.js highlight': () => hljs.highlight(source, { language: 'javascript' }).value
}

function measure (fn) {
  for (let i = 0; i < 50; i++) fn()
  const iterations = 300
  const start = process.hrtime.bigint()
  for (let i = 0; i < iterations; i++) fn()
  const seconds = Number(process.hrtime.bigint() - start) / 1e9
  return iterations / seconds
}

console.log(`input: ${Buffer.byteLength(source)} bytes`)
for (const [name, fn] of Object.entries(contenders)) {
  console.log(`${name.padEnd(28)} ${measure(fn).toFixed(0).padStart(7)} runs/s`)
}
