import path from "node:path"
import { execFileSync } from "node:child_process"
import { createHash } from "node:crypto"
import { readFileSync } from "node:fs"
import tailwindcss from "@tailwindcss/vite"
import react from "@vitejs/plugin-react"
import { defineConfig, loadEnv } from "vite"
import { readonlyControllerPlugin } from "./dev/native-admin-readonly"

// Include current tracked and non-ignored frontend inputs, not generated bundles.
function sourceFingerprint() {
  const files = execFileSync(
    "git",
    ["ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", "."],
    { cwd: __dirname, encoding: "utf8" }
  )
    .split("\0")
    .filter(Boolean)
  const hash = createHash("sha256")
  for (const name of [...new Set(files)].sort()) {
    const digest = createHash("sha256")
      .update(readFileSync(path.join(__dirname, name)))
      .digest("hex")
    hash.update(name + "\0" + digest + "\n")
  }
  return hash.digest("hex")
}

// The optional bridge remains dev-server only.
export default defineConfig(({ command, mode }) => {
  const env = command === "serve" ? loadEnv(mode, __dirname, "BLOOMML_") : {}
  const target = env.BLOOMML_CONTROLLER_URL
  const ownerControl = env.BLOOMML_OWNER_CONTROL === "1"
  return {
    base: "./",
    publicDir: false,
    plugins: [
      react(),
      tailwindcss(),
      {
        name: "bloomml-native-admin-source",
        transformIndexHtml() {
          return [
            {
              tag: "meta",
              attrs: {
                name: "bloomml-frontend-source",
                content: sourceFingerprint(),
              },
              injectTo: "head",
            },
          ]
        },
      },
      ...(target ? [readonlyControllerPlugin(target, ownerControl)] : []),
    ],
    server: { host: "127.0.0.1" },
    resolve: { alias: { "@": path.resolve(__dirname, "./src") } },
    build: {
      outDir: "dist-native-admin",
      rollupOptions: { input: path.resolve(__dirname, "native-admin.html") },
    },
  }
})
