import path from "node:path"
import tailwindcss from "@tailwindcss/vite"
import react from "@vitejs/plugin-react"
import { defineConfig, loadEnv } from "vite"
import { readonlyControllerPlugin } from "./dev/native-admin-readonly"

// Native admin build is unchanged; the optional bridge is dev-server only.
export default defineConfig(({ command, mode }) => {
  const target =
    command === "serve"
      ? loadEnv(mode, __dirname, "BLOOMML_").BLOOMML_CONTROLLER_URL
      : undefined
  return {
    base: "./",
    publicDir: false,
    plugins: [
      react(),
      tailwindcss(),
      ...(target ? [readonlyControllerPlugin(target)] : []),
    ],
    server: { host: "127.0.0.1" },
    resolve: { alias: { "@": path.resolve(__dirname, "./src") } },
    build: {
      outDir: "dist-native-admin",
      rollupOptions: { input: path.resolve(__dirname, "native-admin.html") },
    },
  }
})
