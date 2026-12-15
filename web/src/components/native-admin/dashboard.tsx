import { Activity, Clock, ShieldCheck } from "lucide-react"
import { NativeClimateTargets } from "./climate-targets"
import type { DraftControl } from "@/domain/ipo-control-draft"
import type { Process } from "@/domain/ipo-profile"
import { useEffect, useState } from "react"
import type { ReactNode } from "react"
import { readNativeRelease, releaseSection } from "@/domain/native-release"
import type { NativeRelease } from "@/domain/native-release"
import {
  AppPage,
  AppPageHeader,
  AppStyled,
  AppStack,
} from "@/components/app-chrome"
import {
  dashboardSummary,
  engineComparisonRows,
  engineOutputStatus,
  liveOutputSections,
} from "@/domain/native-overview"
import { Badge } from "@/components/ui/badge"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import { projectDeviceSections } from "@/domain/native-status-view"
import type { StatusSection } from "@/domain/native-status-view"
import { NativeStatusCards } from "./status-cards"

function DashboardOverview({
  sections,
  meters,
  localHttp,
  configurationReady,
  connected,
  control,
  updateControl,
  processes,
  changeProcess,
}: {
  control: DraftControl
  updateControl: (patch: Partial<DraftControl>) => void | Promise<boolean>
  processes: readonly Process[]
  changeProcess: (id: string, patch: Partial<Process>) => void
  sections: StatusSection[]
  meters: StatusSection[]
  localHttp: boolean
  configurationReady: boolean
  connected: boolean
}) {
  const values = dashboardSummary(sections, connected)
  if (!localHttp)
    return (
      <>
        <NativeStatusCards
          sections={sections.filter((s) => s.kind !== "output")}
        />
        <NativeStatusCards sections={projectDeviceSections(sections, meters)} />
      </>
    )
  return (
    <>
      {configurationReady && (
        <NativeClimateTargets
          values={values}
          control={control}
          updateControl={updateControl}
          processes={processes}
          changeProcess={changeProcess}
        />
      )}
      <AppStyled layout="gridGap3MdGridCols2">
        <Card size="sm">
          <CardHeader>
            <CardTitle>
              <AppStyled layout="flexItemsCenterGap2">
                <Clock size={16} />
                Clock
              </AppStyled>
            </CardTitle>
          </CardHeader>
          <CardContent>
            <AppStyled as="p" layout="textSmFontSemibold">
              {values.clock}
            </AppStyled>
          </CardContent>
        </Card>
        <Card size="sm">
          <CardHeader>
            <CardTitle>
              <AppStyled layout="flexItemsCenterGap2">
                <Activity size={16} />
                Processing
              </AppStyled>
            </CardTitle>
          </CardHeader>
          <CardContent>
            <AppStack gap="sm">
              <AppStyled as="p" layout="textSmFontSemibold">
                {values.decision}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                ML Shadow · {values.shadow}
              </AppStyled>
              {values.temperatureReason !== "Unavailable" && (
                <AppStyled as="p" layout="textXsTextMutedForeground">
                  {values.temperatureReason}
                </AppStyled>
              )}
              {values.activeProfile !== "Unavailable" && (
                <AppStyled as="p" layout="textXsTextMutedForeground">
                  Profile · {values.activeProfile}
                </AppStyled>
              )}
            </AppStack>
          </CardContent>
        </Card>
        <Card size="sm">
          <CardHeader>
            <CardTitle>
              <AppStyled layout="flexItemsCenterGap2">
                <ShieldCheck size={16} />
                Safety
              </AppStyled>
            </CardTitle>
          </CardHeader>
          <CardContent>
            <AppStyled as="p" layout="textSmFontSemibold">
              {engineOutputStatus(values.safety)}
            </AppStyled>
          </CardContent>
        </Card>
      </AppStyled>
      {connected && (
        <AppStyled layout="gridGap3MdGridCols2">
          <NativeStatusCards
            sections={liveOutputSections(sections, meters, true).filter(
              (s) => s.title !== "Outputs"
            )}
          />
        </AppStyled>
      )}
    </>
  )
}

