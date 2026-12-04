import { StrictMode } from "react"
import { createRoot } from "react-dom/client"

import { NativeAdminPreview } from "@/pages/native-admin-preview"
import { ThemeProvider } from "@/components/theme-provider"
import "./index.css"

createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <ThemeProvider>
      <NativeAdminPreview />
    </ThemeProvider>
  </StrictMode>,
)
