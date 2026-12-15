import {
  parseShellyAddress,
  SHELLY_CHANNEL_CAPACITY,
} from "@/domain/native-output-address"
import { useEffect, useState } from "react"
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
import { ProfileApply } from "@/components/native-admin/profile-apply"

import { AppDashboardShell, AppPage } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { LocalRfSocketControls } from "@/pages/native-sockets-page"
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

export function NativeAdminPreview() {
  const page = useNativeAdminPage(true)
  const editor = useIpoEditor(false)
  const configurationReady = editor.configurationGeneration !== null
  const observe = observesLocalStatus(page)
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
      localHttp
      theme={theme}
      onThemeChange={() =>
        setTheme(
          theme === "dark" ? "light" : theme === "light" ? "system" : "dark"
        )
      }
    >
      <div hidden={page !== "status"}>
        <NativeDashboard
          sections={sections}
          currentMeters={currentMeters}
          connected={connected}
          localHttp
          configurationReady={configurationReady}
          control={editor.profile.control}
          updateControl={editor.updateControl}
          processes={editor.profile.processes}
          changeProcess={editor.changeProcess}
        />
      </div>
      {page === "datalogger" && (
        <NativeDataloggerPage sections={sections} connected={connected} />
      )}
      {page === "network" && <NativeNetworkPage />}
      {page === "diagnostics" && (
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
      <div
        hidden={
          (!group && page !== "validation") ||
          (!configurationReady && page !== "processing")
        }
      >
        <IpoSetupContent
          editor={editor}
          showResearchLinks={false}
          section={page === "validation" ? "validation" : "devices"}
          nativeGroup={group}
          liveBle={page === "input"}
          controllerSections={connected ? sections : []}
          outputMeters={connected ? currentMeters : []}
          activeProfileEvidence={
            connected
              ? sections
                  .find((section) => section.title === "Controller")
                  ?.rows.find((row) => row.label === "Active profile")?.value
              : undefined
          }
          liveOverview={
            page === "processing" ? (
              <NativeProcessingStatus sections={sections} />
            ) : undefined
          }
        />
      </div>
      <div
        hidden={
          page !== "status" &&
          page !== "input" &&
          page !== "output" &&
          page !== "validation"
        }
      >
        <AppPage>
          {editor.configurationGeneration !== null ? (
            <ProfileApply
              profile={editor.profile}
              valid={editor.valid}
              showOutputs={page === "output"}
              configurationGeneration={editor.configurationGeneration}
              configurationSaved={editor.configurationSaved}
              reloadConfiguration={editor.reloadConfiguration}
            />
          ) : editor.configurationProblem ? (
            <>
              <p role="status">Saved configuration unavailable.</p>
              <Button variant="outline" onClick={editor.reloadConfiguration}>
                Retry
              </Button>
            </>
          ) : (
            <p role="status">Loading saved configuration…</p>
          )}
        </AppPage>
      </div>
    </AppDashboardShell>
  )
}