function NativeReleaseCard() {
  const [release, setRelease] = useState<NativeRelease | null>(null)
  useEffect(() => {
    const controller = new AbortController()
    void readNativeRelease(controller.signal).then(
      (value) => {
        if (!controller.signal.aborted) setRelease(value)
      },
      () => {
        if (!controller.signal.aborted) setRelease(null)
      }
    )
    return () => controller.abort()
  }, [])
  const local =
    document.querySelector<HTMLMetaElement>(
      'meta[name="bloomml-frontend-source"]'
    )?.content ?? null
  return <NativeStatusCards sections={[releaseSection(local, release)]} />
}

export function NativeDiagnostics({
  sections,
  connected,
  serviceDetails,
}: {
  sections: StatusSection[]
  connected: boolean
  serviceDetails?: ReactNode
}) {
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Diagnostics"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        }
      />
      <NativeStatusCards
        sections={sections.filter((section) => section.title === "Controller")}
      />
      {connected ? (
        <NativeReleaseCard />
      ) : (
        <NativeStatusCards
          sections={[
            releaseSection(
              document.querySelector<HTMLMetaElement>(
                'meta[name="bloomml-frontend-source"]'
              )?.content ?? null,
              null
            ),
          ]}
        />
      )}
      {serviceDetails && (
        <Card size="sm">
          <CardContent>
            <details>
              <AppStyled as="summary" layout="cursorPointerTextSmFontMedium">
                Output diagnostics
              </AppStyled>
              <AppStack>{serviceDetails}</AppStack>
            </details>
          </CardContent>
        </Card>
      )}
    </AppPage>
  )
}

export function NativeDashboard({
  sections,
  currentMeters,
  connected,
  localHttp,
  configurationReady,
  control,
  updateControl,
  processes,
  changeProcess,
}: {
  control: DraftControl
  updateControl: (patch: Partial<DraftControl>) => void | Promise<boolean>
  processes: readonly Process[]
  changeProcess: (id: string, patch: Partial<Process>) => void
  sections: StatusSection[]
  currentMeters: StatusSection[]
  connected: boolean
  localHttp: boolean
  configurationReady: boolean
}) {
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Dashboard"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        }
      />
      <DashboardOverview
        sections={sections}
        meters={currentMeters}
        localHttp={localHttp}
        configurationReady={configurationReady}
        connected={connected}
        control={control}
        updateControl={updateControl}
        processes={processes}
        changeProcess={changeProcess}
      />
    </AppPage>
  )
}

