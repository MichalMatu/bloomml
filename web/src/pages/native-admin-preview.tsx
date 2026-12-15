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
import { useProfileApply } from "@/hooks/use-profile-apply"

import {
  AppDashboardShell,
  AppPage,
  AppPageHeader,
  AppPageLoading,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { NativeNetworkPage } from "@/pages/native-network-page"
import { NativeDataloggerPage } from "@/pages/native-datalogger-page"
import { useTheme } from "@/components/theme-provider"
import { NativeInputCards } from "@/components/native-admin/input-cards"
import { NativeOutputCards } from "@/components/native-admin/output-cards"
import { IpoValidationTab } from "@/components/ipo-editor/validation-tab"
import { projectOnboardReadings } from "@/domain/native-onboard-readings"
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
  const operation = useProfileApply({
    profile: editor.profile,
    dirty: editor.dirty,
    showOutputs: page === "output",
    configurationGeneration: editor.configurationGeneration,
    configurationSaved: editor.configurationSaved,
  })
  const observe = observesLocalStatus(page)
  const { theme, setTheme } = useTheme()
  const [sections, setSections] = useState<StatusSection[]>(() =>
    projectNativeStatus(null)
  )
  const [connected, setConnected] = useState(false)
  const [onboard, setOnboard] = useState(() => projectOnboardReadings(null))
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
          requestedMeters,
          (evidence) => setOnboard(projectOnboardReadings(evidence))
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
      setOnboard(projectOnboardReadings(null))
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
  const configurationPage =
    page === "status" ||
    page === "input" ||
    page === "output" ||
    page === "validation"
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
      {page === "status" && (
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
      )}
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
            />
          }
        />
      )}
      {page === "safety" && (
        <NativeSafetyPage sections={sections} connected={connected} />
      )}
      {page === "processing" && (
        <AppPage width="wide">
          <AppPageHeader title="Processing" />
          <NativeProcessingStatus sections={sections} />
        </AppPage>
      )}
      {configurationReady && page === "input" && (
        <AppPage width="wide">
          <AppPageHeader title="Input" />
          <NativeInputCards
            profile={editor.profile}
            onboard={onboard}
            add={editor.addBleSensor}
            addBoard={editor.addOnboardSensor}
            assignBoard={editor.changeBoardAssignment}
            save={editor.saveSensorSettings}
            remove={editor.removeDevice}
            assign={editor.changeSensorAssignment}
          />
        </AppPage>
      )}
      {configurationReady && page === "output" && (
        <AppPage width="wide">
          <AppPageHeader title="Output" />
          <NativeOutputCards
            profile={editor.profile}
            meters={connected ? currentMeters : []}
            controllerSections={connected ? sections : []}
            owner={
              connected &&
              !editor.dirty &&
              operation.reply?.active.neutral_ram &&
              operation.reply.active.stored_generation ===
                editor.configurationGeneration
                ? operation.reply.owner
                : undefined
            }
            busy={operation.busy}
            command={operation.command}
            save={editor.saveOutputSettings}
            remove={editor.removeDevice}
          />
        </AppPage>
      )}
      {configurationReady && page === "validation" && (
        <AppPage width="wide">
          <AppPageHeader title="Settings" />
          <IpoValidationTab
            profile={editor.profile}
            valid={editor.valid}
            errors={editor.errors}
            warnings={editor.warnings}
            firmwareReadiness={editor.firmwareReadiness}
            changeProfileId={editor.changeProfileId}
            importErrors={editor.importErrors}
            inputFile={editor.inputFile}
            downloadDraft={editor.downloadDraft}
            importFile={editor.importFile}
            resetProfile={editor.resetProfile}
            navbar
          />
        </AppPage>
      )}
      {configurationPage && (
        <AppPage>
          {editor.configurationGeneration !== null ? (
            <ProfileApply
              valid={editor.valid}
              dirty={editor.dirty}
              operation={operation}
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
            <AppPageLoading inline>Loading configuration…</AppPageLoading>
          )}
        </AppPage>
      )}
    </AppDashboardShell>
  )
}
