import type { CosDirEntry } from '../ide/files/cos-files'
import { describeCosError } from '../ide/files/cos-files'
import { berryPathFor, parentPath } from '../ide/files/paths'
import { resolveImportPath } from '../ide/import-resolution'
import { collectRelativeImportSpecifiers } from '../ide/import-specifiers'

export type ListDirectory = (directory: string) => Promise<CosDirEntry[]>
export type ReadTextFile = (path: string) => Promise<string>
export type RegisterTypeScriptFile = (path: string, source: string) => void
export type CompileTypeScript = (
  source: string,
  entrypoint: boolean,
) => { ok: true; code: string } | { ok: false; diagnostics: readonly unknown[] }
export type WriteTextFile = (path: string, content: string) => Promise<void>

export type BerryDependencyWorkflowDeps = {
  listEntries: ListDirectory
  readText: ReadTextFile
  registerFile: RegisterTypeScriptFile
}

export type BerryCompileWriteDeps = {
  readText: ReadTextFile
  compileTsToBerry: CompileTypeScript
  writeText: WriteTextFile
  refreshDirectory: (directory: string) => void
}

const nameOf = (path: string): string => path.slice(path.lastIndexOf('/') + 1)

/**
 * Finds local TypeScript imports whose compiled .be output is missing or older than the source.
 * Traverses relative imports recursively and registers visited sources in the workspace.
 */
export const findOutdatedBerryDependencies = async (
  documentPath: string,
  source: string,
  deps: BerryDependencyWorkflowDeps,
): Promise<string[]> => {
  const outdated = new Set<string>()
  const visited = new Set<string>()
  const dirCache = new Map<string, CosDirEntry[]>()

  const entriesFor = async (dir: string): Promise<CosDirEntry[]> => {
    const cached = dirCache.get(dir)
    if (cached) {
      return cached
    }
    const entries = await deps.listEntries(dir)
    dirCache.set(dir, entries)
    return entries
  }

  const visit = async (tsPath: string, tsSource: string): Promise<void> => {
    const dir = parentPath(tsPath)
    if (!dir) return
    for (const specifier of collectRelativeImportSpecifiers(tsSource)) {
      const depTs = resolveImportPath(dir, specifier)
      if (!depTs || visited.has(depTs)) continue
      visited.add(depTs)
      const depDir = parentPath(depTs)
      const depBe = berryPathFor(depTs)
      if (!depDir || !depBe) continue
      const depDirEntries = await entriesFor(depDir)
      const tsName = nameOf(depTs)
      const beName = nameOf(depBe)
      const tsEntry = depDirEntries.find((e) => e.name === tsName && !e.is_dir)
      const beEntry = depDirEntries.find((e) => e.name === beName && !e.is_dir)
      let depSource: string
      try {
        depSource = await deps.readText(depTs)
      } catch {
        continue
      }
      deps.registerFile(depTs, depSource)
      if (!beEntry || !tsEntry || beEntry.mtime < tsEntry.mtime) {
        outdated.add(depTs)
      }
      await visit(depTs, depSource)
    }
  }

  await visit(documentPath, source)
  return [...outdated].sort()
}

/** Compiles a device TypeScript file to Berry and writes the sibling .be file. Returns an error message or null. */
export const compileAndWriteBerryFile = async (tsPath: string, deps: BerryCompileWriteDeps): Promise<string | null> => {
  const bePath = berryPathFor(tsPath)
  if (!bePath) return 'Not a TypeScript file'
  let source: string
  try {
    source = await deps.readText(tsPath)
  } catch (error) {
    return `${tsPath}: ${describeCosError(error)}`
  }
  const compiled = deps.compileTsToBerry(source, false)
  if (!compiled.ok) {
    return `${tsPath}: compile failed (${compiled.diagnostics.length} issue(s))`
  }
  try {
    await deps.writeText(bePath, compiled.code)
    const parent = parentPath(bePath)
    if (parent) {
      deps.refreshDirectory(parent)
    }
    return null
  } catch (error) {
    return `${bePath}: ${describeCosError(error)}`
  }
}
