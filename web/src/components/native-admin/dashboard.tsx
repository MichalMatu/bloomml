import { Activity, Clock, ShieldCheck, Thermometer } from "lucide-react"
import { useEffect, useState } from "react"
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
  connected,
}: {
  sections: StatusSection[]
  meters: StatusSection[]
  localHttp: boolean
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
      <AppStyled layout="gridGap3MdGridCols2">
        <Card size="sm">
          <CardHeader>
            <CardTitle>
              <AppStyled layout="flexItemsCenterGap2">
                <Thermometer size={16} />
                Climate
              </AppStyled>
            </CardTitle>
          </CardHeader>
          <CardContent>
            <AppStack gap="sm">
              <AppStyled layout="flexItemsCenterJustifyBetween">
                <AppStyled as="span" layout="text2xlFontSemibold">
                  {values.temperature}
                </AppStyled>
                <AppStyled as="span" layout="textSmFontSemibold">
                  {values.humidity}
                </AppStyled>
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                CO₂ · {values.co2}
              </AppStyled>
            </AppStack>
          </CardContent>
        </Card>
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
              {values.safety}
            </AppStyled>
          </CardContent>
        </Card>
      </AppStyled>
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
}: {
  sections: StatusSection[]
  connected: boolean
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
    </AppPage>
  )
}

export function NativeDashboard({
  sections,
  currentMeters,
  connected,
  localHttp,
}: {
  sections: StatusSection[]
  currentMeters: StatusSection[]
  connected: boolean
  localHttp: boolean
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
        connected={connected}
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
                value: safety,
              },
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
