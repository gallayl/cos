#!/usr/bin/env node
/**
 * Stage 0 smoke harness: loads the built Berry WASM module and runs a trivial
 * Berry snippet. Exits non-zero on failure.
 *
 * Usage: node tools/berry-wasm/smoke.mjs [path-to-berry.js]
 */
import path from 'node:path'
import { pathToFileURL } from 'node:url'

const modulePath = path.resolve(process.argv[2] ?? 'build/berry-wasm/berry.js')
const mod = await import(pathToFileURL(modulePath).href)
const factory = mod.default ?? mod
const berry = typeof factory === 'function' ? await factory() : factory

if (typeof berry.ccall !== 'function') {
  console.error('FAIL: ccall export not found (Emscripten runtime)')
  process.exit(2)
}

// Trivial parity smoke: arithmetic + print + function call.
const code = [
  'def add(a,b) return a+b end',
  'var x = add(20, 22)',
  'print("SMOKE_RESULT=" .. str(x))',
  'if x != 42 raise("assert", "bad result") end',
].join('\n')

const rc = berry.ccall('berry_eval', 'number', ['string'], [code])
if (rc !== 0) {
  console.error(`FAIL: berry_eval returned ${rc}`)
  process.exit(1)
}
console.log('PASS: berry_eval returned 0')
