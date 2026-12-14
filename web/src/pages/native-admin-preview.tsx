import {
  parseShellyAddress,
  SHELLY_CHANNEL_CAPACITY,
} from "@/domain/native-output-address"
import { useEffect, useRef, useState } from "react"
import { isIpoGroup } from "@/config/ipo-sections"
import { navigateNativeAdmin, useNativeAdminPage } from "@/lib/routing"
import type { DashboardPage } from "@/components/app-chrome"
import {
  NativeDashboard,
  NativeDiagnostics,
  NativeProcessingStatus,
  NativeSafetyPage,
} from "@/components/native-admin/dashboard"
import { LocalSocketsOverview } from "@/components/native-admin/local-sockets-overview"

import {
  AppDashboardShell,
  AppPage,
  AppPageHeader,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import {
  LocalRfSocketControls,
  NativeSocketsPage,
} from "@/pages/native-sockets-page"
import { NativeNetworkPage } from "@/pages/native-network-page"
import { NativeDataloggerPage } from "@/pages/native-datalogger-page"
import { useTheme } from "@/components/theme-provider"
import { IpoSetupContent } from "@/pages/ipo-setup-page"
import { useIpoEditor } from "@/hooks/use-ipo-editor"
import { projectNativeStatus } from "@/domain/native-status-view"
import { readLocalObservation } from "@/domain/native-local-status"
import {
  expireShellyMeters,
  unavailableShellyMeters,
} from "@/domain/native-shelly-meters"
import type { StatusSection } from "@/domain/native-status-view"
import { Input } from "@/components/ui/input"
import { nativeSession, validNativePassword } from "@/domain/native-session"

function observesLocalStatus(page: DashboardPage) {
  return (
    page === "status" ||
    page === "datalogger" ||
    isIpoGroup(page) ||
    page === "validation" ||
    page === "safety" ||
    page === "diagnostics"
  )
}

function NativeAdminPanel({
  onLogout,
  onSessionExpired,
}: {
  onLogout?: () => void
  onSessionExpired?: () => void
}) {
  const localHttp = window.location.protocol === "http:"
  const page = useNativeAdminPage(localHttp)
  const editor = useIpoEditor(false)
  const observe = localHttp && observesLocalStatus(page)
  const { theme, setTheme } = useTheme()
  const [sections, setSections] = useState<StatusSection[]>(() =>
    projectNativeStatus(null)
  )
  const [connected, setConnected] = useState(false)
  const [meters, setMeters] = useState<StatusSection[]>([])
  const requestedMeters = [
    ...new Set(
      editor.profile.devices
        .filter(
          (d) =>
            d.driver === "shelly.switch_meter" &&
            d.enabled &&
            parseShellyAddress(d.locator)
        )
        .map((d) => d.locator)
    ),
  ]
    .slice(0, SHELLY_CHANNEL_CAPACITY)
    .sort()
    .join(",")
  useEffect(() => {
    if (!observe) return
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function refresh() {
      try {
        await readLocalObservation(
          controller.signal,
          (rows) => {
            setSections(rows ?? projectNativeStatus(null))
            setConnected(rows !== null)
          },
          (rows) => {
            if (rows === null) setMeters(unavailableShellyMeters)
            else setMeters(rows)
          },
          requestedMeters
        )
      } finally {
        if (!controller.signal.aborted) timer = setTimeout(refresh, 2000)
      }
    }
    void refresh()
    return () => {
      controller.abort()
      clearTimeout(timer)
      setConnected(false)
      setSections(projectNativeStatus(null))
      setMeters(unavailableShellyMeters)
    }
  }, [observe, requestedMeters])
  // One timer for the next expiry, independent of HTTP polling. Keep valid
  // readings visible until their real freshness window ends.
  useEffect(() => {
    const next = Math.min(
      ...meters.map((meter) => meter.meterValidUntil ?? Infinity)
    )
    if (!Number.isFinite(next)) return
    const timer = setTimeout(
      () => setMeters((previous) => expireShellyMeters(previous)),
      Math.max(1, Math.ceil(next - performance.now()))
    )
    return () => clearTimeout(timer)
  }, [meters])
  const currentMeters = connected
    ? expireShellyMeters(meters)
    : unavailableShellyMeters(meters)
  const group = isIpoGroup(page) ? page : undefined
  return (
    <AppDashboardShell
      page={page}
      onNavigate={navigateNativeAdmin}
      localHttp={localHttp}
      theme={theme}
      onThemeChange={() =>
        setTheme(
          theme === "dark" ? "light" : theme === "light" ? "system" : "dark"
        )
      }
      onLogout={onLogout}
    >
      <div hidden={page !== "status"}>
        <NativeDashboard
          sections={sections}
          currentMeters={currentMeters}
          connected={connected}
          localHttp={localHttp}
          control={editor.profile.control}
          updateControl={editor.updateControl}
          processes={editor.profile.processes}
          changeProcess={editor.changeProcess}
        />
      </div>
      {!localHttp && (
        <div hidden={page !== "output"}>
          <NativeSocketsPage onSessionExpired={onSessionExpired} />
        </div>
      )}
      {localHttp && page === "datalogger" && (
        <NativeDataloggerPage sections={sections} connected={connected} />
      )}
      {localHttp && page === "network" && <NativeNetworkPage />}
      {localHttp && page === "diagnostics" && (
        <NativeDiagnostics
          sections={sections}
          connected={connected}
          serviceDetails={
            <LocalSocketsOverview
              sections={sections}
              currentMeters={currentMeters}
              connected={connected}
            >
              <LocalRfSocketControls connected={connected} />
            </LocalSocketsOverview>
          }
        />
      )}
      {page === "safety" && (
        <NativeSafetyPage sections={sections} connected={connected} />
      )}
      <div hidden={!group && page !== "validation"}>
        <IpoSetupContent
          editor={editor}
          showResearchLinks={false}
          section={page === "validation" ? "validation" : "devices"}
          nativeGroup={group}
          liveBle={localHttp && page === "input"}
          controllerSections={localHttp && connected ? sections : []}
          outputMeters={localHttp && connected ? currentMeters : []}
          activeProfileEvidence={
            localHttp && connected
              ? sections
                  .find((section) => section.title === "Controller")
                  ?.rows.find((row) => row.label === "Active profile")?.value
              : undefined
          }
          liveOverview={
            localHttp && page === "processing" ? (
              <NativeProcessingStatus sections={sections} />
            ) : undefined
          }
        />
      </div>
    </AppDashboardShell>
  )
}

// Local HTTP opens directly; historical HTTPS preview remains separate.
export function NativeAdminPreview() {
  const [authenticated, setAuthenticated] = useState(false)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const inFlight = useRef(false)

  async function login(password: string) {
    if (inFlight.current) return
    if (!validNativePassword(password)) {
      setMessage("Enter a password of 16–64 UTF-8 bytes.")
      return
    }
    inFlight.current = true
    setBusy(true)
    setMessage("")
    try {
      await nativeSession("login", password)
      setAuthenticated(true)
    } catch {
      setMessage("Login failed or controller unavailable.")
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  async function logout() {
    if (inFlight.current) return
    inFlight.current = true
    setAuthenticated(false)
    setBusy(true)
    setMessage("")
    try {
      await nativeSession("logout")
    } catch {
      setMessage("Local panel closed. Server logout could not be confirmed.")
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  if (window.location.protocol !== "https:") return <NativeAdminPanel />
  if (authenticated)
    return (
      <NativeAdminPanel
        onLogout={() => void logout()}
        onSessionExpired={() => {
          setAuthenticated(false)
          setMessage("Session expired. Log in again.")
        }}
      />
    )
  return (
    <AppPage>
      <AppPageHeader title="BloomML" />
      <Card>
        <CardHeader>
          <CardTitle>Log in</CardTitle>
        </CardHeader>
        <CardContent>
          <form
            onSubmit={(event) => {
              event.preventDefault()
              const form = event.currentTarget
              const password = String(new FormData(form).get("password") ?? "")
              form.reset()
              void login(password)
            }}
          >
            <Input
              name="password"
              type="password"
              autoComplete="current-password"
              aria-label="Controller password"
              required
              disabled={busy}
            />
            <Button type="submit" disabled={busy}>
              {busy ? "Working…" : "Log in"}
            </Button>
          </form>
          {message && <p role="status">{message}</p>}
        </CardContent>
      </Card>
    </AppPage>
  )
}