export function NativeProcessingStatus({
  sections,
}: {
  sections: StatusSection[]
}) {
  const values = dashboardSummary(sections, true)
  const rows = engineComparisonRows(sections)
  const activeRows =
    sections
      .find((s) => s.title === "Processing")
      ?.rows.filter(
        (r) =>
          !r.detail &&
          /^(Active |Outside |Controller capabilities$|Temperature · |Humidity · |CO₂ · )/.test(
            r.label
          )
      ) ?? []
  const mode =
    values.mode === "ml_shadow"
      ? "ML observation"
      : values.mode === "ml_active"
        ? "ML active"
        : values.mode === "rule"
          ? "Rule"
          : values.mode
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>
          <AppStyled layout="flexItemsCenterGap2">
            <Activity size={16} />
            Control engine
          </AppStyled>
        </CardTitle>
      </CardHeader>
      <CardContent>
        <AppStack gap="sm">
          <AppStyled layout="flexItemsCenterJustifyBetweenGap3">
            <AppStyled as="span" layout="textSmFontSemibold">
              {mode}
            </AppStyled>
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {values.decision}
            </AppStyled>
          </AppStyled>
          <AppStyled
            as="p"
            layout="textXsTextMutedForeground"
            title={values.safety}
          >
            {engineOutputStatus(values.safety)}
          </AppStyled>
          {values.mode === "ml_shadow" &&
            values.shadow !== "Observation · no control" && (
              <AppStyled as="p" layout="textXsTextMutedForeground">
                {values.shadow}
              </AppStyled>
            )}
          {activeRows.length > 0 && (
            <AppStack gap="sm">
              {activeRows.map((r) => (
                <AppStyled
                  key={r.label}
                  layout="flexItemsCenterJustifyBetweenGap3"
                >
                  <AppStyled as="span" layout="textXsTextMutedForeground">
                    {r.label}
                  </AppStyled>
                  <span>{r.value}</span>
                </AppStyled>
              ))}
            </AppStack>
          )}
          <AppStyled
            as="table"
            layout="comparisonTable"
            aria-label="Control engine output comparison"
          >
            <thead>
              <AppStyled as="tr" layout="borderBottom">
                <th scope="col">
                  <AppStyled as="span" layout="comparisonLabel">
                    Output
                  </AppStyled>
                </th>
                <th scope="col">
                  <AppStyled as="span" layout="comparisonNumber">
                    ML Shadow
                  </AppStyled>
                </th>
                <th scope="col">
                  <AppStyled as="span" layout="comparisonNumber">
                    Rule
                  </AppStyled>
                </th>
              </AppStyled>
            </thead>
            <tbody>
              {rows.map((row, index) => (
                <AppStyled
                  as="tr"
                  key={row.label}
                  layout={
                    index === rows.length - 1
                      ? "comparisonLastRow"
                      : "borderBottom"
                  }
                >
                  <th scope="row">
                    <AppStyled as="span" layout="comparisonLabel">
                      {row.label}
                    </AppStyled>
                  </th>
                  <td>
                    <AppStyled as="span" layout="comparisonNumber">
                      {row.ml}
                    </AppStyled>
                  </td>
                  <td>
                    <AppStyled as="span" layout="comparisonNumber">
                      {row.rule}
                    </AppStyled>
                  </td>
                </AppStyled>
              ))}
            </tbody>
          </AppStyled>
          <AppStyled as="p" layout="textXsTextMutedForeground">
            Decision levels · not physical output states
          </AppStyled>
        </AppStack>
      </CardContent>
    </Card>
  )
}

export function NativeSafetyPage({
  sections,
  connected,
}: {
  sections: StatusSection[]
  connected: boolean
}) {
  const safety = dashboardSummary(sections, connected).safety
  const interventions = connected
    ? sections
        .find((s) => s.title === "Processing")
        ?.rows.find((r) => r.label === "Safety interventions")
    : undefined
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Safety"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        }
      />
      <NativeStatusCards
        sections={[
          {
            title: "Safety status",
            rows: [
              {
                label: "Controller state",
                value: engineOutputStatus(safety),
              },
              ...(interventions ? [interventions] : []),
            ],
          },
        ]}
      />
      <Card size="sm">
        <CardHeader>
          <CardTitle>Lamp thermal protection</CardTitle>
        </CardHeader>
        <CardContent>
          <AppStack gap="sm">
            <AppStyled layout="gridGap3SmGridCols2">
              <AppStack gap="sm">
                <AppStyled as="span" layout="textXsTextMutedForeground">
                  Trip
                </AppStyled>
                <AppStyled as="span" layout="text2xlFontSemibold">
                  ≥28°C
                </AppStyled>
              </AppStack>
              <AppStack gap="sm">
                <AppStyled as="span" layout="textXsTextMutedForeground">
                  Recovery · 10 min
                </AppStyled>
                <AppStyled as="span" layout="text2xlFontSemibold">
                  ≤26°C
                </AppStyled>
              </AppStack>
            </AppStyled>
            <AppStyled as="p" layout="textXsTextMutedForeground">
              Fixed firmware limits · separate live interlock state unavailable
            </AppStyled>
          </AppStack>
        </CardContent>
      </Card>
    </AppPage>
  )
}
