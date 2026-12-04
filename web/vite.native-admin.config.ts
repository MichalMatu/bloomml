import path from "node:path"
import tailwindcss from "@tailwindcss/vite"
import react from "@vitejs/plugin-react"
import { defineConfig } from "vite"

// Isolated offline preview. No service endpoint or firmware deployment.
export default defineConfig({
  base: "./",
  // The research SPA public directory contains multi-megabyte 3D textures.
  publicDir: false,
  plugins: [react(), tailwindcss()],
  resolve: {
    alias: { "@": path.resolve(__dirname, "./src") },
  },
  build: {
    outDir: "dist-native-admin",
    rollupOptions: {
      input: path.resolve(__dirname, "native-admin.html"),
    },
  },
})
