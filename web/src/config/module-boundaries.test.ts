import path from "node:path"
import { fileURLToPath } from "node:url"
import ts from "typescript"
import { describe, expect, it } from "vitest"

const webRoot = path.resolve(
  path.dirname(fileURLToPath(import.meta.url)),
  "../.."
)
const srcRoot = path.join(webRoot, "src")

function sourcePath(file: string): string {
  return path.relative(srcRoot, file).split(path.sep).join("/")
}

function readLocalGraph(): Map<string, Set<string>> {
  const config = ts.readConfigFile(
    path.join(webRoot, "tsconfig.json"),
    ts.sys.readFile
  )
  if (config.error) throw new Error("Cannot read TypeScript configuration")
  const parsed = ts.parseJsonConfigFileContent(config.config, ts.sys, webRoot)
  if (parsed.errors.length) throw new Error("Invalid TypeScript configuration")

  const files = ts.sys.readDirectory(
    srcRoot,
    [".ts", ".tsx"],
    ["**/node_modules/**", "**/*.test.ts", "**/*.test.tsx"]
  )
  const graph = new Map<string, Set<string>>()
  const cache = ts.createModuleResolutionCache(
    webRoot,
    (name) => name,
    parsed.options
  )

  for (const file of files) {
    const source = ts.createSourceFile(
      file,
      ts.sys.readFile(file)!,
      ts.ScriptTarget.Latest,
      true
    )
    const edges = new Set<string>()
    function add(specifier: string) {
      // Only source-local TypeScript dependencies; CSS, external packages and JSON are outside this graph.
      const resolved = ts.resolveModuleName(
        specifier,
        file,
        parsed.options,
        ts.sys,
        cache
      ).resolvedModule
      if (!resolved) return
      const relative = sourcePath(resolved.resolvedFileName)
      if (
        !relative.startsWith("../") &&
        /\.tsx?$/.test(relative) &&
        !relative.endsWith(".d.ts")
      ) {
        edges.add(relative)
      }
    }
    function visit(node: ts.Node) {
      if (ts.isImportDeclaration(node) || ts.isExportDeclaration(node)) {
        const spec = node.moduleSpecifier
        if (spec && ts.isStringLiteral(spec)) add(spec.text)
      }
      if (
        ts.isCallExpression(node) &&
        node.expression.kind === ts.SyntaxKind.ImportKeyword
      ) {
        const spec = node.arguments[0]
        if (spec && ts.isStringLiteral(spec)) add(spec.text)
      }
      ts.forEachChild(node, visit)
    }
    visit(source)
    graph.set(sourcePath(file), edges)
  }
  return graph
}

function layerViolations(graph: Map<string, Set<string>>): string[] {
  const violations: string[] = []
  for (const [file, edges] of graph) {
    for (const target of edges) {
      if (
        (file.startsWith("domain/") &&
          /^(pages|components|hooks)\//.test(target)) ||
        (file.startsWith("hooks/") && /^(pages|components)\//.test(target)) ||
        (file.startsWith("components/") && target.startsWith("pages/"))
      ) {
        violations.push(file + " -> " + target)
      }
    }
  }
  return violations.sort()
}

function findCycles(graph: Map<string, Set<string>>): string[] {
  const active = new Set<string>()
  const visited = new Set<string>()
  const stack: string[] = []
  const cycles: string[] = []
  function visit(file: string) {
    if (active.has(file)) {
      cycles.push([...stack.slice(stack.indexOf(file)), file].join(" -> "))
      return
    }
    if (visited.has(file) || !graph.has(file)) return
    active.add(file)
    stack.push(file)
    for (const target of graph.get(file) ?? []) visit(target)
    stack.pop()
    active.delete(file)
    visited.add(file)
  }
  for (const file of graph.keys()) visit(file)
  return cycles
}

describe("frontend module boundaries", () => {
  const graph = readLocalGraph()

  it("automatically includes the extracted native admin, network and IPO modules", () => {
    for (const prefix of [
      "components/native-admin/",
      "components/native-network/",
      "components/ipo-editor/",
      "hooks/",
    ]) {
      expect(
        [...graph.keys()].some((file) => file.startsWith(prefix)),
        prefix
      ).toBe(true)
    }
    expect(graph.has("domain/ipo-draft-graph.ts")).toBe(true)
    expect(graph.get("pages/ipo-setup-page.tsx")).toContain(
      "hooks/use-ipo-editor.ts"
    )
    expect(graph.get("pages/ipo-setup-page.tsx")).not.toContain(
      "domain/ipo-draft-graph.ts"
    )
    expect(graph.get("hooks/use-ipo-editor.ts")).toContain(
      "domain/ipo-draft-graph.ts"
    )
    expect(graph.get("hooks/use-ipo-editor.ts")).toContain(
      "hooks/use-ipo-draft.ts"
    )
    expect(graph.get("hooks/use-ipo-draft.ts")).toContain(
      "domain/native-saved-configuration.ts"
    )
  })

  it("keeps the domain independent of UI and hooks; hooks independent of UI; components independent of pages", () => {
    expect(layerViolations(graph)).toEqual([])
  })

  it("has no cycles in source-local static or literal dynamic imports", () => {
    expect(findCycles(graph)).toEqual([])
  })

  it("rejects reverse dependencies across the new hook boundary", () => {
    const bad = new Map([
      ["domain/model.ts", new Set(["hooks/use-model.ts"])],
      [
        "hooks/use-model.ts",
        new Set(["pages/editor.tsx", "components/view.tsx"]),
      ],
    ])
    expect(layerViolations(bad)).toEqual([
      "domain/model.ts -> hooks/use-model.ts",
      "hooks/use-model.ts -> components/view.tsx",
      "hooks/use-model.ts -> pages/editor.tsx",
    ])
  })

  it("detects prohibited reverse dependencies and cycles in a synthetic graph", () => {
    const bad = new Map([
      ["domain/model.ts", new Set(["components/view.tsx"])],
      ["components/view.tsx", new Set(["pages/editor.tsx"])],
      ["pages/editor.tsx", new Set(["domain/model.ts"])],
    ])
    expect(layerViolations(bad)).toEqual([
      "components/view.tsx -> pages/editor.tsx",
      "domain/model.ts -> components/view.tsx",
    ])
    expect(findCycles(bad)).toEqual([
      "domain/model.ts -> components/view.tsx -> pages/editor.tsx -> domain/model.ts",
    ])
  })
})
