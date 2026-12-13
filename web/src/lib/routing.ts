import { useSyncExternalStore } from "react"
import type { DashboardPage } from "@/components/app-chrome"

function subscribe(onStoreChange: () => void): () => void {
  window.addEventListener("popstate", onStoreChange)
  return () => window.removeEventListener("popstate", onStoreChange)
}

function getPathname(): string {
  return window.location.pathname
}

const base = import.meta.env.BASE_URL.replace(/\/$/, "")

/** Client-side navigation for the static SPA (no router library). */
export function navigate(to: string): void {
  const full = base + to
  if (window.location.pathname === full) return
  window.history.pushState({}, "", full)
  window.dispatchEvent(new PopStateEvent("popstate"))
}

export function usePathname(): string {
  return useSyncExternalStore(
    subscribe,
    () => getPathname().replace(base, "") || "/",
    () => "/"
  )
}

export const ROUTES = {
  configurator: "/",
  legacyV5: "/lab/v5",
  profileV1: "/lab/profile-v1",
  chamber3d: "/chamber-3d",
} as const

// The native bundle is served at / on ESP32 and /native-admin.html in Vite.
// Use a fragment so a reload always requests the same supported HTTP asset.
const nativePages = {
  status: true,
  datalogger: true,
  input: true,
  output: true,
  processing: true,
  safety: true,
  network: true,
  diagnostics: true,
  validation: true,
} satisfies Record<DashboardPage, true>

export function nativeAdminPage(
  hash: string,
  localHttp: boolean
): DashboardPage {
  const page = hash.slice(1)
  if (
    !hash.startsWith("#") ||
    !Object.prototype.hasOwnProperty.call(nativePages, page)
  )
    return "status"
  if (
    !localHttp &&
    (page === "network" || page === "diagnostics" || page === "datalogger")
  )
    return "status"
  return page as DashboardPage
}

function subscribeNativePage(onStoreChange: () => void): () => void {
  const unsubscribe = subscribe(onStoreChange)
  window.addEventListener("hashchange", onStoreChange)
  return () => {
    unsubscribe()
    window.removeEventListener("hashchange", onStoreChange)
  }
}

export function navigateNativeAdmin(page: DashboardPage): void {
  const hash = "#" + page
  if (window.location.hash === hash) return
  window.history.pushState({}, "", hash)
  window.dispatchEvent(new PopStateEvent("popstate"))
}

export function useNativeAdminPage(localHttp: boolean): DashboardPage {
  return useSyncExternalStore(
    subscribeNativePage,
    () => nativeAdminPage(window.location.hash, localHttp),
    () => "status"
  )
}
