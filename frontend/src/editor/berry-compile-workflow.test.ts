import { describe, expect, it, vi } from 'vitest'

import { compileAndWriteBerryFile, findOutdatedBerryDependencies } from './berry-compile-workflow'

describe('findOutdatedBerryDependencies', () => {
  it('returns missing or older compiled berry dependencies recursively', async () => {
    const files: Record<string, string> = {
      '/app/main.ts': "import { dep } from './dep'\nexport const x = dep\n",
      '/app/dep.ts': "import { leaf } from './leaf'\nexport const dep = leaf\n",
      '/app/leaf.ts': 'export const leaf = 1\n',
    }
    const dirs: Record<string, Array<{ name: string; is_dir: boolean; mtime: number; size: number; ctime: number }>> = {
      '/app': [
        { name: 'main.ts', is_dir: false, mtime: 10, size: 0, ctime: 0 },
        { name: 'dep.ts', is_dir: false, mtime: 20, size: 0, ctime: 0 },
        { name: 'dep.be', is_dir: false, mtime: 10, size: 0, ctime: 0 },
        { name: 'leaf.ts', is_dir: false, mtime: 5, size: 0, ctime: 0 },
        { name: 'leaf.be', is_dir: false, mtime: 5, size: 0, ctime: 0 },
      ],
    }
    const registerFile = vi.fn()

    const outdated = await findOutdatedBerryDependencies('/app/main.ts', files['/app/main.ts'], {
      listEntries: async (directory) => dirs[directory] ?? [],
      readText: async (path) => {
        const text = files[path]
        if (text === undefined) throw new Error(`missing ${path}`)
        return text
      },
      registerFile,
    })

    expect(outdated).toEqual(['/app/dep.ts'])
    expect(registerFile).toHaveBeenCalledWith('/app/dep.ts', files['/app/dep.ts'])
    expect(registerFile).toHaveBeenCalledWith('/app/leaf.ts', files['/app/leaf.ts'])
  })

  it('reports dependency when compiled berry output is missing', async () => {
    const outdated = await findOutdatedBerryDependencies('/app/main.ts', "import './dep'\n", {
      listEntries: async () => [{ name: 'dep.ts', is_dir: false, mtime: 1, size: 0, ctime: 0 }],
      readText: async () => 'export const dep = 1\n',
      registerFile: vi.fn(),
    })

    expect(outdated).toEqual(['/app/dep.ts'])
  })

  it('skips unreadable dependencies without failing the scan', async () => {
    const outdated = await findOutdatedBerryDependencies('/app/main.ts', "import './dep'\n", {
      listEntries: async () => [{ name: 'dep.ts', is_dir: false, mtime: 1, size: 0, ctime: 0 }],
      readText: async () => {
        throw new Error('boom')
      },
      registerFile: vi.fn(),
    })

    expect(outdated).toEqual([])
  })
})

describe('compileAndWriteBerryFile', () => {
  it('writes compiled berry output and refreshes parent directory', async () => {
    const writeText = vi.fn(async () => undefined)
    const refreshDirectory = vi.fn()

    const result = await compileAndWriteBerryFile('/app/main.ts', {
      readText: async () => 'export const x = 1\n',
      compileTsToBerry: () => ({ ok: true, code: 'x = 1\n' }),
      writeText,
      refreshDirectory,
    })

    expect(result).toBeNull()
    expect(writeText).toHaveBeenCalledWith('/app/main.be', 'x = 1\n')
    expect(refreshDirectory).toHaveBeenCalledWith('/app')
  })

  it('returns a descriptive error when compile fails', async () => {
    const result = await compileAndWriteBerryFile('/app/main.ts', {
      readText: async () => 'bad',
      compileTsToBerry: () => ({ ok: false, diagnostics: [{}, {}] }),
      writeText: vi.fn(async () => undefined),
      refreshDirectory: vi.fn(),
    })

    expect(result).toBe('/app/main.ts: compile failed (2 issue(s))')
  })

  it('rejects non-typescript paths', async () => {
    const result = await compileAndWriteBerryFile('/app/main.js', {
      readText: async () => '',
      compileTsToBerry: () => ({ ok: true, code: '' }),
      writeText: vi.fn(async () => undefined),
      refreshDirectory: vi.fn(),
    })

    expect(result).toBe('Not a TypeScript file')
  })

  it('returns ts-path-prefixed error when reading source fails', async () => {
    const writeText = vi.fn(async () => undefined)
    const refreshDirectory = vi.fn()

    const result = await compileAndWriteBerryFile('/app/main.ts', {
      readText: async () => {
        throw new Error('boom')
      },
      compileTsToBerry: () => ({ ok: true, code: 'x = 1\n' }),
      writeText,
      refreshDirectory,
    })

    expect(result).toBe('/app/main.ts: boom')
    expect(writeText).not.toHaveBeenCalled()
    expect(refreshDirectory).not.toHaveBeenCalled()
  })

  it('returns be-path-prefixed error when writing output fails', async () => {
    const refreshDirectory = vi.fn()

    const result = await compileAndWriteBerryFile('/app/main.ts', {
      readText: async () => 'export const x = 1\n',
      compileTsToBerry: () => ({ ok: true, code: 'x = 1\n' }),
      writeText: async () => {
        throw new Error('disk full')
      },
      refreshDirectory,
    })

    expect(result).toBe('/app/main.be: disk full')
    expect(refreshDirectory).not.toHaveBeenCalled()
  })
})
